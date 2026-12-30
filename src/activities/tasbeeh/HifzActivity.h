#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "devotion/HifzPlan.h"
#include "devotion/Quran.h"

// Hifz: memorize the Quran a daily portion at a time, and review what is memorized.
//
// Overview: today's new ayahs, the review due, the daily amount and where new learning
// continues. Learning shows each ayah, then all of the portion's ayahs so far joined;
// Next/Previous turn pages and steps, OK goes to the next step. Review shows the first
// words of a memorized portion; recite it from memory, press OK to see the text, then
// rate it good (longer until the next review) or weak (again tomorrow).
class HifzActivity final : public Activity {
 public:
  explicit HifzActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Hifz", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Screen : uint8_t { Overview, Learn, LearnDone, ReviewCue, ReviewText, ReviewRate, ReviewDone, Picker };

  struct Line {
    std::string text;
    bool centered = false;  // the Basmala
  };

  HifzPlan plan;
  quran::Reader reader;
  Screen screen = Screen::Overview;
  uint8_t overviewIndex = 0;
  uint8_t pickerIndex = 0;

  // Paged text of the current step or review block.
  std::vector<Line> lines;
  int linesPerPage = 1;
  int lineHeight = 0;
  uint8_t textPage = 0;
  uint8_t pageCount = 1;

  // Review queue (block indices) and position in it.
  std::vector<uint16_t> reviewQueue;
  size_t reviewPos = 0;
  bool rateGood = true;
  uint16_t reviewedToday = 0;

  bool forceCleanRefresh = true;
  uint8_t fastRefreshesSinceClean = 0;

  void loopOverview(bool forward, bool backward, bool confirm, bool back);
  void loopPicker(bool forward, bool backward, bool pageForward, bool pageBackward, bool confirm, bool back);
  void openLearn();
  void layoutStep();
  void layoutBlock(uint16_t start, uint8_t count);
  void layoutAyahs(uint16_t start, uint8_t from, uint8_t to);
  void nextStep();
  void previousStep();
  void openReview();
  void showNextReview();

  int textTop() const;
  int textBottom() const;

  void renderOverview();
  void renderLearn();
  void renderMessage(const char* title, const char* line1, const char* line2);
  void renderReviewCue();
  void renderReviewText();
  void renderReviewRate();
  void renderPicker();
  void drawTextPage(int top);
  void present();
};
