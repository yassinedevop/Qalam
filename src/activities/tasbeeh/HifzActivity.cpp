#include "HifzActivity.h"

#include <FontCacheManager.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include <HalGPIO.h>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/CompactHeader.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr int TEXT_FONT = QALAM_FONT_ID;  // Amiri for Arabic, with tashkeel and Quranic marks
constexpr int EXTRA_LINE_GAP = 16;        // room for stacked harakat
constexpr int MAX_LINES = 600;
constexpr uint8_t FAST_REFRESHES_PER_CLEAN = 12;
constexpr uint8_t OVERVIEW_ROWS = 4;  // new ayahs, review, daily amount, continue from
constexpr int PICKER_PAGE = 10;
constexpr int CUE_WORDS = 3;

using Dir = BidiUtils::BidiBaseDir;

void drawRightAligned(const GfxRenderer& renderer, const int fontId, const int rightX, const int y, const char* text,
                      const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const int width = renderer.getTextWidth(fontId, text, style, Dir::RTL);
  renderer.drawText(fontId, rightX - width, y, text, true, style, Dir::RTL);
}

void drawCentered(const GfxRenderer& renderer, const int fontId, const int y, const char* text,
                  const EpdFontFamily::Style style = EpdFontFamily::REGULAR, const Dir dir = Dir::AUTO) {
  const int width = renderer.getTextWidth(fontId, text, style, dir);
  renderer.drawText(fontId, (renderer.getScreenWidth() - width) / 2, y, text, true, style, dir);
}

// "﴿١٢﴾" after an ayah, as in the mushaf.
void appendAyahMarker(std::string& out, const unsigned number) {
  out += "\xEF\xB4\xBF";  // U+FD3F
  quran::appendArabicNumber(out, number);
  out += "\xEF\xB4\xBE";  // U+FD3E
}

int percentOf(const uint32_t part, const uint32_t whole) {
  return whole ? static_cast<int>((part * 1000ULL / whole + 5) / 10) : 0;
}
}  // namespace

void HifzActivity::onEnter() {
  Activity::onEnter();
  quran::retry();
  plan.load();
  // Start on what is waiting: today's new ayahs, else the review.
  overviewIndex = (plan.doneToday() || plan.finished()) && !plan.dueBlocks().empty() ? 1 : 0;
  screen = Screen::Overview;
  forceCleanRefresh = true;
  requestUpdate();
}

void HifzActivity::onExit() {
  plan.save();
  Activity::onExit();
}

// ---------------------------------------------------------------------------
// Input

void HifzActivity::loop() {
  using B = MappedInputManager::Button;
  const bool back = mappedInput.wasReleased(B::Back);
  const bool confirm = mappedInput.wasReleased(B::Confirm);
  const bool right = mappedInput.wasPressed(B::Right);
  const bool left = mappedInput.wasPressed(B::Left);
  const bool down = mappedInput.wasPressed(B::Down) || mappedInput.wasPressed(B::PageForward);
  const bool up = mappedInput.wasPressed(B::Up) || mappedInput.wasPressed(B::PageBack);
  const bool forward = right || down;
  const bool backward = left || up;
  if (!back && !confirm && !forward && !backward) return;

  if (screen == Screen::Overview && (back || !quran::available())) {
    if (back || confirm) finish();
    return;
  }

  {
    RenderLock lock(*this);
    const Screen before = screen;
    switch (screen) {
      case Screen::Overview:
        loopOverview(forward, backward, confirm, back);
        break;
      case Screen::Picker:
        loopPicker(right, left, down, up, confirm, back);
        break;
      case Screen::Learn:
        if (back) {
          plan.save();
          screen = Screen::Overview;
        } else if (confirm) {
          textPage = pageCount - 1;  // OK: on to the next step
          nextStep();
        } else if (forward) {
          nextStep();
        } else if (backward) {
          previousStep();
        }
        break;
      case Screen::LearnDone:
      case Screen::ReviewDone:
        if (back || confirm) screen = Screen::Overview;
        break;
      case Screen::ReviewCue:
        if (back) {
          screen = Screen::Overview;
        } else if (confirm || forward) {
          screen = Screen::ReviewText;
        }
        break;
      case Screen::ReviewText:
        if (back) {
          screen = Screen::Overview;
        } else if (confirm || (forward && textPage + 1 >= pageCount)) {
          rateGood = true;
          screen = Screen::ReviewRate;
        } else if (forward) {
          textPage++;
        } else if (backward && textPage > 0) {
          textPage--;
        }
        break;
      case Screen::ReviewRate:
        if (back) {
          screen = Screen::ReviewText;
        } else if (left) {
          plan.rate(reviewQueue[reviewPos], false);
          showNextReview();
        } else if (right || confirm) {
          plan.rate(reviewQueue[reviewPos], true);
          showNextReview();
        }
        break;
    }
    if (screen != before) forceCleanRefresh = true;
  }
  requestUpdate();
}

