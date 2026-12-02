#pragma once

#include <array>
#include <cstdint>

#include "activities/Activity.h"
#include "devotion/DevotionLog.h"

// "Today" dashboard: tasbeeh, morning/evening adhkar and reading time for today,
// plus a table of the last seven days.
class DevotionDashboardActivity final : public Activity {
 public:
  explicit DevotionDashboardActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("DevotionDashboard", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  std::array<DevotionLog::Day, DevotionLog::DAYS> days{};
  std::array<uint16_t, DevotionLog::DAYS> readingMinutes{};
  bool hasDate = false;
  uint8_t morningTotal = 0;
  uint8_t eveningTotal = 0;
};
