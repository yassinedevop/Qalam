#include "TasbeehActivity.h"

#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "components/CompactHeader.h"
#include "components/UITheme.h"
#include "devotion/DevotionLog.h"
#include "fontIds.h"

namespace {
constexpr const char* STATE_DIR = "/.crosspoint";
constexpr const char* STATE_FILE = "/.crosspoint/tasbeeh.bin";
constexpr uint8_t STATE_VERSION = 1;

constexpr unsigned long RESET_HOLD_MS = 1000;
// Fast refreshes leave faint ghosts; clean the panel now and then.
constexpr uint16_t FAST_REFRESHES_PER_CLEAN = 66;

struct Dhikr {
  const char* text;
  uint16_t target;  // 0 = no limit
};

// The first SET_SIZE entries are the after-prayer set and run in sequence.
constexpr uint8_t SET_SIZE = 3;
constexpr Dhikr ADHKAR[TasbeehActivity::DHIKR_COUNT] = {
    {"سبحان الله", 33},
    {"الحمد لله", 33},
    {"الله أكبر", 34},
    {"أستغفر الله", 0},
    {"لا إله إلا الله", 0},
    {"اللهم صل على محمد ﷺ", 0},
};

bool inSet(const uint8_t index) { return index < SET_SIZE; }

void drawCentered(const GfxRenderer& renderer, const int fontId, const int y, const char* text,
                  const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const int width = renderer.getTextWidth(fontId, text, style);
  renderer.drawText(fontId, (renderer.getScreenWidth() - width) / 2, y, text, true, style);
}
}  // namespace

void TasbeehActivity::onEnter() {
  Activity::onEnter();
  load();
  requestUpdate();
}

void TasbeehActivity::onExit() {
  save();
  Activity::onExit();
}

void TasbeehActivity::loop() {
  // Back: hold to reset the current count, short press to leave.
  if (mappedInput.isPressed(MappedInputManager::Button::Back) && !backLongPressHandled &&
      mappedInput.getHeldTime() >= RESET_HOLD_MS) {
    backLongPressHandled = true;
    {
      RenderLock lock(*this);
      resetCurrent();
    }
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (backLongPressHandled) {
      backLongPressHandled = false;
      return;
    }
    finish();
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    {
      RenderLock lock(*this);
      nextDhikr();
    }
    requestUpdate();
    return;
  }

  // Any page or arrow button adds one. The side buttons report both as Up/Down and
  // as PageBack/PageForward, so OR them together to count a press only once.
  using B = MappedInputManager::Button;
  const bool pressed = mappedInput.wasPressed(B::Left) || mappedInput.wasPressed(B::Right) ||
                       mappedInput.wasPressed(B::Up) || mappedInput.wasPressed(B::Down) ||
                       mappedInput.wasPressed(B::PageBack) || mappedInput.wasPressed(B::PageForward);
  if (pressed) {
    {
      RenderLock lock(*this);
      count();
    }
    requestUpdate();
  }
}

void TasbeehActivity::count() {
  if (setComplete) {
    // Next round of the after-prayer set.
    setComplete = false;
    dhikrIndex = 0;
    for (uint8_t i = 0; i < SET_SIZE; i++) counts[i] = 0;
    forceCleanRefresh = true;
  }

  counts[dhikrIndex]++;
  lifetimeTotal++;
  devotionLog.addTasbeeh(1);  // in memory; written with save()
  dirty = true;

  const uint16_t target = ADHKAR[dhikrIndex].target;
  if (inSet(dhikrIndex) && target > 0 && counts[dhikrIndex] >= target) {
    if (dhikrIndex + 1 < SET_SIZE) {
      dhikrIndex++;
      counts[dhikrIndex] = 0;
    } else {
      setComplete = true;
    }
    forceCleanRefresh = true;  // new phrase: clear ghosts of the old one
    save();                    // keep progress if the battery dies mid-session
  }
}

void TasbeehActivity::nextDhikr() {
  if (setComplete) {
    setComplete = false;
    for (uint8_t i = 0; i < SET_SIZE; i++) counts[i] = 0;
  }
  dhikrIndex = static_cast<uint8_t>((dhikrIndex + 1) % DHIKR_COUNT);
  forceCleanRefresh = true;
  dirty = true;
}

void TasbeehActivity::resetCurrent() {
  if (inSet(dhikrIndex) || setComplete) {
    // Resetting restarts the whole after-prayer set.
    for (uint8_t i = 0; i < SET_SIZE; i++) counts[i] = 0;
    dhikrIndex = 0;
    setComplete = false;
  } else {
    counts[dhikrIndex] = 0;
  }
  forceCleanRefresh = true;
  dirty = true;
}