void HifzActivity::loopOverview(const bool forward, const bool backward, const bool confirm, const bool back) {
  (void)back;
  if (forward) {
    overviewIndex = static_cast<uint8_t>((overviewIndex + 1) % OVERVIEW_ROWS);
  } else if (backward) {
    overviewIndex = static_cast<uint8_t>((overviewIndex + OVERVIEW_ROWS - 1) % OVERVIEW_ROWS);
  } else if (confirm) {
    switch (overviewIndex) {
      case 0:
        if (!plan.finished()) openLearn();
        break;
      case 1:
        openReview();
        break;
      case 2:
        plan.cycleTarget();
        plan.save();
        break;
      default: {
        uint8_t surah = 0;
        uint16_t ayah = 0;
        quran::locate(std::min<uint16_t>(plan.nextAyah, quran::ayahCount() - 1), surah, ayah);
        pickerIndex = surah;
        screen = Screen::Picker;
        break;
      }
    }
  }
}

void HifzActivity::loopPicker(const bool forward, const bool backward, const bool pageForward,
                              const bool pageBackward, const bool confirm, const bool back) {
  const int count = quran::kSurahCount;
  if (back) {
    screen = Screen::Overview;
  } else if (confirm) {
    plan.setStart(quran::surahFirstAyah(pickerIndex));
    plan.save();
    screen = Screen::Overview;
  } else if (forward) {
    pickerIndex = static_cast<uint8_t>((pickerIndex + 1) % count);
  } else if (backward) {
    pickerIndex = static_cast<uint8_t>((pickerIndex + count - 1) % count);
  } else if (pageForward) {
    pickerIndex = static_cast<uint8_t>(std::min(pickerIndex + PICKER_PAGE, count - 1));
  } else if (pageBackward) {
    pickerIndex = static_cast<uint8_t>(std::max(pickerIndex - PICKER_PAGE, 0));
  }
}

// ---------------------------------------------------------------------------
// Learning

void HifzActivity::openLearn() {
  if (plan.doneToday()) plan.session = HifzPlan::Session{};  // learn more today: the next portion
  plan.startSession();
  if (!plan.sessionInProgress()) return;
  plan.save();
  textPage = 0;
  layoutStep();
  screen = Screen::Learn;
}

void HifzActivity::layoutStep() {
  uint8_t ayah = 1;
  bool joined = false;
  HifzPlan::stepAt(plan.session.step, ayah, joined);
  layoutAyahs(plan.session.start, joined ? 1 : ayah, ayah);
}

void HifzActivity::layoutBlock(const uint16_t start, const uint8_t count) { layoutAyahs(start, 1, count); }

// Lays out ayahs from..to (1-based within the portion starting at `start`) as one
// flowing passage with ayah markers; a Basmala gets its own centred line.
void HifzActivity::layoutAyahs(const uint16_t start, const uint8_t from, const uint8_t to) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth() - 2 * metrics.contentSidePadding;
  lines.clear();

  std::string paragraph;
  auto flush = [&]() {
    if (paragraph.empty()) return;
    for (auto& text : renderer.wrappedText(TEXT_FONT, paragraph.c_str(), width, MAX_LINES)) {
      lines.push_back(Line{std::move(text), false});
    }
    paragraph.clear();
  };

  std::string text;
  for (uint8_t k = from; k <= to; ++k) {
    const uint16_t index = static_cast<uint16_t>(start + k - 1);
    if (!reader.ayah(index, text)) continue;
    uint8_t surah = 0;
    uint16_t ayahNumber = 0;
    quran::locate(index, surah, ayahNumber);
    // A surah opens with the Basmala on its own line (not At-Tawbah).
    if (ayahNumber == 1 && surah != quran::kTawbah) {
      flush();
      lines.push_back(Line{quran::basmala(), true});
    }
    if (!paragraph.empty()) paragraph += ' ';
    paragraph += text;
    paragraph += ' ';
    appendAyahMarker(paragraph, ayahNumber);
  }
  flush();

  lineHeight = renderer.getLineHeightForText(TEXT_FONT, "\xD9\xB1\xD9\x84\xD9\x84\xD9\x91\xD9\x8E\xD9\x87\xD9\x90") +
               EXTRA_LINE_GAP;
  linesPerPage = std::max(1, (textBottom() - textTop()) / std::max(1, lineHeight));
  pageCount = static_cast<uint8_t>(
      std::clamp<size_t>((lines.size() + linesPerPage - 1) / linesPerPage, 1, 255));
  if (textPage >= pageCount) textPage = pageCount - 1;
}

