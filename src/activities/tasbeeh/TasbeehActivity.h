#pragma once

#include <cstdint>

#include "activities/Activity.h"

// Digital tasbeeh (dhikr counter).
//
// Any page/arrow button adds one. Confirm moves to the next dhikr, Back exits
// and holding Back resets the current count. The first three adhkar form the
// after-prayer set (33 / 33 / 34) and advance on their own; the rest count
// without a limit. Counts are kept on the SD card between visits.
class TasbeehActivity final : public Activity {
 public:
  static constexpr uint8_t DHIKR_COUNT = 6;

  explicit TasbeehActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Tasbeeh", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  uint8_t dhikrIndex = 0;
  uint32_t counts[DHIKR_COUNT] = {};
  uint32_t lifetimeTotal = 0;
  bool setComplete = false;  // after-prayer set finished (34th Allahu akbar)
  bool dirty = false;        // unsaved changes
  bool backLongPressHandled = false;
  uint16_t fastRefreshesSinceClean = 0;
  bool forceCleanRefresh = true;  // first frame clears whatever the menu left behind

  void count();
  void nextDhikr();
  void resetCurrent();
  void load();
  void save();
};
