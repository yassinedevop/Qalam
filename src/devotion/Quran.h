#pragma once

#include <HalStorage.h>

#include <cstdint>
#include <string>

// Quran text for Hifz, read from the SD card: /.crosspoint/quran/quran.bin, built by
// scripts/build_quran.py from the KFGQPC Warsh data (riwayat Warsh 'an Nafi', 6214
// ayahs). The text is not part of the firmware. Ayahs are addressed by a global index
// in mushaf order; surahs by a 0-based index.
namespace quran {

constexpr const char* kPath = "/.crosspoint/quran/quran.bin";
constexpr uint8_t kSurahCount = 114;
constexpr uint8_t kTawbah = 8;  // the surah without the Basmala

// Loads the surah index once (about 3 KB). False when the file is missing or invalid.
bool available();
// Looks for the file again if it was missing (it may have been copied since).
void retry();
uint16_t ayahCount();  // 0 when not available
uint16_t surahAyahCount(uint8_t surah);
const char* surahName(uint8_t surah);
const char* basmala();
const char* riwayah();
uint16_t surahFirstAyah(uint8_t surah);  // global index of the surah's first ayah
// Surah and 1-based ayah number of a global ayah index.
void locate(uint16_t ayah, uint8_t& surah, uint16_t& ayahInSurah);

// Arabic-Indic digits (U+0660..U+0669) appended to `out`.
void appendArabicNumber(std::string& out, unsigned value);
// "البقرة ١١–٢٠" (or "البقرة ١١" for one ayah) for `count` ayahs from `first`.
std::string rangeLabel(uint16_t first, uint8_t count);

// Reads ayah texts from the card; keeps the file open while it lives.
class Reader {
 public:
  ~Reader();
  // The ayah's words, without the ayah number that ends it in the source.
  bool ayah(uint16_t index, std::string& text);

 private:
  HalFile file_;
  bool open();
};

}  // namespace quran