void HifzActivity::nextStep() {
  if (textPage + 1 < pageCount) {
    textPage++;
    return;
  }
  const uint8_t steps = HifzPlan::stepCount(plan.session.count);
  if (plan.session.step + 1 >= steps) {
    plan.completeSession();
    plan.save();
    screen = Screen::LearnDone;
    return;
  }
  plan.session.step++;
  plan.save();
  textPage = 0;
  layoutStep();
  forceCleanRefresh = true;
}

void HifzActivity::previousStep() {
  if (textPage > 0) {
    textPage--;
    return;
  }
  if (plan.session.step == 0) return;
  plan.session.step--;
  textPage = 0;
  layoutStep();
  forceCleanRefresh = true;
}

// ---------------------------------------------------------------------------
// Review

void HifzActivity::openReview() {
  reviewQueue = plan.dueBlocks();
  reviewPos = 0;
  reviewedToday = 0;
  if (reviewQueue.empty()) {
    screen = Screen::ReviewDone;
    return;
  }
  const auto& b = plan.blocks[reviewQueue[0]];
  textPage = 0;
  layoutBlock(b.start, b.count);
  screen = Screen::ReviewCue;
}

void HifzActivity::showNextReview() {
  plan.save();
  reviewedToday++;
  reviewPos++;
  if (reviewPos >= reviewQueue.size()) {
    screen = Screen::ReviewDone;
    return;
  }
  const auto& b = plan.blocks[reviewQueue[reviewPos]];
  textPage = 0;
  layoutBlock(b.start, b.count);
  screen = Screen::ReviewCue;
}

// ---------------------------------------------------------------------------
// Drawing

int HifzActivity::textTop() const {
  // Below the step line, plus room for the marks that sit above Arabic letters.
  const auto& metrics = UITheme::getInstance().getMetrics();
  return CompactHeader::contentTop(metrics) + renderer.getLineHeight(SMALL_FONT_ID) + 12 + lineHeight / 3;
}

int HifzActivity::textBottom() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing - 30;
}

void HifzActivity::render(RenderLock&&) {
  switch (screen) {
    case Screen::Overview:
      renderOverview();
      break;
    case Screen::Learn:
      renderLearn();
      break;
    case Screen::LearnDone: {
      const std::string range = quran::rangeLabel(plan.session.start, plan.session.count);
      renderMessage(range.c_str(), tr(STR_HIFZ_SESSION_DONE), "تقبل الله منا ومنكم");
      break;
    }
    case Screen::ReviewDone:
      renderMessage(tr(STR_HIFZ_REVIEW), reviewedToday ? tr(STR_HIFZ_REVIEW_DONE) : tr(STR_HIFZ_NOTHING_DUE),
                    reviewedToday ? "تقبل الله منا ومنكم" : "");
      break;
    case Screen::ReviewCue:
      renderReviewCue();
      break;
    case Screen::ReviewText:
      renderReviewText();
      break;
    case Screen::ReviewRate:
      renderReviewRate();
      break;
    case Screen::Picker:
      renderPicker();
      break;
  }
}

