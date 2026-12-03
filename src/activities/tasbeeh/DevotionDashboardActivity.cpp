#include "DevotionDashboardActivity.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "activities/reader/DailyReadingHistory.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/CompactHeader.h"
#include "components/UITheme.h"
#include "devotion/AdhkarData.h"
#include "fontIds.h"

namespace {
uint8_t sessionSize(const uint8_t sessionBit) {
  uint8_t n = 0;
  for (const auto& d : adhkar::ALL) n += (d.sessions & sessionBit) ? 1 : 0;
  return n;
}

// After-prayer adhkar: completions today out of the five daily prayers.
void formatAfterPrayer(char* buf, const size_t len, const DevotionLog::Day& day) {
  if (day.afterPrayer == 0) {
    snprintf(buf, len, "-");
  } else {
    snprintf(buf, len, "%u/5", static_cast<unsigned>(day.afterPrayer));
  }
}

void drawCenteredIn(const GfxRenderer& renderer, const int fontId, const int x, const int w, const int y,
                    const char* text, const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const int textWidth = renderer.getTextWidth(fontId, text, style);
  renderer.drawText(fontId, x + (w - textWidth) / 2, y, text, true, style);
}

void formatAdhkar(char* buf, const size_t len, const DevotionLog::Day& day, const int session, const uint8_t total) {
  if (day.adhkarDone[session]) {
    snprintf(buf, len, "%s", "✓");
  } else if (day.adhkarPos[session] > 0) {
    snprintf(buf, len, "%u/%u", static_cast<unsigned>(day.adhkarPos[session]), static_cast<unsigned>(total));
  } else {
    snprintf(buf, len, "-");
  }
}

void formatMinutes(char* buf, const size_t len, const uint16_t minutes) {
  if (minutes >= 60) {
    snprintf(buf, len, "%uh%02u", static_cast<unsigned>(minutes / 60), static_cast<unsigned>(minutes % 60));
  } else {
    snprintf(buf, len, "%um", static_cast<unsigned>(minutes));
  }
}

// One summary card: big value on top, label underneath.
void drawCard(const GfxRenderer& renderer, const int x, const int y, const int w, const int h, const char* value,
              const char* label, const int valueFont) {
  renderer.drawRoundedRect(x, y, w, h, 1, 10, true);
  drawCenteredIn(renderer, valueFont, x, w, y + 12, value, EpdFontFamily::BOLD);
  drawCenteredIn(renderer, COMPACT_10_FONT_ID, x, w, y + h - renderer.getLineHeight(COMPACT_10_FONT_ID) - 10, label);
}
}  // namespace

void DevotionDashboardActivity::onEnter() {
  Activity::onEnter();
  hasDate = DevotionLog::hasDate();
  days = devotionLog.days();
  morningTotal = sessionSize(adhkar::SESSION_MORNING);
  eveningTotal = sessionSize(adhkar::SESSION_EVENING);

  // Reading minutes come from the reader's own daily history.
  if (hasDate) {
    const GlobalReadingStats stats = GlobalReadingStats::load();
    DailyReadingHistory history;
    history.load(stats);
    for (size_t i = 0; i < DevotionLog::DAYS; i++) {
      readingMinutes[i] = days[i].dayIndex != 0 ? history.minutesOnDay(days[i].dayIndex) : 0;
    }
  }
  requestUpdate();
}

void DevotionDashboardActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    onGoHome();
  }
}

