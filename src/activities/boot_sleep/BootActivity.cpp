#include "BootActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "AppVersion.h"
#include "fontIds.h"
#include "images/Logo120.h"

void BootActivity::onEnter() {
  Activity::onEnter();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();
  renderer.drawImage(Logo120, (pageWidth - 120) / 2, (pageHeight - 120) / 2, 120, 120);
  // Stack the labels by real line height: fixed offsets overlapped once UI fonts grew.
  const int titleY = pageHeight / 2 + 60 + 12;
  renderer.drawCenteredText(UI_10_FONT_ID, titleY, tr(STR_CROSSINK), true, EpdFontFamily::BOLD);
  renderer.drawCenteredText(SMALL_FONT_ID, titleY + renderer.getLineHeight(UI_10_FONT_ID) + 4, tr(STR_BOOTING));
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight - renderer.getLineHeight(SMALL_FONT_ID) - 12, CROSSINK_VERSION);
  renderer.displayBuffer();
}