void HifzActivity::renderOverview() {
  if (!quran::available()) {
    renderMessage(tr(STR_HIFZ), tr(STR_HIFZ_NO_TEXT), quran::kPath);
    return;
  }
  renderer.clearScreen();
  CompactHeader::drawTitleWithoutStatus(renderer, tr(STR_HIFZ));

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int screenWidth = renderer.getScreenWidth();
  const int x = metrics.contentSidePadding;
  const int w = screenWidth - 2 * x;
  int y = CompactHeader::contentTop(metrics) + 8;

  // Progress across the whole Quran.
  const uint32_t memorized = plan.memorizedAyahs();
  char line[96];
  snprintf(line, sizeof(line), "%s: %lu / %u  (%d%%)", tr(STR_HIFZ_MEMORIZED), static_cast<unsigned long>(memorized),
           static_cast<unsigned>(quran::ayahCount()), percentOf(memorized, quran::ayahCount()));
  renderer.drawText(UI_10_FONT_ID, x, y, line, true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(UI_10_FONT_ID) + 6;
  const int barH = 10;
  renderer.drawRoundedRect(x, y, w, barH, 1, barH / 2, true);
  const int filled = static_cast<int>((w - 4) * static_cast<uint64_t>(memorized) / quran::ayahCount());
  if (filled > 0) renderer.fillRoundedRect(x + 2, y + 2, filled, barH - 4, (barH - 4) / 2, Color::Black);
  y += barH + 6;
  if (!plan.finished()) {
    const uint32_t left = quran::ayahCount() - std::min<uint32_t>(plan.nextAyah, quran::ayahCount());
    snprintf(line, sizeof(line), tr(STR_HIFZ_DAYS_LEFT_FORMAT),
             static_cast<unsigned>((left + plan.dailyTarget - 1) / plan.dailyTarget));
    renderer.drawText(SMALL_FONT_ID, x, y, line);
  }
  y += renderer.getLineHeight(SMALL_FONT_ID) + 16;

  // Rows: label on the left, value on the right (Arabic values read right to left).
  const int rowH = renderer.getLineHeight(UI_12_FONT_ID) + renderer.getLineHeight(SMALL_FONT_ID) + 26;
  const int gap = 12;
  for (uint8_t i = 0; i < OVERVIEW_ROWS; i++) {
    const bool selected = overviewIndex == i;
    renderer.drawRoundedRect(x, y, w, rowH, selected ? 4 : 1, 12, true);
    const char* label = "";
    std::string value;
    std::string detail;
    switch (i) {
      case 0: {
        label = tr(STR_HIFZ_NEW);
        if (plan.finished()) {
          detail = tr(STR_HIFZ_COMPLETE);
          break;
        }
        uint16_t start = 0;
        uint8_t count = 0;
        uint8_t step = 0;
        if (plan.sessionInProgress() || plan.doneToday()) {
          start = plan.session.start;
          count = plan.session.count;
          step = plan.session.step;
        } else {
          plan.nextPortion(start, count);
        }
        value = quran::rangeLabel(start, count);
        if (plan.doneToday()) {
          detail = tr(STR_ADHKAR_DONE_TODAY);
        } else if (plan.sessionInProgress()) {
          snprintf(line, sizeof(line), "%u / %u", static_cast<unsigned>(step + 1),
                   static_cast<unsigned>(HifzPlan::stepCount(count)));
          detail = line;
        } else {
          detail = tr(STR_HIFZ_START);
        }
        break;
      }
      case 1: {
        label = tr(STR_HIFZ_REVIEW);
        const size_t due = plan.dueBlocks().size();
        if (due) {
          snprintf(line, sizeof(line), tr(STR_HIFZ_DUE_FORMAT), static_cast<unsigned>(due));
          detail = line;
        } else {
          detail = tr(STR_HIFZ_NOTHING_DUE);
        }
        break;
      }
      case 2:
        label = tr(STR_HIFZ_DAILY);
        snprintf(line, sizeof(line), "%u", static_cast<unsigned>(plan.dailyTarget));
        value = line;
        break;
      default: {
        label = tr(STR_HIFZ_START_FROM);
        uint8_t surah = 0;
        uint16_t ayah = 0;
        quran::locate(std::min<uint16_t>(plan.nextAyah, quran::ayahCount() - 1), surah, ayah);
        value = quran::surahName(surah);
        detail = quran::riwayah();
        break;
      }
    }
    renderer.drawText(UI_12_FONT_ID, x + 18, y + 8, label, true, EpdFontFamily::BOLD);
    if (!value.empty()) drawRightAligned(renderer, UI_12_FONT_ID, x + w - 18, y + 4, value.c_str());
    if (!detail.empty()) {
      const int detailY = y + rowH - renderer.getLineHeight(SMALL_FONT_ID) - 10;
      if (static_cast<uint8_t>(detail[0]) >= 0xD8) {
        drawRightAligned(renderer, SMALL_FONT_ID, x + w - 18, detailY - 10, detail.c_str());
      } else {
        renderer.drawText(SMALL_FONT_ID, x + 18, detailY, detail.c_str());
      }
    }
    y += rowH + gap;
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), "<", ">");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void HifzActivity::drawTextPage(const int top) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int right = renderer.getScreenWidth() - metrics.contentSidePadding;
  const size_t first = static_cast<size_t>(textPage) * linesPerPage;
  const size_t last = std::min(lines.size(), first + linesPerPage);
  int y = top;
  for (size_t i = first; i < last; i++) {
    if (lines[i].centered) {
      drawCentered(renderer, TEXT_FONT, y, lines[i].text.c_str(), EpdFontFamily::REGULAR, Dir::RTL);
    } else {
      drawRightAligned(renderer, TEXT_FONT, right, y, lines[i].text.c_str());
    }
    y += lineHeight;
  }
}

