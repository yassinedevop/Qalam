#include "HifzPlan.h"

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "DevotionLog.h"
#include "Quran.h"

constexpr uint8_t HifzPlan::kTargets[];

namespace {
constexpr const char* kDir = "/.crosspoint";
constexpr const char* kFile = "/.crosspoint/hifz.bin";
constexpr const char* kTmpFile = "/.crosspoint/hifz.tmp";
constexpr uint32_t kMagic = 0x5A464948;  // "HIFZ"
constexpr uint8_t kVersion = 1;
constexpr uint16_t kIntervals[HifzPlan::kLevels] = {1, 2, 4, 7, 14, 30, 60, 120};
constexpr size_t kMaxBlocks = 8000;

template <typename T>
bool readPod(HalFile& f, T& v) {
  return f.read(reinterpret_cast<uint8_t*>(&v), sizeof(T)) == static_cast<int>(sizeof(T));
}
template <typename T>
void writePod(HalFile& f, const T& v) {
  f.write(reinterpret_cast<const uint8_t*>(&v), sizeof(T));
}
}  // namespace

bool HifzPlan::load() {
  HalFile f;
  if (!Storage.openFileForRead("HFZ", kFile, f)) return false;  // no plan yet: defaults
  uint32_t magic = 0;
  uint8_t version = 0;
  uint16_t blockCount = 0;
  bool ok = readPod(f, magic) && magic == kMagic && readPod(f, version) && version == kVersion &&
            readPod(f, textAyahs) && readPod(f, dailyTarget) && readPod(f, nextAyah) && readPod(f, virtualDay) && readPod(f, session.day) &&
            readPod(f, session.start) && readPod(f, session.count) && readPod(f, session.step) &&
            readPod(f, session.done) && readPod(f, blockCount) && blockCount <= kMaxBlocks;
  if (ok) {
    blocks.clear();
    blocks.reserve(blockCount);
    for (uint16_t i = 0; i < blockCount && ok; ++i) {
      Block b;
      ok = readPod(f, b.start) && readPod(f, b.count) && readPod(f, b.level) && readPod(f, b.due);
      if (ok) blocks.push_back(b);
    }
  }
  f.close();
  if (!ok) {
    LOG_ERR("HFZ", "Ignoring unreadable hifz plan");
    *this = HifzPlan{};
    return false;
  }
  // A plan made with another Quran text (other ayah count) cannot be mapped: start over.
  if (quran::available() && textAyahs != quran::ayahCount()) {
    LOG_INF("HFZ", "Quran text changed (%u -> %u ayahs): new hifz plan", static_cast<unsigned>(textAyahs),
            static_cast<unsigned>(quran::ayahCount()));
    *this = HifzPlan{};
    textAyahs = quran::ayahCount();
    return false;
  }
  // Keep values in range whatever the file says.
  if (std::find(std::begin(kTargets), std::end(kTargets), dailyTarget) == std::end(kTargets)) dailyTarget = 10;
  nextAyah = std::min<uint16_t>(nextAyah, quran::ayahCount());
  if (session.start >= quran::ayahCount() || session.count == 0) session = Session{};
  session.step = std::min<uint8_t>(session.step, static_cast<uint8_t>(stepCount(session.count) - 1));
  for (auto& b : blocks) b.level = std::min<uint8_t>(b.level, kLevels - 1);
  return true;
}

bool HifzPlan::save() const {
  if (!quran::available()) return false;  // nothing to plan without the text
  Storage.mkdir(kDir);
  HalFile f;
  if (!Storage.openFileForWrite("HFZ", kTmpFile, f)) {
    LOG_ERR("HFZ", "Could not save hifz plan");
    return false;
  }
  writePod(f, kMagic);
  writePod(f, kVersion);
  writePod(f, quran::ayahCount());
  writePod(f, dailyTarget);
  writePod(f, nextAyah);
  writePod(f, virtualDay);
  writePod(f, session.day);
  writePod(f, session.start);
  writePod(f, session.count);
  writePod(f, session.step);
  writePod(f, session.done);
  const uint16_t blockCount = static_cast<uint16_t>(std::min(blocks.size(), kMaxBlocks));
  writePod(f, blockCount);
  for (uint16_t i = 0; i < blockCount; ++i) {
    writePod(f, blocks[i].start);
    writePod(f, blocks[i].count);
    writePod(f, blocks[i].level);
    writePod(f, blocks[i].due);
  }
  f.close();
  // Replace the plan only once the new copy is complete.
  if (Storage.exists(kFile)) Storage.remove(kFile);
  if (!Storage.rename(kTmpFile, kFile)) {
    LOG_ERR("HFZ", "Could not replace hifz plan");
    return false;
  }
  return true;
}

