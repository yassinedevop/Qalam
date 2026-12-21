#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "devotion/DevotionLog.h"

// Adhkar from Hisn al-Muslim: morning, evening and after the prayer.
//
// A chooser picks the session (morning or evening is pre-selected from the time of
// day). In a session each dhikr is shown on its own; Next / Previous turn its text
// pages, Next on the last page counts one repetition, Confirm counts one repetition
// from any page, and the next dhikr opens once all repetitions are done.
// Morning and evening progress is kept for the day. The after-prayer adhkar are
// read five times a day, so they start from the top each time and every completion
// is counted in the daily log.
class AdhkarActivity final : public Activity {
 public:
  // openCurrentSession: skip the chooser and open the morning or evening adhkar for the
  // time of day; Back then returns to the caller.
  explicit AdhkarActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool openCurrentSession = false)
      : Activity("Adhkar", renderer, mappedInput), directSession(openCurrentSession) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

  enum class Kind : uint8_t { Morning = 0, Evening, AfterPrayer, AfterFajrMaghrib, Count };

  // Morning from 3:00 until 15:00 (around Asr), evening otherwise.
  static Kind currentDailySession();
  static uint8_t sessionLength(Kind k);

 private:
  enum class Screen : uint8_t { Chooser, Reading, Complete };

  Screen screen = Screen::Chooser;
  bool directSession = false;
  Kind kind = Kind::Morning;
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

  void openSession(Kind k);
  void startFromTop();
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
