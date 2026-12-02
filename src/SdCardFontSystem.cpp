#include "SdCardFontSystem.h"

#include <GfxRenderer.h>
#include <Logging.h>

#include "CrossPointSettings.h"

void SdCardFontSystem::begin(GfxRenderer& renderer) {
  (void)renderer;

  // Register this system as the SD font ID resolver in settings.
  // Uses a static trampoline since CrossPointSettings stores a plain function pointer.
  SETTINGS.sdFontIdResolver = [](void* ctx, const char* familyName, uint8_t fontSizeEnum) -> int {
    return static_cast<SdCardFontSystem*>(ctx)->resolveFontId(familyName, fontSizeEnum);
  };
  SETTINGS.sdFontResolverCtx = this;

  LOG_DBG("SDFS", "SD font resolver ready; discovery deferred until requested");
}

void SdCardFontSystem::ensureLoaded(GfxRenderer& renderer) {
  // SD-card fonts are disabled in Qalam (they loaded glyph tables into RAM and
  // caused out-of-memory errors). Drop any stale selection and use the built-in font.
  renderer.setUiMetadataFont(0);
  SETTINGS.sdFontFamilyName[0] = '\0';
  SETTINGS.sdFontArabicFamilyName[0] = '\0';
  if (!manager_.currentFamilyName().empty()) {
    manager_.unloadAll(renderer);
  }
  loadedFontSizeStep_ = UINT8_MAX;
  loadedTargetPointSize_ = UINT8_MAX;
}

int SdCardFontSystem::ensureUiMetadataFontLoaded(GfxRenderer& renderer) {
  // SD-card fonts are disabled; titles render with the built-in UI fonts.
  renderer.setUiMetadataFont(0);
  return 0;
}

int SdCardFontSystem::ensureUiMetadataFontLoadedIfNeeded(GfxRenderer& renderer, const bool hasCjkText) {
  if (hasCjkText) return ensureUiMetadataFontLoaded(renderer);
  renderer.setUiMetadataFont(0);
  return 0;
}

void SdCardFontSystem::releaseLoadedFont(GfxRenderer& renderer) {
  if (manager_.currentFamilyName().empty()) {
    renderer.setUiMetadataFont(0);
    return;
  }

  const std::string familyName = manager_.currentFamilyName();
  (void)familyName;
  manager_.unloadAll(renderer);
  loadedFontSizeStep_ = UINT8_MAX;
  loadedTargetPointSize_ = UINT8_MAX;
  LOG_DBG("SDFS", "Released SD card font before low-memory operation: %s", familyName.c_str());
}

bool SdCardFontSystem::ensureRegistry() {
  // SD-card fonts are disabled: never scan the font folders, keep the catalogue empty.
  registryDirty_.store(false, std::memory_order_release);
  return false;
}

void SdCardFontSystem::rediscoverRegistry() {
  registryDirty_.store(true, std::memory_order_release);
  (void)ensureRegistry();
}

void SdCardFontSystem::releaseRegistry() {
  if (!registryLoaded_ && registry_.getFamilyCount() == 0) {
    return;
  }

#if defined(ENABLE_SERIAL_LOG) && LOG_LEVEL >= 2
  const int familyCount = registry_.getFamilyCount();
#endif
  registry_.clear();
  registryLoaded_ = false;
  LOG_DBG("SDFS", "Released SD font registry (%d families)", familyCount);
}

void SdCardFontSystem::releaseForNetwork(GfxRenderer& renderer) {
  releaseLoadedFont(renderer);

  releaseRegistry();
  registryDirty_.store(true, std::memory_order_release);
}

int SdCardFontSystem::resolveFontId(const char* familyName, uint8_t /*fontSizeEnum*/) const {
  // The manager loads exactly one size (closest to SETTINGS.fontSize), so the
  // enum is implicit — always return the single loaded font ID for this family.
  // ensureLoaded() must have been called with the current settings before this.
  return manager_.getFontId(familyName);
}

bool SdCardFontSystem::changeReaderFontSize(const bool larger) {
  return SETTINGS.changeReaderFontSize(larger);
}