uint32_t HifzPlan::today() const {
  uint32_t day = 0;
  return DevotionLog::todayIndex(day) ? day : virtualDay;
}

bool HifzPlan::finished() const {
  return quran::available() && nextAyah >= quran::ayahCount() && !sessionInProgress();
}

void HifzPlan::nextPortion(uint16_t& start, uint8_t& count) const {
  start = nextAyah;
  count = 0;
  if (nextAyah >= quran::ayahCount()) return;
  uint8_t surah = 0;
  uint16_t ayah = 0;
  quran::locate(nextAyah, surah, ayah);
  const uint16_t leftInSurah = quran::surahAyahCount(surah) - ayah + 1;
  count = static_cast<uint8_t>(std::min<uint16_t>(dailyTarget, leftInSurah));
}

void HifzPlan::startSession() {
  if (sessionInProgress()) return;
  uint16_t start = 0;
  uint8_t count = 0;
  nextPortion(start, count);
  if (count == 0) return;
  uint32_t day = 0;
  if (!DevotionLog::todayIndex(day)) day = ++virtualDay;  // no clock: each portion is a new day
  session = Session{day, start, count, 0, false};
}

void HifzPlan::completeSession() {
  if (!sessionInProgress()) return;
  Block b;
  b.start = session.start;
  b.count = session.count;
  b.level = 0;
  b.due = today() + kIntervals[0];
  if (blocks.size() < kMaxBlocks) blocks.push_back(b);
  nextAyah = std::max<uint16_t>(nextAyah, static_cast<uint16_t>(session.start + session.count));
  session.done = true;
}

void HifzPlan::setStart(const uint16_t ayah) {
  nextAyah = std::min<uint16_t>(ayah, quran::ayahCount());
  if (sessionInProgress()) session = Session{};
}

void HifzPlan::cycleTarget() {
  const auto* it = std::find(std::begin(kTargets), std::end(kTargets), dailyTarget);
  dailyTarget = (it == std::end(kTargets) || it + 1 == std::end(kTargets)) ? kTargets[0] : *(it + 1);
}

void HifzPlan::stepAt(const uint8_t step, uint8_t& ayah, bool& joined) {
  if (step == 0) {
    ayah = 1;
    joined = false;
    return;
  }
  // step 2k-3 = ayah k alone, step 2k-2 = ayahs 1..k joined (k >= 2).
  ayah = static_cast<uint8_t>((step + 3) / 2);
  joined = (step % 2) == 0;
}

std::vector<uint16_t> HifzPlan::dueBlocks() const {
  const uint32_t day = today();
  std::vector<uint16_t> due;
  for (uint16_t i = 0; i < blocks.size(); ++i) {
    if (blocks[i].due <= day) due.push_back(i);
  }
  std::stable_sort(due.begin(), due.end(), [this](uint16_t a, uint16_t b) { return blocks[a].due < blocks[b].due; });
  return due;
}

void HifzPlan::rate(const uint16_t blockIndex, const bool good) {
  if (blockIndex >= blocks.size()) return;
  Block& b = blocks[blockIndex];
  b.level = good ? std::min<uint8_t>(b.level + 1, kLevels - 1) : 0;
  b.due = today() + kIntervals[b.level];
}

uint32_t HifzPlan::memorizedAyahs() const {
  uint32_t total = 0;
  for (const auto& b : blocks) total += b.count;
  return total;
}

HifzSummary HifzSummary::read() {
  HifzSummary s;
  HifzPlan plan;
  quran::retry();
  s.textAvailable = quran::available();
  s.loaded = plan.load();
  s.finished = plan.finished();
  s.doneToday = plan.doneToday();
  s.inProgress = plan.sessionInProgress();
  if (s.inProgress || s.doneToday) {
    s.start = plan.session.start;
    s.count = plan.session.count;
    s.step = plan.session.step;
  } else {
    plan.nextPortion(s.start, s.count);
  }
  s.steps = HifzPlan::stepCount(s.count);
  s.due = static_cast<uint16_t>(plan.dueBlocks().size());
  s.memorized = plan.memorizedAyahs();
  return s;
}
