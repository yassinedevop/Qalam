#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// Per-day log of tasbeeh and morning/evening adhkar, kept for the last week.
//
// Days are keyed by the local calendar day from the real-time clock. When the
// clock has never been set, everything is recorded on the newest day so counts
// are never lost. Data lives in /.crosspoint/devotion.bin and is only written
// on save(), so counting does not touch the SD card on every press.
class DevotionLog {
 public:
  static constexpr size_t DAYS = 7;
  enum Session : uint8_t { MORNING = 0, EVENING = 1 };

  struct Day {
    uint32_t dayIndex = 0;  // readingStatsDayIndex(); 0 = date unknown
    uint32_t tasbeeh = 0;   // tasbeeh counts made on this day
    uint8_t adhkarPos[2] = {0, 0};   // next dhikr to read, per session
    uint8_t adhkarReps[2] = {0, 0};  // repetitions done of that dhikr
    uint8_t adhkarDone[2] = {0, 0};  // 1 once the whole session was finished
    uint8_t afterPrayer = 0;  // times the after-prayer adhkar were completed (was reserved: same file layout)
    uint8_t reserved = 0;
  };

  // Today's entry (rolls the week forward when the date changed).
  Day& today();
  // days()[0] is the newest day, days()[DAYS - 1] the oldest.
  const std::array<Day, DAYS>& days();
  // True when the real-time clock gives a date, so days()[0] really is today.
  static bool hasDate();
  static bool todayIndex(uint32_t& outDayIndex);

  void addTasbeeh(uint32_t amount);
  void setAdhkarProgress(Session session, uint8_t pos, uint8_t reps, bool done);
  void resetAdhkar(Session session);
  void addAfterPrayer();

  // Writes only when something changed.
  void save();

 private:
  std::array<Day, DAYS> days_{};
  bool loaded_ = false;
  bool dirty_ = false;

  void ensureLoaded();
  void rollTo(uint32_t dayIndex);
};

extern DevotionLog devotionLog;
