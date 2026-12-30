#include "Quran.h"

#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace quran {
namespace {
constexpr uint32_t kHeaderBytes = 4 + 2 + 2 + 32;
constexpr uint16_t kStringIndexBasmala = kSurahCount;
constexpr uint16_t kStringIndexFirstAyah = kSurahCount + 1;

struct Index {
  bool tried = false;
  bool ok = false;
  uint16_t ayahs = 0;
  uint16_t surahAyahs[kSurahCount] = {};
  uint16_t surahFirst[kSurahCount] = {};
  std::string names[kSurahCount];
  std::string basmala;
  std::string riwayah;
  uint32_t offsetsPos = 0;  // file position of offsets[0]
  uint32_t stringsPos = 0;  // file position of the first string
};
Index gIndex;

uint32_t offsetsCount() { return kSurahCount + 1 + gIndex.ayahs + 1; }

bool readAt(HalFile& f, const uint32_t pos, void* dest, const size_t len) {
  return f.seekSet(pos) && f.read(dest, len) == static_cast<int>(len);
}

bool readString(HalFile& f, const uint32_t index, std::string& out) {
  uint32_t range[2] = {};
  if (!readAt(f, gIndex.offsetsPos + index * 4, range, sizeof(range)) || range[1] < range[0] ||
      range[1] - range[0] > 16384) {
    return false;
  }
  out.resize(range[1] - range[0]);
  return out.empty() || readAt(f, gIndex.stringsPos + range[0], &out[0], out.size());
}

bool loadIndex() {
  HalFile f;
  if (!Storage.openFileForRead("QRN", kPath, f)) return false;
  char magic[4] = {};
  uint16_t counts[2] = {};
  char label[32] = {};
  bool ok = readAt(f, 0, magic, 4) && memcmp(magic, "QRN1", 4) == 0 && f.read(counts, 4) == 4 &&
            counts[1] == kSurahCount && counts[0] > 0 && f.read(label, 32) == 32 &&
            f.read(gIndex.surahAyahs, sizeof(gIndex.surahAyahs)) == static_cast<int>(sizeof(gIndex.surahAyahs));
  if (ok) {
    gIndex.ayahs = counts[0];
    label[31] = '\0';
    gIndex.riwayah = label;
    gIndex.offsetsPos = kHeaderBytes + sizeof(gIndex.surahAyahs);
    gIndex.stringsPos = gIndex.offsetsPos + offsetsCount() * 4;
    uint32_t total = 0;
    for (uint8_t s = 0; s < kSurahCount; ++s) {
      gIndex.surahFirst[s] = static_cast<uint16_t>(total);
      total += gIndex.surahAyahs[s];
    }
    ok = total == gIndex.ayahs;
    for (uint8_t s = 0; s < kSurahCount && ok; ++s) ok = readString(f, s, gIndex.names[s]);
    ok = ok && readString(f, kStringIndexBasmala, gIndex.basmala);
  }
  f.close();
  if (!ok) {
    LOG_ERR("QRN", "Invalid Quran text file %s", kPath);
    gIndex = Index{};
    gIndex.tried = true;
  }
  return ok;
}
}  // namespace

bool available() {
  if (!gIndex.tried) {
    gIndex.tried = true;
    gIndex.ok = loadIndex();
  }
  return gIndex.ok;
}

void retry() {
  if (gIndex.tried && !gIndex.ok) gIndex.tried = false;
}

uint16_t ayahCount() { return available() ? gIndex.ayahs : 0; }

uint16_t surahAyahCount(const uint8_t surah) {
  return available() && surah < kSurahCount ? gIndex.surahAyahs[surah] : 0;
}

const char* surahName(const uint8_t surah) {
  return available() && surah < kSurahCount ? gIndex.names[surah].c_str() : "";
}

const char* basmala() { return available() ? gIndex.basmala.c_str() : ""; }

const char* riwayah() { return available() ? gIndex.riwayah.c_str() : ""; }

uint16_t surahFirstAyah(const uint8_t surah) {
  return available() && surah < kSurahCount ? gIndex.surahFirst[surah] : 0;
}

void locate(const uint16_t ayah, uint8_t& surah, uint16_t& ayahInSurah) {
  surah = 0;
  ayahInSurah = 1;
  if (!available()) return;
  for (uint8_t s = kSurahCount; s-- > 0;) {
    if (ayah >= gIndex.surahFirst[s]) {
      surah = s;
      ayahInSurah = static_cast<uint16_t>(std::min<uint32_t>(ayah - gIndex.surahFirst[s] + 1, gIndex.surahAyahs[s]));
      return;
    }
  }
}

void appendArabicNumber(std::string& out, const unsigned value) {
  char digits[12];
  snprintf(digits, sizeof(digits), "%u", value);
  for (const char* p = digits; *p; ++p) {
    out.push_back(static_cast<char>(0xD9));
    out.push_back(static_cast<char>(0xA0 + (*p - '0')));
  }
}

std::string rangeLabel(const uint16_t first, const uint8_t count) {
  uint8_t surah = 0;
  uint16_t ayah = 0;
  locate(first, surah, ayah);
  std::string label = surahName(surah);
  label += ' ';
  appendArabicNumber(label, ayah);
  if (count > 1) {
    label += "\xE2\x80\x93";  // en dash
    appendArabicNumber(label, ayah + count - 1);
  }
  return label;
}

Reader::~Reader() {
  if (file_.isOpen()) file_.close();
}

bool Reader::open() {
  if (file_.isOpen()) return true;
  if (!available()) return false;
  return Storage.openFileForRead("QRN", kPath, file_);
}

bool Reader::ayah(const uint16_t index, std::string& text) {
  text.clear();
  if (!open() || index >= gIndex.ayahs) return false;
  if (!readString(file_, kStringIndexFirstAyah + index, text)) {
    LOG_ERR("QRN", "Could not read ayah %u", static_cast<unsigned>(index));
    text.clear();
    return false;
  }
  // The source ends each ayah with a no-break space and its number; the screen draws
  // its own marker instead.
  const size_t nbsp = text.rfind("\xC2\xA0");
  if (nbsp != std::string::npos) {
    bool digitsOnly = nbsp + 2 < text.size();
    for (size_t i = nbsp + 2; i + 1 < text.size() && digitsOnly; i += 2) {
      digitsOnly = static_cast<uint8_t>(text[i]) == 0xD9 && static_cast<uint8_t>(text[i + 1]) >= 0xA0 &&
                   static_cast<uint8_t>(text[i + 1]) <= 0xA9;
    }
    if (digitsOnly) text.erase(nbsp);
  }
  return !text.empty();
}

}  // namespace quran