void DevotionDashboardActivity::render(RenderLock&&) {
  renderer.clearScreen();
  CompactHeader::drawTitleWithoutStatus(renderer, tr(STR_DEVOTION_TODAY));

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int screenWidth = renderer.getScreenWidth();
  const int x = metrics.contentSidePadding;
  const int w = screenWidth - 2 * x;
  int y = CompactHeader::contentTop(metrics);

  // Date line.
  if (hasDate && days[0].dayIndex != 0) {
    ReadingStatsDate date;
    if (readingStatsDateFromDayIndex(days[0].dayIndex, date)) {
      char dateText[32];
      formatReadingStatsShortDate(date, dateText, sizeof(dateText));
      renderer.drawText(SMALL_FONT_ID, x, y, dateText);
    }
  } else {
    renderer.drawText(SMALL_FONT_ID, x, y, tr(STR_DEVOTION_NO_CLOCK));
  }
  y += renderer.getLineHeight(SMALL_FONT_ID) + 10;

  // Today: four cards in a 2x2 grid.
  const auto& today = days[0];
  const int gap = 12;
  const int cardW = (w - gap) / 2;
  const int cardH = renderer.getLineHeight(UI_12_FONT_ID) + renderer.getLineHeight(COMPACT_10_FONT_ID) + 34;

  char value[24];
  snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(today.tasbeeh));
  drawCard(renderer, x, y, cardW, cardH, value, tr(STR_TASBEEH), UI_12_FONT_ID);
  formatMinutes(value, sizeof(value), readingMinutes[0]);
  drawCard(renderer, x + cardW + gap, y, cardW, cardH, value, tr(STR_DEVOTION_READING), UI_12_FONT_ID);
  y += cardH + gap;
  const int smallCardW = (w - 2 * gap) / 3;
  formatAdhkar(value, sizeof(value), today, DevotionLog::MORNING, morningTotal);
  drawCard(renderer, x, y, smallCardW, cardH, value, tr(STR_DEVOTION_AM), QALAM_FONT_ID);
  formatAdhkar(value, sizeof(value), today, DevotionLog::EVENING, eveningTotal);
  drawCard(renderer, x + smallCardW + gap, y, smallCardW, cardH, value, tr(STR_DEVOTION_PM), QALAM_FONT_ID);
  formatAfterPrayer(value, sizeof(value), today);
  drawCard(renderer, x + 2 * (smallCardW + gap), y, w - 2 * (smallCardW + gap), cardH, value,
           tr(STR_DEVOTION_SALAH), QALAM_FONT_ID);
  y += cardH + 22;

  // Last seven days.
  renderer.drawText(COMPACT_10_FONT_ID, x, y, tr(STR_DEVOTION_LAST_7_DAYS), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(COMPACT_10_FONT_ID) + 8;

  constexpr int COLS = 6;
  const int colW[COLS] = {w * 21 / 100, w * 17 / 100, w * 15 / 100, w * 15 / 100, w * 14 / 100, 0};
  const int lastW = w - colW[0] - colW[1] - colW[2] - colW[3] - colW[4];
  const char* headers[COLS] = {tr(STR_DEVOTION_DAY), tr(STR_TASBEEH),       tr(STR_DEVOTION_AM),
                               tr(STR_DEVOTION_PM),  tr(STR_DEVOTION_SALAH_COL), tr(STR_DEVOTION_READING)};
  const int rowH = renderer.getLineHeight(QALAM_FONT_ID) + 2;
  auto columnX = [&](const int col) {
    int cx = x;
    for (int i = 0; i < col; i++) cx += colW[i];
    return cx;
  };
  auto columnW = [&](const int col) { return col == COLS - 1 ? lastW : colW[col]; };

  for (int c = 0; c < COLS; c++) {
    drawCenteredIn(renderer, COMPACT_SMALL_FONT_ID, columnX(c), columnW(c), y, headers[c]);
  }
  y += renderer.getLineHeight(COMPACT_SMALL_FONT_ID) + 4;
  renderer.drawLine(x, y, x + w, y);
  y += 4;

  const int bottom = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing;
  for (size_t i = 0; i < DevotionLog::DAYS && y + rowH <= bottom; i++) {
    const auto& day = days[i];
    if (day.dayIndex == 0 && i > 0) break;

    char cells[COLS][24];
    ReadingStatsDate date;
    if (i == 0) {
      snprintf(cells[0], sizeof(cells[0]), "%s", tr(STR_DEVOTION_TODAY));
    } else if (readingStatsDateFromDayIndex(day.dayIndex, date)) {
      formatReadingStatsShortDate(date, cells[0], sizeof(cells[0]));
    } else {
      snprintf(cells[0], sizeof(cells[0]), "-");
    }
    snprintf(cells[1], sizeof(cells[1]), "%lu", static_cast<unsigned long>(day.tasbeeh));
    formatAdhkar(cells[2], sizeof(cells[2]), day, DevotionLog::MORNING, morningTotal);
    formatAdhkar(cells[3], sizeof(cells[3]), day, DevotionLog::EVENING, eveningTotal);
    formatAfterPrayer(cells[4], sizeof(cells[4]), day);
    formatMinutes(cells[5], sizeof(cells[5]), readingMinutes[i]);

    for (int c = 0; c < COLS; c++) {
      // ✓ only exists in the reading font; everything else uses the compact UI font.
      const bool check = cells[c][0] != '\0' && static_cast<unsigned char>(cells[c][0]) == 0xE2;
      const int font = check ? QALAM_FONT_ID : COMPACT_10_FONT_ID;
      const int textY = y + (rowH - renderer.getLineHeight(font)) / 2;
      drawCenteredIn(renderer, font, columnX(c), columnW(c), textY, cells[c]);
    }
    y += rowH;
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_HOME), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer(HalDisplay::HALF_REFRESH);
}