void TasbeehActivity::load() {
  HalFile file;
  if (!Storage.openFileForRead("TSB", STATE_FILE, file)) return;

  uint8_t version = 0;
  uint8_t index = 0;
  uint8_t complete = 0;
  uint32_t loaded[DHIKR_COUNT] = {};
  uint32_t total = 0;
  const bool ok = file.read(&version, 1) == 1 && version == STATE_VERSION && file.read(&index, 1) == 1 &&
                  file.read(&complete, 1) == 1 &&
                  file.read(loaded, sizeof(loaded)) == static_cast<int>(sizeof(loaded)) &&
                  file.read(&total, sizeof(total)) == static_cast<int>(sizeof(total));
  file.close();
  if (!ok) {
    LOG_ERR("TSB", "Ignoring unreadable tasbeeh state");
    return;
  }

  dhikrIndex = index < DHIKR_COUNT ? index : 0;
  setComplete = complete != 0 && inSet(dhikrIndex);
  std::copy(std::begin(loaded), std::end(loaded), std::begin(counts));
  lifetimeTotal = total;
}

void TasbeehActivity::save() {
  devotionLog.save();
  if (!dirty) return;
  Storage.mkdir(STATE_DIR);
  HalFile file;
  if (!Storage.openFileForWrite("TSB", STATE_FILE, file)) {
    LOG_ERR("TSB", "Could not save tasbeeh state");
    return;
  }
  const uint8_t header[3] = {STATE_VERSION, dhikrIndex, static_cast<uint8_t>(setComplete ? 1 : 0)};
  file.write(header, sizeof(header));
  file.write(counts, sizeof(counts));
  file.write(&lifetimeTotal, sizeof(lifetimeTotal));
  file.close();
  dirty = false;
}

void TasbeehActivity::render(RenderLock&&) {
  renderer.clearScreen();
  CompactHeader::drawTitleWithoutStatus(renderer, tr(STR_TASBEEH));

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int screenWidth = renderer.getScreenWidth();
  const int contentTop = CompactHeader::contentTop(metrics);
  const int contentBottom = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const int contentHeight = contentBottom - contentTop;

  const Dhikr& dhikr = ADHKAR[dhikrIndex];
  const uint32_t current = counts[dhikrIndex];

  // Step of the after-prayer set, e.g. "1 / 3".
  if (inSet(dhikrIndex)) {
    char step[16];
    snprintf(step, sizeof(step), "%u / %u", static_cast<unsigned>(dhikrIndex + 1), static_cast<unsigned>(SET_SIZE));
    drawCentered(renderer, SMALL_FONT_ID, contentTop + 8, step);
  }

  // The dhikr itself.
  const int phraseY = contentTop + contentHeight / 6;
  drawCentered(renderer, TASBEEH_ARABIC_FONT_ID, phraseY, dhikr.text);

  // Big counter.
  char number[12];
  snprintf(number, sizeof(number), "%lu", static_cast<unsigned long>(current));
  const int digitsHeight = renderer.getLineHeight(TASBEEH_DIGITS_FONT_ID);
  const int numberY = contentTop + (contentHeight - digitsHeight) / 2;
  drawCentered(renderer, TASBEEH_DIGITS_FONT_ID, numberY, number);

  int belowY = numberY + digitsHeight + 6;
  if (setComplete) {
    drawCentered(renderer, UI_12_FONT_ID, belowY, tr(STR_TASBEEH_DONE), EpdFontFamily::BOLD);
    belowY += renderer.getLineHeight(UI_12_FONT_ID) + 10;
  } else if (dhikr.target > 0) {
    // Target and a progress bar.
    char target[16];
    snprintf(target, sizeof(target), "/ %u", static_cast<unsigned>(dhikr.target));
    drawCentered(renderer, UI_12_FONT_ID, belowY, target);
    belowY += renderer.getLineHeight(UI_12_FONT_ID) + 10;

    const int barWidth = std::min(screenWidth - 2 * metrics.contentSidePadding, 320);
    const int barX = (screenWidth - barWidth) / 2;
    constexpr int barHeight = 12;
    renderer.drawRect(barX, belowY, barWidth, barHeight);
    const int filled =
        static_cast<int>((static_cast<uint64_t>(barWidth - 4) * std::min<uint32_t>(current, dhikr.target)) / dhikr.target);
    if (filled > 0) renderer.fillRect(barX + 2, belowY + 2, filled, barHeight - 4);
    belowY += barHeight + 10;
  }

  // Lifetime total and the reset hint.
  char total[48];
  snprintf(total, sizeof(total), "%s: %lu", tr(STR_TASBEEH_TOTAL), static_cast<unsigned long>(lifetimeTotal));
  const int footerY = contentBottom - 2 * renderer.getLineHeight(SMALL_FONT_ID) - 6;
  drawCentered(renderer, SMALL_FONT_ID, std::max(belowY, footerY), total);
  drawCentered(renderer, SMALL_FONT_ID, std::max(belowY, footerY) + renderer.getLineHeight(SMALL_FONT_ID) + 4,
               tr(STR_TASBEEH_HOLD_RESET));

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_TASBEEH_NEXT), "+1", "+1");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);

  // Counting uses the fast waveform (quick, low power); a cleaner refresh runs when
  // the phrase changes and every few dozen counts to wipe ghosting.
  if (forceCleanRefresh || fastRefreshesSinceClean >= FAST_REFRESHES_PER_CLEAN) {
    renderer.displayBuffer(HalDisplay::HALF_REFRESH);
    fastRefreshesSinceClean = 0;
    forceCleanRefresh = false;
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    fastRefreshesSinceClean++;
  }
}
