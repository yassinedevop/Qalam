#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "devotion/DevotionLog.h"

// Morning and evening adhkar (Hisn al-Muslim).
//
// A chooser picks the session (pre-selected from the time of day). In a session
// each dhikr is shown on its own; Next / Previous turn its text pages, Next on
// the last page counts one repetition, Confirm counts one repetition from any
// page, and the next dhikr opens once all repetitions are done. Progress is
// kept per day, so leaving and coming back resumes where you stopped.
class AdhkarActivity final : public Activity {
 public:
  explicit AdhkarActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Adhkar", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Screen : uint8_t { Chooser, Reading, Complete };

  Screen screen = Screen::Chooser;
  DevotionLog::Session session = DevotionLog::MORNING;
  uint8_t chooserIndex = 0;

  std::vector<uint8_t> sessionAdhkar;  // indices into adhkar::ALL for the open session
  uint8_t pos = 0;                     // current dhikr within the session
  uint8_t reps = 0;                    // repetitions done of the current dhikr
  uint8_t textPage = 0;

  // Layout of the current dhikr.
  std::vector<std::string> lines;
  int linesPerPage = 1;
  int lineHeight = 0;
  uint8_t pageCount = 1;

  bool forceCleanRefresh = true;
  uint8_t fastRefreshesSinceClean = 0;

  void openSession(DevotionLog::Session s);
  void layoutCurrent();
  int textTop() const;
  void next();
  void previous();
  void countRepetition();
  void advanceDhikr();
  void storeProgress(bool done);

  void renderChooser();
  void renderReading();
  void renderComplete();
  void present();
};