void HifzActivity::renderLearn() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int screenWidth = renderer.getScreenWidth();
  const int right = screenWidth - metrics.contentSidePadding;

  // Load the page's glyphs in one pass instead of unpacking font groups glyph by glyph.
  auto* fcm = renderer.getFontCacheManager();
  auto scope = fcm->createPrewarmScope();
  drawTextPage(textTop());
  scope.endScanAndPrewarm();

  renderer.clearScreen();
  const std::string title = quran::rangeLabel(plan.session.start, plan.session.count);
  CompactHeader::drawTitleWithoutStatus(renderer, title.c_str());

  // Step line: which ayahs are on screen, and the page.
  uint8_t ayah = 1;
  bool joined = false;
  HifzPlan::stepAt(plan.session.step, ayah, joined);
  char step[64];
  if (joined) {
    snprintf(step, sizeof(step), "%s 1-%u", tr(STR_HIFZ_AYAHS), static_cast<unsigned>(ayah));
  } else {
    snprintf(step, sizeof(step), "%s %u", tr(STR_HIFZ_AYAH), static_cast<unsigned>(ayah));
  }
  renderer.drawText(SMALL_FONT_ID, metrics.contentSidePadding, CompactHeader::contentTop(metrics), step, true,
                    EpdFontFamily::BOLD);
  if (pageCount > 1) {
    char pageLabel[16];
    snprintf(pageLabel, sizeof(pageLabel), "%u/%u", static_cast<unsigned>(textPage + 1),
             static_cast<unsigned>(pageCount));
    const int w = renderer.getTextWidth(SMALL_FONT_ID, pageLabel);
    renderer.drawText(SMALL_FONT_ID, right - w, CompactHeader::contentTop(metrics), pageLabel);
  }

  drawTextPage(textTop());

  // Footer: steps through the portion.
  const uint8_t steps = HifzPlan::stepCount(plan.session.count);
  const int barY = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing - 14;
  const int barW = std::min(screenWidth - 2 * metrics.contentSidePadding, 320);
  const int barX = (screenWidth - barW) / 2;
  renderer.drawRoundedRect(barX, barY, barW, 10, 1, 5, true);
  const int filled = (barW - 4) * (plan.session.step + 1) / std::max<int>(1, steps);
  if (filled > 0) renderer.fillRoundedRect(barX + 2, barY + 2, filled, 6, 3, Color::Black);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_NEXT_SHORT), "<", ">");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void HifzActivity::renderMessage(const char* title, const char* line1, const char* line2) {
  renderer.clearScreen();
  CompactHeader::drawTitleWithoutStatus(renderer, tr(STR_HIFZ));
  const int titleH = renderer.getLineHeightForText(UI_12_FONT_ID, title) + 20;
  const int line1H = renderer.getLineHeight(UI_12_FONT_ID) + 24;
  const int line2H = (line2 && *line2) ? renderer.getLineHeightForText(TEXT_FONT, line2) : 0;
  int y = (renderer.getScreenHeight() - titleH - line1H - line2H) / 2;
  drawCentered(renderer, UI_12_FONT_ID, y, title, EpdFontFamily::BOLD);
  y += titleH;
  const int width = renderer.getScreenWidth() - 40;
  for (const auto& l : renderer.wrappedText(UI_10_FONT_ID, line1, width, 3)) {
    drawCentered(renderer, UI_10_FONT_ID, y, l.c_str());
    y += renderer.getLineHeight(UI_10_FONT_ID);
  }
  y += line1H - renderer.getLineHeight(UI_10_FONT_ID);
  if (line2H) {
    const bool arabic = static_cast<uint8_t>(line2[0]) >= 0xD8;
    drawCentered(renderer, arabic ? TEXT_FONT : SMALL_FONT_ID, y, line2, EpdFontFamily::REGULAR,
                 arabic ? Dir::RTL : Dir::LTR);
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_OK_BUTTON), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void HifzActivity::renderReviewCue() {
  renderer.clearScreen();
  const auto& b = plan.blocks[reviewQueue[reviewPos]];
  const std::string title = quran::rangeLabel(b.start, b.count);
  CompactHeader::drawTitleWithoutStatus(renderer, title.c_str());

  const auto& metrics = UITheme::getInstance().getMetrics();
  char position[32];
  snprintf(position, sizeof(position), "%u / %u", static_cast<unsigned>(reviewPos + 1),
           static_cast<unsigned>(reviewQueue.size()));
  renderer.drawText(SMALL_FONT_ID, metrics.contentSidePadding, CompactHeader::contentTop(metrics), position, true,
                    EpdFontFamily::BOLD);

  // The first words of the passage as a cue.
  std::string cue;
  std::string text;
  if (reader.ayah(b.start, text)) {
    size_t pos = 0;
    for (int w = 0; w < CUE_WORDS; ++w) {
      const size_t next = text.find(' ', pos);
      if (next == std::string::npos) {
        pos = text.size();
        break;
      }
      pos = next + 1;
    }
    cue = text.substr(0, pos);
    while (!cue.empty() && cue.back() == ' ') cue.pop_back();
    if (pos < text.size()) cue += " \xE2\x80\xA6";  // …
  }
  const int cueH = renderer.getLineHeightForText(TEXT_FONT, cue.c_str());
  const int hintH = renderer.getLineHeight(UI_10_FONT_ID);
  int y = (renderer.getScreenHeight() - cueH - 30 - hintH * 2) / 2;
  const int width = renderer.getScreenWidth() - 2 * metrics.contentSidePadding;
  for (const auto& l : renderer.wrappedText(TEXT_FONT, cue.c_str(), width, 3)) {
    drawCentered(renderer, TEXT_FONT, y, l.c_str(), EpdFontFamily::REGULAR, Dir::RTL);
    y += cueH + EXTRA_LINE_GAP;
  }
  y += 20;
  for (const auto& l : renderer.wrappedText(UI_10_FONT_ID, tr(STR_HIFZ_RECITE), width, 3)) {
    drawCentered(renderer, UI_10_FONT_ID, y, l.c_str());
    y += hintH;
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_HIFZ_SHOW), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void HifzActivity::renderReviewText() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  auto* fcm = renderer.getFontCacheManager();
  auto scope = fcm->createPrewarmScope();
  drawTextPage(textTop());
  scope.endScanAndPrewarm();

  renderer.clearScreen();
  const auto& b = plan.blocks[reviewQueue[reviewPos]];
  const std::string title = quran::rangeLabel(b.start, b.count);
  CompactHeader::drawTitleWithoutStatus(renderer, title.c_str());
  char position[32];
  snprintf(position, sizeof(position), "%u / %u", static_cast<unsigned>(reviewPos + 1),
           static_cast<unsigned>(reviewQueue.size()));
  renderer.drawText(SMALL_FONT_ID, metrics.contentSidePadding, CompactHeader::contentTop(metrics), position, true,
                    EpdFontFamily::BOLD);
  if (pageCount > 1) {
    char pageLabel[16];
    snprintf(pageLabel, sizeof(pageLabel), "%u/%u", static_cast<unsigned>(textPage + 1),
             static_cast<unsigned>(pageCount));
    const int w = renderer.getTextWidth(SMALL_FONT_ID, pageLabel);
    renderer.drawText(SMALL_FONT_ID, renderer.getScreenWidth() - metrics.contentSidePadding - w,
                      CompactHeader::contentTop(metrics), pageLabel);
  }
  drawTextPage(textTop());

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_NEXT_SHORT), "<", ">");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void HifzActivity::renderReviewRate() {
  renderer.clearScreen();
  const auto& b = plan.blocks[reviewQueue[reviewPos]];
  const std::string title = quran::rangeLabel(b.start, b.count);
  CompactHeader::drawTitleWithoutStatus(renderer, title.c_str());

  const int screenWidth = renderer.getScreenWidth();
  const int questionH = renderer.getLineHeight(UI_12_FONT_ID);
  const int boxH = renderer.getLineHeight(UI_12_FONT_ID) + 40;
  int y = (renderer.getScreenHeight() - questionH - 30 - boxH) / 2;
  drawCentered(renderer, UI_12_FONT_ID, y, tr(STR_HIFZ_HOW_WAS_IT), EpdFontFamily::BOLD);
  y += questionH + 30;

  // Weak on the left, good on the right, like the buttons under them.
  const int gap = 16;
  const int boxW = std::min(200, (screenWidth - 3 * gap) / 2);
  const int startX = (screenWidth - 2 * boxW - gap) / 2;
  const char* labels2[2] = {tr(STR_HIFZ_WEAK), tr(STR_HIFZ_GOOD)};
  for (int i = 0; i < 2; ++i) {
    const int bx = startX + i * (boxW + gap);
    renderer.drawRoundedRect(bx, y, boxW, boxH, i == 1 ? 3 : 1, 14, true);
    const int tw = renderer.getTextWidth(UI_12_FONT_ID, labels2[i], EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, bx + (boxW - tw) / 2, y + 20, labels2[i], true, EpdFontFamily::BOLD);
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_HIFZ_GOOD), tr(STR_HIFZ_WEAK), tr(STR_HIFZ_GOOD));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void HifzActivity::renderPicker() {
  renderer.clearScreen();
  CompactHeader::drawTitleWithoutStatus(renderer, tr(STR_HIFZ_CHOOSE_SURAH));

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int x = metrics.contentSidePadding;
  const int w = renderer.getScreenWidth() - 2 * x;
  const int top = CompactHeader::contentTop(metrics) + 4;
  const int bottom = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const int rowH = renderer.getLineHeightForText(UI_10_FONT_ID, "\xD8\xA7") + 8;
  const int perPage = std::max(1, (bottom - top) / rowH);
  const int first = (pickerIndex / perPage) * perPage;

  for (int i = first; i < quran::kSurahCount && i < first + perPage; ++i) {
    const int y = top + (i - first) * rowH;
    const bool selected = i == pickerIndex;
    if (selected) renderer.drawRoundedRect(x, y, w, rowH, 2, 8, true);
    std::string name;
    quran::appendArabicNumber(name, static_cast<unsigned>(i + 1));
    name += ". ";
    name += quran::surahName(static_cast<uint8_t>(i));
    drawRightAligned(renderer, UI_10_FONT_ID, x + w - 12, y + 2, name.c_str());
    char count[16];
    snprintf(count, sizeof(count), "%u", static_cast<unsigned>(quran::surahAyahCount(static_cast<uint8_t>(i))));
    renderer.drawText(SMALL_FONT_ID, x + 12, y + (rowH - renderer.getLineHeight(SMALL_FONT_ID)) / 2, count);
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), "<", ">");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void HifzActivity::present() {
  // Fast refresh for page turns; a cleaner refresh on screen changes and every dozen
  // updates to clear ghosting.
  if (forceCleanRefresh || fastRefreshesSinceClean >= FAST_REFRESHES_PER_CLEAN) {
    if (gpio.deviceIsX3() && SETTINGS.refreshAction == CrossPointSettings::REFRESH_ACTION_BW_REINFORCEMENT) {
      // The reader's "No Flash (X3)" cleanup: clears ghosting without a black flash.
      renderer.displayGrayscaleBase(HalDisplay::FAST_REFRESH);
    } else {
      renderer.displayBuffer(HalDisplay::HALF_REFRESH);
    }
    fastRefreshesSinceClean = 0;
    forceCleanRefresh = false;
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    fastRefreshesSinceClean++;
  }
}
