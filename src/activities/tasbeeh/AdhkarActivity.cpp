#include "AdhkarActivity.h"

#include <FontCacheManager.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/CompactHeader.h"
#include "components/UITheme.h"
#include "devotion/AdhkarData.h"
#include "fontIds.h"

namespace {
constexpr int TEXT_FONT = QALAM_FONT_ID;  // Amiri for Arabic, with tashkeel and Quranic marks
constexpr int EXTRA_LINE_GAP = 16;        // room for stacked harakat
constexpr uint8_t FAST_REFRESHES_PER_CLEAN = 12;

const char* sessionTitle(const DevotionLog::Session s) {
  return s == DevotionLog::MORNING ? "أذكار الصباح" : "أذكار المساء";
}

bool belongsTo(const adhkar::Dhikr& d, const DevotionLog::Session s) {
  if (d.session == adhkar::Session::Both) return true;
  return s == DevotionLog::MORNING ? d.session == adhkar::Session::MorningOnly
                                   : d.session == adhkar::Session::EveningOnly;
}

uint8_t sessionSize(const DevotionLog::Session s) {
  uint8_t n = 0;
  for (const auto& d : adhkar::ALL) n += belongsTo(d, s) ? 1 : 0;
  return n;
}

// Morning adhkar from 3:00 until 15:00 (around Asr), evening adhkar otherwise.
DevotionLog::Session sessionForNow() {
  ReadingStatsDateTime now;
  if (!getCurrentLocalReadingStatsDateTime(now)) return DevotionLog::MORNING;
  return (now.hour >= 3 && now.hour < 15) ? DevotionLog::MORNING : DevotionLog::EVENING;
}

void drawRightAligned(const GfxRenderer& renderer, const int fontId, const int rightX, const int y, const char* text,
                      const bool black = true, const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const int width = renderer.getTextWidth(fontId, text, style, BidiUtils::BidiBaseDir::RTL);
  renderer.drawText(fontId, rightX - width, y, text, black, style, BidiUtils::BidiBaseDir::RTL);
}

void drawCentered(const GfxRenderer& renderer, const int fontId, const int y, const char* text,
                  const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const int width = renderer.getTextWidth(fontId, text, style);
  renderer.drawText(fontId, (renderer.getScreenWidth() - width) / 2, y, text, true, style);
}
}  // namespace

void AdhkarActivity::onEnter() {
  Activity::onEnter();
  chooserIndex = sessionForNow() == DevotionLog::MORNING ? 0 : 1;
  (void)devotionLog.today();  // load the log and roll the day before the chooser shows progress
  requestUpdate();
}

void AdhkarActivity::onExit() {
  devotionLog.save();
  Activity::onExit();
}

void AdhkarActivity::openSession(const DevotionLog::Session s) {
  session = s;
  sessionAdhkar.clear();
  for (uint8_t i = 0; i < adhkar::COUNT; i++) {
    if (belongsTo(adhkar::ALL[i], s)) sessionAdhkar.push_back(i);
  }

  const auto& day = devotionLog.today();
  if (day.adhkarDone[s]) {
    screen = Screen::Complete;
  } else {
    pos = std::min<uint8_t>(day.adhkarPos[s], static_cast<uint8_t>(sessionAdhkar.size() - 1));
    reps = day.adhkarReps[s];
    textPage = 0;
    screen = Screen::Reading;
    layoutCurrent();
  }
  forceCleanRefresh = true;
}

int AdhkarActivity::textTop() const {
  // Below the position line, plus room for the marks that sit above Arabic letters.
  const auto& metrics = UITheme::getInstance().getMetrics();
  return CompactHeader::contentTop(metrics) + renderer.getLineHeight(SMALL_FONT_ID) + 12 + lineHeight / 3;
}

void AdhkarActivity::layoutCurrent() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int textWidth = renderer.getScreenWidth() - 2 * metrics.contentSidePadding;
  const auto& dhikr = adhkar::ALL[sessionAdhkar[pos]];

  lines = renderer.wrappedText(TEXT_FONT, dhikr.text, textWidth, 200);
  lineHeight = renderer.getLineHeightForText(TEXT_FONT, dhikr.text) + EXTRA_LINE_GAP;

  const int top = textTop();
  const int bottom = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing -
                     renderer.getLineHeight(UI_12_FONT_ID) - 30;  // footer: repetitions + bar
  linesPerPage = std::max(1, (bottom - top) / std::max(1, lineHeight));
  pageCount = static_cast<uint8_t>(std::max<size_t>(1, (lines.size() + linesPerPage - 1) / linesPerPage));
  if (textPage >= pageCount) textPage = pageCount - 1;
}

void AdhkarActivity::storeProgress(const bool done) {
  devotionLog.setAdhkarProgress(session, pos, reps, done);
}

