#include "DevotionLog.h"

#include <HalStorage.h>
#include <Logging.h>

#include "activities/reader/ReadingStatsUtils.h"

DevotionLog devotionLog;

namespace {
constexpr const char* LOG_DIR = "/.crosspoint";
constexpr const char* LOG_FILE = "/.crosspoint/devotion.bin";
constexpr uint8_t LOG_VERSION = 1;
}  // namespace

bool DevotionLog::todayIndex(uint32_t& outDayIndex) {
  ReadingStatsDateTime now;
  if (!getCurrentLocalReadingStatsDateTime(now)) return false;
  outDayIndex = readingStatsDayIndex(now.date);
  return outDayIndex != 0;
}

bool DevotionLog::hasDate() {
  uint32_t ignored = 0;
  return todayIndex(ignored);
}

void DevotionLog::ensureLoaded() {
  if (loaded_) return;
  loaded_ = true;

  HalFile file;
  if (!Storage.openFileForRead("DVL", LOG_FILE, file)) return;
  uint8_t version = 0;
  std::array<Day, DAYS> loaded{};
  const bool ok = file.read(&version, 1) == 1 && version == LOG_VERSION &&
                  file.read(loaded.data(), sizeof(loaded)) == static_cast<int>(sizeof(loaded));
  file.close();
  if (!ok) {
    LOG_ERR("DVL", "Ignoring unreadable devotion log");
    return;
  }
  days_ = loaded;
}

void DevotionLog::rollTo(const uint32_t dayIndex) {
  Day& newest = days_[0];
  if (newest.dayIndex == dayIndex) return;
  if (newest.dayIndex == 0) {
    // Counts made before the clock was set belong to the first dated day.
    newest.dayIndex = dayIndex;
    dirty_ = true;
    return;
  }
  if (dayIndex < newest.dayIndex) return;  // clock moved backwards: keep using the newest day

  const uint32_t gap = dayIndex - newest.dayIndex;
  if (gap >= DAYS) {
    days_ = {};
  } else {
    for (size_t i = DAYS - 1; i >= gap; --i) {
      days_[i] = days_[i - gap];
      if (i == gap) break;
    }
    for (size_t i = 0; i < gap; ++i) days_[i] = Day{};
  }
  for (size_t i = 0; i < DAYS && i <= gap; ++i) {
    if (days_[i].dayIndex == 0) days_[i].dayIndex = dayIndex - static_cast<uint32_t>(i);
  }
  dirty_ = true;
}

DevotionLog::Day& DevotionLog::today() {
  ensureLoaded();
  uint32_t dayIndex = 0;
  if (todayIndex(dayIndex)) rollTo(dayIndex);
  return days_[0];
}

const std::array<DevotionLog::Day, DevotionLog::DAYS>& DevotionLog::days() {
  (void)today();
  return days_;
}

void DevotionLog::addTasbeeh(const uint32_t amount) {
  today().tasbeeh += amount;
  dirty_ = true;
}

void DevotionLog::setAdhkarProgress(const Session session, const uint8_t pos, const uint8_t reps, const bool done) {
  Day& day = today();
  day.adhkarPos[session] = pos;
  day.adhkarReps[session] = reps;
  if (done) day.adhkarDone[session] = 1;
  dirty_ = true;
}

void DevotionLog::resetAdhkar(const Session session) {
  Day& day = today();
  day.adhkarPos[session] = 0;
  day.adhkarReps[session] = 0;
  dirty_ = true;
}

void DevotionLog::addAfterPrayer() {
  Day& day = today();
  if (day.afterPrayer < UINT8_MAX) day.afterPrayer++;
  dirty_ = true;
}

void DevotionLog::save() {
  if (!dirty_) return;
  Storage.mkdir(LOG_DIR);
  HalFile file;
  if (!Storage.openFileForWrite("DVL", LOG_FILE, file)) {
    LOG_ERR("DVL", "Could not save devotion log");
    return;
  }
  file.write(&LOG_VERSION, 1);
  file.write(days_.data(), sizeof(days_));
  file.close();
  dirty_ = false;
}
