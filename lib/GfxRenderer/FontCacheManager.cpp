#include "FontCacheManager.h"

#include <InflateReader.h>  // Direct for PlatformIO's chain LDF; FontDecompressor embeds one.
#include <FontDecompressor.h>
#include <Logging.h>
#include <SdCardFont.h>

#include <cstring>

namespace {
// Lead bytes of U+0600-U+077F, or EF AD..BB for Arabic presentation forms.
bool containsArabicUtf8(const char* text) {
  for (const auto* q = reinterpret_cast<const unsigned char*>(text); *q; ++q) {
    if ((*q >= 0xD8 && *q <= 0xDD) || (*q == 0xEF && q[1] >= 0xAD && q[1] <= 0xBB)) return true;
  }
  return false;
}
}  // namespace

FontCacheManager::FontCacheManager(const std::map<int, EpdFontFamily>& fontMap,
                                   const std::map<int, SdCardFont*>& sdCardFonts)
    : fontMap_(fontMap), sdCardFonts_(sdCardFonts) {}

void FontCacheManager::setFontDecompressor(FontDecompressor* d) { fontDecompressor_ = d; }

void FontCacheManager::clearCache() {
  if (fontDecompressor_) fontDecompressor_->clearCache();
  for (auto& [id, font] : sdCardFonts_) {
    font->clearCache();
  }
}

bool FontCacheManager::prewarmCache(int fontId, const char* utf8Text, uint8_t styleMask) {
  // SD card font prewarm path: prewarm all requested styles in one call
  auto it = sdCardFonts_.find(fontId);
  if (it != sdCardFonts_.end()) {
    int missed = it->second->prewarm(utf8Text, styleMask);
    if (missed > 0) {
      LOG_DBG("FCM", "prewarmCache(SD): %d glyph(s) not found (styleMask=0x%02X)", missed, styleMask);
    }
    return !it->second->lastPrewarmFailed();
  }

  // Standard compressed font prewarm path: loop over all requested styles
  if (!fontDecompressor_ || fontMap_.count(fontId) == 0) return false;

  // Reverse iteration is harmless now; the decompressor keeps one retained page slot per style.
  for (int8_t i = 3; i >= 0; i--) {
    if (!(styleMask & (1 << i))) continue;
    auto style = static_cast<EpdFontFamily::Style>(i);
    const EpdFontData* data = fontMap_.at(fontId).getData(style);
    if (!data || !data->groups) continue;
    int missed = fontDecompressor_->prewarmCache(data, utf8Text);
    if (missed > 0) {
      LOG_DBG("FCM", "prewarmCache: %d glyph(s) not cached for style %d", missed, i);
    }
  }

  // The scanned text is already shaped, so this warms the presentation forms drawn
  // from a compressed script fallback (e.g. Arabic) instead of decoding per glyph.
  const EpdFontData* fallback = fontMap_.at(fontId).getFallbackData();
  if (fallback && fallback->groups && containsArabicUtf8(utf8Text)) {
    fontDecompressor_->prewarmCache(fallback, utf8Text);
  }
  return true;
}

void FontCacheManager::logStats(const char* label) {
  if (fontDecompressor_) fontDecompressor_->logStats(label);
  for (auto& [id, font] : sdCardFonts_) {
    font->logStats(label);
  }
}

void FontCacheManager::resetStats() {
  if (fontDecompressor_) fontDecompressor_->resetStats();
  for (auto& [id, font] : sdCardFonts_) {
    font->resetStats();
  }
}

bool FontCacheManager::isScanning() const { return scanMode_ == ScanMode::Scanning; }

void FontCacheManager::recordText(const char* text, int fontId, EpdFontFamily::Style style) {
  scanText_ += text;
  // SD-card font IDs are signed FNV hashes and can legitimately be negative.
  // Zero is the renderer's reserved "not found" ID, so use it as the unset
  // sentinel instead of treating every negative ID as unset. Otherwise later
  // status-bar text can replace the page's SD font ID before prewarming.
  if (scanFontId_ == 0) scanFontId_ = fontId;
  if (fontId != scanFontId_ && (secondaryFontId_ == 0 || secondaryFontId_ == fontId)) {
    secondaryFontId_ = fontId;
    secondaryText_ += text;
  }
  const uint8_t baseStyle = static_cast<uint8_t>(style) & 0x03;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
  uint32_t cpCount = 0;
  while (*p) {
    if ((*p & 0xC0) != 0x80) cpCount++;
    p++;
  }
  scanStyleCounts_[baseStyle] += cpCount;
}

// --- PrewarmScope implementation ---

FontCacheManager::PrewarmScope::PrewarmScope(FontCacheManager& manager) : manager_(&manager) {
  manager_->scanMode_ = ScanMode::Scanning;
  manager_->clearCache();
  manager_->resetStats();
  manager_->scanText_.clear();
  manager_->scanText_.reserve(2048);  // Pre-allocate to avoid heap fragmentation from repeated concat
  memset(manager_->scanStyleCounts_, 0, sizeof(manager_->scanStyleCounts_));
  manager_->scanFontId_ = 0;
  manager_->secondaryFontId_ = 0;
  manager_->secondaryText_.clear();
}

bool FontCacheManager::PrewarmScope::endScanAndPrewarm() {
  manager_->scanMode_ = ScanMode::None;
  if (manager_->scanText_.empty()) return true;

  // Build style bitmask from all styles that appeared during the scan
  uint8_t styleMask = 0;
  for (uint8_t i = 0; i < 4; i++) {
    if (manager_->scanStyleCounts_[i] > 0) styleMask |= (1 << i);
  }
  if (styleMask == 0) styleMask = 1;  // default to regular

  if (manager_->sdCardFonts_.count(manager_->scanFontId_) != 0) {
    LOG_DBG("FCM", "Prewarming scanned SD-card font %d", manager_->scanFontId_);
  }
  const bool ok = manager_->prewarmCache(manager_->scanFontId_, manager_->scanText_.c_str(), styleMask);

  // Then the status-bar font, if it is a built-in compressed font. SD-card
  // fonts are skipped here: prewarming a second SD font would reread the card.
  if (manager_->secondaryFontId_ != 0 && !manager_->secondaryText_.empty() &&
      manager_->sdCardFonts_.count(manager_->secondaryFontId_) == 0 &&
      manager_->fontMap_.count(manager_->secondaryFontId_) != 0) {
    manager_->prewarmCache(manager_->secondaryFontId_, manager_->secondaryText_.c_str(), 0x01);
  }
  manager_->secondaryText_.clear();

  // Keep the grown capacity around so the next page can reuse it without
  // another allocate-grow-shrink cycle.
  manager_->scanText_.clear();
  return ok;
}

FontCacheManager::PrewarmScope::~PrewarmScope() {
  if (active_) {
    endScanAndPrewarm();  // no-op if already called (scanText_ is empty)
    manager_->clearCache();
  }
}

FontCacheManager::PrewarmScope::PrewarmScope(PrewarmScope&& other) noexcept
    : manager_(other.manager_), active_(other.active_) {
  other.active_ = false;
}

FontCacheManager::PrewarmScope FontCacheManager::createPrewarmScope() { return PrewarmScope(*this); }