void AdhkarActivity::advanceDhikr() {
  reps = 0;
  textPage = 0;
  if (pos + 1 >= sessionAdhkar.size()) {
    storeProgress(true);
    devotionLog.resetAdhkar(session);  // a new reading next time starts from the top
    devotionLog.save();
    screen = Screen::Complete;
    forceCleanRefresh = true;
    return;
  }
  pos++;
  storeProgress(false);
  layoutCurrent();
}

void AdhkarActivity::countRepetition() {
  const auto& dhikr = adhkar::ALL[sessionAdhkar[pos]];
  reps++;
  if (reps >= dhikr.repeat) {
    advanceDhikr();
    return;
  }
  textPage = 0;  // read it again from the start
  storeProgress(false);
}

void AdhkarActivity::next() {
  if (textPage + 1 < pageCount) {
    textPage++;
    return;
  }
  countRepetition();
}

void AdhkarActivity::previous() {
  if (textPage > 0) {
    textPage--;
    return;
  }
  if (pos == 0) return;
  pos--;
  reps = 0;
  textPage = 0;
  storeProgress(false);
  layoutCurrent();
}

void AdhkarActivity::loop() {
  using B = MappedInputManager::Button;
  const bool back = mappedInput.wasReleased(B::Back);
  const bool confirm = mappedInput.wasReleased(B::Confirm);
  const bool forward =
      mappedInput.wasPressed(B::Right) || mappedInput.wasPressed(B::Down) || mappedInput.wasPressed(B::PageForward);
  const bool backward =
      mappedInput.wasPressed(B::Left) || mappedInput.wasPressed(B::Up) || mappedInput.wasPressed(B::PageBack);

  if (!back && !confirm && !forward && !backward) return;

  if (screen == Screen::Chooser && back) {
    finish();
    return;
  }

  {
    RenderLock lock(*this);
    switch (screen) {
      case Screen::Chooser:
        if (forward || backward) {
          chooserIndex ^= 1;
        } else if (confirm) {
          openSession(chooserIndex == 0 ? DevotionLog::MORNING : DevotionLog::EVENING);
        }
        break;
      case Screen::Reading:
        if (back) {
          devotionLog.save();
          screen = Screen::Chooser;
          forceCleanRefresh = true;
        } else if (confirm) {
          countRepetition();
        } else if (forward) {
          next();
        } else if (backward) {
          previous();
        }
        break;
      case Screen::Complete:
        if (back) {
          screen = Screen::Chooser;
          forceCleanRefresh = true;
        } else if (confirm) {
          // Read the session again.
          devotionLog.resetAdhkar(session);
          pos = 0;
          reps = 0;
          textPage = 0;
          screen = Screen::Reading;
          sessionAdhkar.clear();
          for (uint8_t i = 0; i < adhkar::COUNT; i++) {
            if (belongsTo(adhkar::ALL[i], session)) sessionAdhkar.push_back(i);
          }
          layoutCurrent();
          forceCleanRefresh = true;
        }
        break;
    }
  }
  requestUpdate();
}

void AdhkarActivity::render(RenderLock&&) {
  switch (screen) {
    case Screen::Chooser:
      renderChooser();
      break;
    case Screen::Reading:
      renderReading();
      break;
    case Screen::Complete:
      renderComplete();
      break;
  }
}

