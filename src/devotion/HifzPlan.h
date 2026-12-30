#pragma once

#include <cstdint>
#include <vector>

// Quran memorization plan, kept in /.crosspoint/hifz.bin.
//
// New ayahs are learned in daily portions (dailyTarget ayahs, never crossing the end of
// a surah) in mushaf order from nextAyah. A portion is learned in steps: each ayah on
// its own, and after it all of the portion's ayahs so far joined together. Finished
// portions become review blocks on a spaced schedule: "good" moves a block to a longer
// interval, "weak" brings it back the next day.
//
// Days come from the real-time clock. Without a clock, each new portion started counts
// as a new day, so the schedule still moves forward.
class HifzPlan {
 public:
  static constexpr uint8_t kLevels = 8;
  static constexpr uint8_t kTargets[] = {3, 5, 7, 10, 15, 20};

  struct Block {
    uint16_t start = 0;  // global ayah index
    uint8_t count = 0;
    uint8_t level = 0;   // index into the review intervals
    uint32_t due = 0;    // day the block is next due
  };

  struct Session {
    uint32_t day = 0;     // day the portion was started
    uint16_t start = 0;   // global ayah index
    uint8_t count = 0;    // 0 = no portion
    uint8_t step = 0;     // current step (see stepCount)
    bool done = false;
  };

  uint16_t textAyahs = 0;  // ayah count of the Quran text the plan was made with
  uint8_t dailyTarget = 10;
  uint16_t nextAyah = 0;  // first ayah of the next new portion
  uint32_t virtualDay = 1;
  Session session;
  std::vector<Block> blocks;

  bool load();
  bool save() const;

  uint32_t today() const;
  bool finished() const;
  bool sessionInProgress() const { return session.count > 0 && !session.done; }
  bool doneToday() const { return session.count > 0 && session.done && session.day == today(); }
  // Range the next new portion would cover.
  void nextPortion(uint16_t& start, uint8_t& count) const;
  // Starts the next portion (or keeps the one in progress).
  void startSession();
  // Records the finished portion as a review block and moves the plan on.
  void completeSession();
  // Moves where new learning continues (cancels a portion in progress).
  void setStart(uint16_t ayah);
  void cycleTarget();

  // Steps of a portion of `count` ayahs: ayah 1, then for k = 2..count: ayah k and
  // ayahs 1..k joined. `ayahs` is the number of ayahs shown, `joined` whether 1..k.
  static uint8_t stepCount(uint8_t count) { return count == 0 ? 0 : static_cast<uint8_t>(2 * count - 1); }
  static void stepAt(uint8_t step, uint8_t& ayah, bool& joined);

  // Indices of the blocks due today, oldest due first.
  std::vector<uint16_t> dueBlocks() const;
  void rate(uint16_t blockIndex, bool good);
  uint32_t memorizedAyahs() const;
};

// What the home screen shows, read without keeping the plan in memory.
struct HifzSummary {
  bool loaded = false;
  bool textAvailable = false;
  bool finished = false;
  bool doneToday = false;
  bool inProgress = false;
  uint16_t start = 0;  // today's portion (in progress, done or next)
  uint8_t count = 0;
  uint8_t step = 0;
  uint8_t steps = 0;
  uint16_t due = 0;
  uint32_t memorized = 0;

  static HifzSummary read();
};