void AdhkarActivity::renderChooser() {
  renderer.clearScreen();
  CompactHeader::drawTitleWithoutStatus(renderer, tr(STR_ADHKAR));

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int screenWidth = renderer.getScreenWidth();
  const int x = metrics.contentSidePadding;
  const int w = screenWidth - 2 * x;
  const int rowH = renderer.getLineHeight(UI_12_FONT_ID) * 2 + 30;
  int y = CompactHeader::contentTop(metrics) + 30;

  const auto& day = devotionLog.today();
  for (uint8_t i = 0; i < 2; i++) {
    const auto s = i == 0 ? DevotionLog::MORNING : DevotionLog::EVENING;
    const bool selected = chooserIndex == i;
    renderer.drawRoundedRect(x, y, w, rowH, selected ? 4 : 1, 12, true);

    const int right = x + w - 18;
    const int nameY = y + 14;
    drawRightAligned(renderer, UI_12_FONT_ID, right, nameY, sessionTitle(s), true, EpdFontFamily::BOLD);

    char status[40];
    if (day.adhkarDone[s]) {
      snprintf(status, sizeof(status), "%s", tr(STR_ADHKAR_DONE_TODAY));
    } else if (day.adhkarPos[s] > 0 || day.adhkarReps[s] > 0) {
      snprintf(status, sizeof(status), "%u / %u", static_cast<unsigned>(day.adhkarPos[s]),
               static_cast<unsigned>(sessionSize(s)));
    } else {
      snprintf(status, sizeof(status), "%u %s", static_cast<unsigned>(sessionSize(s)), tr(STR_ADHKAR_ITEMS));
    }
    renderer.drawText(SMALL_FONT_ID, x + 18, y + rowH - renderer.getLineHeight(SMALL_FONT_ID) - 14, status);
    y += rowH + 24;
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), "<", ">");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void AdhkarActivity::renderReading() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int screenWidth = renderer.getScreenWidth();
  const int right = screenWidth - metrics.contentSidePadding;
  const int top = textTop();
  const auto& dhikr = adhkar::ALL[sessionAdhkar[pos]];
  const size_t first = static_cast<size_t>(textPage) * linesPerPage;
  const size_t last = std::min(lines.size(), first + linesPerPage);

  auto drawLines = [&]() {
    int y = top;
    for (size_t i = first; i < last; i++) {
      drawRightAligned(renderer, TEXT_FONT, right, y, lines[i].c_str());
      y += lineHeight;
    }
  };

  // Load the page's glyphs in one pass instead of unpacking font groups glyph by glyph.
  auto* fcm = renderer.getFontCacheManager();
  auto scope = fcm->createPrewarmScope();
  drawLines();
  scope.endScanAndPrewarm();

  renderer.clearScreen();
  CompactHeader::drawTitleWithoutStatus(renderer, sessionTitle(session));

  char position[24];
  snprintf(position, sizeof(position), "%u / %u", static_cast<unsigned>(pos + 1),
           static_cast<unsigned>(sessionAdhkar.size()));
  renderer.drawText(SMALL_FONT_ID, metrics.contentSidePadding, CompactHeader::contentTop(metrics), position);
  if (pageCount > 1) {
    char pageLabel[24];
    snprintf(pageLabel, sizeof(pageLabel), "%u/%u", static_cast<unsigned>(textPage + 1),
             static_cast<unsigned>(pageCount));
    const int w = renderer.getTextWidth(SMALL_FONT_ID, pageLabel);
    renderer.drawText(SMALL_FONT_ID, right - w, CompactHeader::contentTop(metrics), pageLabel);
  }

  drawLines();

  // Footer: repetitions and progress.
  const int footerBottom = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const int barY = footerBottom - 14;
  const int countY = barY - renderer.getLineHeight(UI_12_FONT_ID) - 6;
  char count[24];
  snprintf(count, sizeof(count), "%u / %u", static_cast<unsigned>(reps), static_cast<unsigned>(dhikr.repeat));
  drawCentered(renderer, UI_12_FONT_ID, countY, count, EpdFontFamily::BOLD);
  const int barW = std::min(screenWidth - 2 * metrics.contentSidePadding, 320);
  const int barX = (screenWidth - barW) / 2;
  renderer.drawRect(barX, barY, barW, 10);
  const int filled = (barW - 4) * reps / std::max<int>(1, dhikr.repeat);
  if (filled > 0) renderer.fillRect(barX + 2, barY + 2, filled, 6);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), "+1", "<", ">");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void AdhkarActivity::renderComplete() {
  renderer.clearScreen();
  CompactHeader::drawTitleWithoutStatus(renderer, sessionTitle(session));

  // Stack the three lines by their real heights (Arabic marks need extra room).
  const int titleH = renderer.getLineHeightForText(TASBEEH_ARABIC_FONT_ID, sessionTitle(session)) + 20;
  const int doneH = renderer.getLineHeight(UI_12_FONT_ID) + 24;
  const int duaH = renderer.getLineHeightForText(TEXT_FONT, "تقبل الله منا ومنكم");
  int y = (renderer.getScreenHeight() - titleH - doneH - duaH) / 2;
  drawCentered(renderer, TASBEEH_ARABIC_FONT_ID, y, sessionTitle(session));
  y += titleH;
  drawCentered(renderer, UI_12_FONT_ID, y, tr(STR_ADHKAR_COMPLETED), EpdFontFamily::BOLD);
  y += doneH;
  drawCentered(renderer, TEXT_FONT, y, "تقبل الله منا ومنكم");

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_ADHKAR_READ_AGAIN), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  present();
}

void AdhkarActivity::present() {
  // Fast refresh for counting and page turns; a cleaner refresh on screen changes and
  // every dozen updates to clear ghosting.
  if (forceCleanRefresh || fastRefreshesSinceClean >= FAST_REFRESHES_PER_CLEAN) {
    renderer.displayBuffer(HalDisplay::HALF_REFRESH);
    fastRefreshesSinceClean = 0;
    forceCleanRefresh = false;
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    fastRefreshesSinceClean++;
  }
}
