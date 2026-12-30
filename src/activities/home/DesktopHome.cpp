#include "DesktopHome.h"

#include <BidiUtils.h>
#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/icons/afternoon.h"
#include "components/icons/folder.h"
#include "components/icons/library.h"
#include "components/icons/night.h"
#include "components/icons/settings2.h"
#include "components/icons/streak.h"
#include "components/icons/transfer.h"
#include "devotion/Quran.h"
#include "fontIds.h"

namespace DesktopHome {
namespace {
constexpr int kSideMargin = 14;
constexpr int kGap = 10;
constexpr int kStatusHeight = 26;
constexpr int kBottomMargin = 12;
constexpr int kRadius = 14;
constexpr int kBorder = 2;
constexpr int kPad = 12;
constexpr int kCoverRadius = 8;
constexpr int kCoverRing = 5;  // room around a cover for the selection ring
constexpr int kShortcutIcon = 32;
constexpr int kLabelFont = COMPACT_10_FONT_ID;  // small labels; Arabic falls back to Amiri 18

using Dir = BidiUtils::BidiBaseDir;

const char* const kHijriMonths[12] = {"محرم",  "صفر",   "ربيع الأول", "ربيع الآخر", "جمادى الأولى", "جمادى الآخرة",
                                      "رجب",   "شعبان", "رمضان",      "شوال",       "ذو القعدة",    "ذو الحجة"};
// Monday = 0, as readingStatsDayOfWeekIndex counts.
const char* const kWeekdays[7] = {"الاثنين", "الثلاثاء", "الأربعاء", "الخميس", "الجمعة", "السبت", "الأحد"};

const char* sessionTitle(const bool morning) { return morning ? "أذكار الصباح" : "أذكار المساء"; }
constexpr const char* kAfterPrayerLabel = "بعد الصلاة";

const char* shortcutLabel(const int index) {
  switch (index) {
    case 0:
      return tr(STR_MENU_LIBRARY);
    case 1:
      return tr(STR_BROWSE_FILES);
    case 2:
      return tr(STR_FILE_TRANSFER);
    default:
      return tr(STR_SETTINGS_TITLE);
  }
}

// Arabic-Indic digits (U+0660..U+0669) for the Hijri date.
void appendArabicNumber(std::string& out, int value) {
  char digits[12];
  snprintf(digits, sizeof(digits), "%d", value);
  for (const char* p = digits; *p; ++p) {
    if (*p < '0' || *p > '9') continue;
    out.push_back(static_cast<char>(0xD9));
    out.push_back(static_cast<char>(0xA0 + (*p - '0')));
  }
}

// Tiles share one outline; the selected one gets a second ring just inside it.
void frame(const GfxRenderer& renderer, const Rect& r, const bool selected, const bool outline = true) {
  if (outline || selected) renderer.drawRoundedRect(r.x, r.y, r.width, r.height, kBorder, kRadius, true);
  if (selected) {
    constexpr int inset = kBorder + 2;
    renderer.drawRoundedRect(r.x + inset, r.y + inset, r.width - 2 * inset, r.height - 2 * inset, 2,
                             kRadius - inset, true);
  }
}

void drawCenteredIn(const GfxRenderer& renderer, const int fontId, const Rect& r, const int y, const char* text,
                    const EpdFontFamily::Style style = EpdFontFamily::REGULAR, const Dir dir = Dir::AUTO) {
  const int w = renderer.getTextWidth(fontId, text, style, dir);
  renderer.drawText(fontId, r.x + (r.width - w) / 2, y, text, true, style, dir);
}

void drawRightIn(const GfxRenderer& renderer, const int fontId, const int rightX, const int y, const char* text,
                 const EpdFontFamily::Style style = EpdFontFamily::REGULAR, const Dir dir = Dir::AUTO) {
  const int w = renderer.getTextWidth(fontId, text, style, dir);
  renderer.drawText(fontId, rightX - w, y, text, true, style, dir);
}

void drawProgressBar(const GfxRenderer& renderer, const int x, const int y, const int w, const int h,
                     const int percent) {
  renderer.drawRoundedRect(x, y, w, h, 1, h / 2, true);
  const int innerW = (w - 4) * std::clamp(percent, 0, 100) / 100;
  if (innerW > 0) {
    renderer.fillRoundedRect(x + 2, y + 2, innerW, h - 4, std::min((h - 4) / 2, innerW / 2), Color::Black);
  }
}

// Tile caption: small bold label on the left, optional quiet note on the right. Returns its bottom.
int drawCaption(const GfxRenderer& renderer, const Rect& r, const char* label, const char* note) {
  const int y = r.y + kPad;
  renderer.drawText(kLabelFont, r.x + kPad + 2, y, label, true, EpdFontFamily::BOLD);
  const int room = r.width - 2 * (kPad + 2) - renderer.getTextWidth(kLabelFont, label, EpdFontFamily::BOLD) - 8;
  if (note && renderer.getTextWidth(kLabelFont, note) <= room) {
    drawRightIn(renderer, kLabelFont, r.x + r.width - kPad - 2, y, note);
  }
  return y + renderer.getLineHeight(kLabelFont);
}

Rect fittedRect(const Bitmap& bitmap, const Rect& target) {
  if (bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0) return target;
  const float scale = std::min(1.0f, std::min(static_cast<float>(target.width) / bitmap.getWidth(),
                                              static_cast<float>(target.height) / bitmap.getHeight()));
  const int w = std::min(target.width, std::max(1, static_cast<int>(std::ceil(bitmap.getWidth() * scale))));
  const int h = std::min(target.height, std::max(1, static_cast<int>(std::ceil(bitmap.getHeight() * scale))));
  return Rect{target.x + (target.width - w) / 2, target.y + (target.height - h) / 2, w, h};
}

std::string coverPath(const RecentBook& book, const int w, const int h) {
  if (book.coverBmpPath.empty()) return {};
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub(book.path, "/.crosspoint").getAdaptiveThumbBmpPath(w, h);
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, w, h);
}

// Draws the cover thumbnail fitted into `inner` with rounded corners; returns the
// area it covers, or an empty rect when there is no thumbnail.
Rect drawCoverImage(const GfxRenderer& renderer, const RecentBook& book, const Rect& inner) {
  const std::string path = coverPath(book, inner.width, inner.height);
  if (path.empty() || !Storage.exists(path.c_str())) return Rect{};
  FsFile file;
  if (!Storage.openFileForRead("HOME", path, file)) return Rect{};
  Rect drawn{};
  Bitmap bitmap(file);
  if (bitmap.parseHeaders() == BmpReaderError::Ok) {
    drawn = fittedRect(bitmap, inner);
    renderer.drawBitmap(bitmap, drawn.x, drawn.y, drawn.width, drawn.height);
    renderer.maskRoundedRectOutsideCorners(drawn.x, drawn.y, drawn.width, drawn.height, kCoverRadius, Color::White);
    renderer.drawRoundedRect(drawn.x, drawn.y, drawn.width, drawn.height, 1, kCoverRadius, true);
  }
  file.close();
  return drawn;
}

// No cover art: a grey "book" with a spine and a white label carrying title and author.
void drawTitleCover(const GfxRenderer& renderer, const RecentBook& book, const Rect& r) {
  renderer.fillRoundedRect(r.x, r.y, r.width, r.height, kCoverRadius, Color::LightGray);
  renderer.drawRoundedRect(r.x, r.y, r.width, r.height, 1, kCoverRadius, true);
  renderer.fillRect(r.x + 8, r.y + 1, 2, r.height - 2, true);

  const Rect label{r.x + 16, r.y + r.height / 5, r.width - 24, r.height * 3 / 5};
  renderer.fillRoundedRect(label.x, label.y, label.width, label.height, 6, Color::White);
  renderer.drawRoundedRect(label.x, label.y, label.width, label.height, 1, 6, true);

  const char* title = book.title.empty() ? book.path.c_str() : book.title.c_str();
  const int titleFont = renderer.uiMetadataFontForText(kLabelFont, title);
  const int titleH = renderer.getLineHeightForText(titleFont, title);
  const bool hasAuthor = !book.author.empty();
  const int authorFont = hasAuthor ? renderer.uiMetadataFontForText(COMPACT_SMALL_FONT_ID, book.author.c_str()) : 0;
  const int authorH = hasAuthor ? renderer.getLineHeightForText(authorFont, book.author.c_str()) + 4 : 0;
  const int maxLines = std::clamp((label.height - 12 - authorH) / std::max(1, titleH), 1, 4);
  const auto lines = renderer.wrappedText(titleFont, title, label.width - 10, maxLines, EpdFontFamily::BOLD);

  int y = label.y + (label.height - static_cast<int>(lines.size()) * titleH - authorH) / 2;
  for (const auto& line : lines) {
    drawCenteredIn(renderer, titleFont, label, y, line.c_str(), EpdFontFamily::BOLD);
    y += titleH;
  }
  if (hasAuthor) {
    const std::string author = renderer.truncatedText(authorFont, book.author.c_str(), label.width - 10);
    drawCenteredIn(renderer, authorFont, label, y + 4, author.c_str());
  }
}

void drawBook(const GfxRenderer& renderer, const Rect& slot, const RecentBook& book, const float progress,
              const bool selected) {
  const Rect inner{slot.x + kCoverRing, slot.y + kCoverRing, slot.width - 2 * kCoverRing,
                   slot.height - 2 * kCoverRing};
  Rect drawn = drawCoverImage(renderer, book, inner);
  if (drawn.width <= 0) {
    drawn = inner;
    drawTitleCover(renderer, book, drawn);
  }
  if (selected) {
    renderer.drawRoundedRect(drawn.x - kCoverRing, drawn.y - kCoverRing, drawn.width + 2 * kCoverRing,
                             drawn.height + 2 * kCoverRing, 3, kCoverRadius + kCoverRing, true);
  }

  if (progress >= 0.0f) {
    char percent[8];
    snprintf(percent, sizeof(percent), "%d%%", static_cast<int>(std::clamp(progress, 0.0f, 100.0f) + 0.5f));
    const int textW = renderer.getTextWidth(kLabelFont, percent, EpdFontFamily::BOLD);
    const int pillH = renderer.getLineHeight(kLabelFont) + 4;
    const int pillW = textW + 14;
    const int pillX = drawn.x + drawn.width - pillW - 6;
    const int pillY = drawn.y + drawn.height - pillH - 6;
    renderer.fillRoundedRect(pillX - 2, pillY - 2, pillW + 4, pillH + 4, (pillH + 4) / 2, Color::White);
    renderer.fillRoundedRect(pillX, pillY, pillW, pillH, pillH / 2, Color::Black);
    renderer.drawText(kLabelFont, pillX + 7, pillY + 2, percent, false, EpdFontFamily::BOLD);
  }
}

void drawNoBooks(const GfxRenderer& renderer, const Rect& r, const bool selected) {
  frame(renderer, r, selected);
  const int titleH = renderer.getLineHeight(UI_12_FONT_ID);
  const int textH = titleH + 6 + renderer.getLineHeight(kLabelFont);
  const int y = r.y + (r.height - textH) / 2;
  drawCenteredIn(renderer, UI_12_FONT_ID, r, y, tr(STR_NO_OPEN_BOOK), EpdFontFamily::BOLD);
  drawCenteredIn(renderer, kLabelFont, r, y + titleH + 6, tr(STR_BROWSE_FILES));
}

void drawAdhkar(const GfxRenderer& renderer, const Rect& r, const Data& d, const bool selected) {
  frame(renderer, r, selected);
  const int left = r.x + kPad + 2;
  const int right = r.x + r.width - kPad - 2;
  const int innerW = right - left;

  // Top line: sun or moon, and how far the session got.
  const int topY = r.y + kPad - 2;
  renderer.drawIcon(d.morning ? AfternoonReaderIcon : NightReaderIcon, left, topY, 24);
  char status[16];
  int statusFont = kLabelFont;
  if (d.adhkarDone) {
    snprintf(status, sizeof(status), "%s", "✓");
    statusFont = QALAM_FONT_ID;  // only the reading font has the check mark
  } else {
    snprintf(status, sizeof(status), "%u / %u", static_cast<unsigned>(d.adhkarPos),
             static_cast<unsigned>(d.adhkarTotal));
  }
  drawRightIn(renderer, statusFont, right, topY + (24 - renderer.getLineHeight(statusFont)) / 2, status,
              d.adhkarDone ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD);

  // Bottom line: five pips for the after-prayer adhkar done today, and their name.
  constexpr int pip = 8;
  constexpr int pipGap = 4;
  const int lineH = renderer.getLineHeight(kLabelFont);
  const int bottomY = r.y + r.height - kPad - lineH;
  const int pipY = bottomY + (lineH - pip) / 2;
  for (int i = 0; i < 5; ++i) {
    const int x = left + i * (pip + pipGap);
    if (i < d.afterPrayer) {
      renderer.fillRoundedRect(x, pipY, pip, pip, pip / 2, Color::Black);
    } else {
      renderer.drawRoundedRect(x, pipY, pip, pip, 1, pip / 2, true);
    }
  }
  const int pipsRight = left + 5 * pip + 4 * pipGap;
  const int labelW = renderer.getTextWidth(kLabelFont, kAfterPrayerLabel, EpdFontFamily::REGULAR, Dir::RTL);
  if (right - labelW >= pipsRight + 8) {
    drawRightIn(renderer, kLabelFont, right, bottomY - 8, kAfterPrayerLabel, EpdFontFamily::REGULAR, Dir::RTL);
  }

  // Progress bar above the bottom line.
  constexpr int barH = 8;
  const int barY = bottomY - 12 - barH;
  const int percent = d.adhkarDone ? 100 : (d.adhkarTotal ? d.adhkarPos * 100 / d.adhkarTotal : 0);
  drawProgressBar(renderer, left, barY, innerW, barH, percent);

  // Title, large when it fits, centred between the top line and the bar.
  const char* title = sessionTitle(d.morning);
  int titleFont = TASBEEH_ARABIC_FONT_ID;
  if (renderer.getTextWidth(titleFont, title, EpdFontFamily::REGULAR, Dir::RTL) > innerW) titleFont = UI_12_FONT_ID;
  const int titleH = renderer.getLineHeightForText(titleFont, title);
  const int areaTop = topY + 24;
  const int titleY = areaTop + std::max(0, (barY - areaTop - titleH) / 2);
  drawCenteredIn(renderer, titleFont, r, titleY, title, EpdFontFamily::REGULAR, Dir::RTL);
}

void drawClock(const GfxRenderer& renderer, const Rect& r, const Data& d, const bool selected) {
  frame(renderer, r, selected);
  const int left = r.x + kPad + 2;
  const int right = r.x + r.width - kPad - 2;

  char hh[4] = "";
  char mm[4] = "";
  if (d.hasTime) {
    int hour = d.now.hour;
    if (d.use12Hour) {
      hour %= 12;
      if (hour == 0) hour = 12;
    }
    snprintf(hh, sizeof(hh), "%02d", hour);
    snprintf(mm, sizeof(mm), "%02d", static_cast<int>(d.now.minute));
  }

  // Two flip-clock cards, each split across the middle.
  const int digitsW = renderer.getTextWidth(DESKTOP_DIGITS_FONT_ID, "00");
  const int cardW = digitsW + 18;
  const int cardH = renderer.getLineHeight(DESKTOP_DIGITS_FONT_ID) + 4;
  constexpr int cardGap = 8;
  const int cardsX = r.x + (r.width - (2 * cardW + cardGap)) / 2;
  const int cardsY = r.y + kPad - 2;
  for (int i = 0; i < 2; ++i) {
    const int x = cardsX + i * (cardW + cardGap);
    renderer.drawRoundedRect(x, cardsY, cardW, cardH, kBorder, 8, true);
    if (d.hasTime) {
      const char* text = i == 0 ? hh : mm;
      const int w = renderer.getTextWidth(DESKTOP_DIGITS_FONT_ID, text);
      renderer.drawText(DESKTOP_DIGITS_FONT_ID, x + (cardW - w) / 2, cardsY + 2, text);
    }
    const int midY = cardsY + cardH / 2;
    renderer.fillRect(x + kBorder, midY - 1, cardW - 2 * kBorder, 2, false);
    renderer.fillRect(x - 2, midY - 1, 4, 2, true);
    renderer.fillRect(x + cardW - 2, midY - 1, 4, 2, true);
  }

  const int infoTop = cardsY + cardH + 8;
  if (!d.hasTime || !d.now.date.isValid()) {
    const auto lines = renderer.wrappedText(kLabelFont, tr(STR_DEVOTION_NO_CLOCK), right - left, 3);
    int y = infoTop;
    for (const auto& line : lines) {
      if (y + renderer.getLineHeight(kLabelFont) > r.y + r.height - 4) break;
      drawCenteredIn(renderer, kLabelFont, r, y, line.c_str());
      y += renderer.getLineHeight(kLabelFont);
    }
    return;
  }

  // Date, weekday and Hijri date, all in the small label size.
  renderer.drawLine(left, infoTop - 3, right, infoTop - 3);
  char dateText[24];
  formatReadingStatsShortDate(d.now.date, dateText, sizeof(dateText));
  const char* weekday = kWeekdays[readingStatsDayOfWeekIndex(d.now.date) % 7];
  // Two Arabic rows, pitched on Amiri's height and centred in the space under the rule.
  const int pitch = renderer.getLineHeightForText(kLabelFont, weekday) - 4;
  const int space = r.y + r.height - 6 - infoTop;
  const int row1Y = infoTop + std::max(0, (space - 2 * pitch) / 2);
  drawRightIn(renderer, kLabelFont, right, row1Y, weekday, EpdFontFamily::REGULAR, Dir::RTL);
  renderer.drawText(kLabelFont, left, row1Y + (pitch - renderer.getLineHeight(kLabelFont)) / 2, dateText, true,
                    EpdFontFamily::BOLD);

  int hy = 0, hm = 0, hd = 0;
  gregorianToHijri(d.now.date, hy, hm, hd);
  if (hm < 1 || hm > 12) return;
  std::string hijri;
  appendArabicNumber(hijri, hd);
  hijri += ' ';
  hijri += kHijriMonths[hm - 1];
  hijri += ' ';
  appendArabicNumber(hijri, hy);
  const int row2Y = row1Y + pitch;
  if (row2Y + pitch <= r.y + r.height - 2) {
    drawRightIn(renderer, kLabelFont, right, row2Y, hijri.c_str(), EpdFontFamily::REGULAR, Dir::RTL);
  }
}

// Hifz: today's portion (surah and ayahs), its progress, and the review waiting.
void drawHifz(const GfxRenderer& renderer, const Rect& r, const Data& d, const bool selected) {
  frame(renderer, r, selected);
  const int left = r.x + kPad + 2;
  const int right = r.x + r.width - kPad - 2;

  char note[16] = "";
  int noteFont = kLabelFont;
  if (d.hifzDoneToday || d.hifzFinished) {
    snprintf(note, sizeof(note), "%s", "✓");
    noteFont = QALAM_FONT_ID;  // only the reading font has the check mark
  } else if (d.hifzStarted && d.hifzSteps) {
    snprintf(note, sizeof(note), "%u/%u", static_cast<unsigned>(d.hifzStep + 1), static_cast<unsigned>(d.hifzSteps));
  }
  const int captionY = r.y + kPad;
  renderer.drawText(kLabelFont, left, captionY, tr(STR_HIFZ), true, EpdFontFamily::BOLD);
  if (note[0]) {
    drawRightIn(renderer, noteFont, right, captionY + (renderer.getLineHeight(kLabelFont) - renderer.getLineHeight(noteFont)) / 2,
                note, noteFont == kLabelFont ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  }
  const int captionBottom = captionY + renderer.getLineHeight(kLabelFont);

  // Footer: review waiting, else how much is memorized.
  char footer[48] = "";
  if (!d.hifzAvailable) {
  } else if (d.hifzDue) {
    snprintf(footer, sizeof(footer), tr(STR_HIFZ_DUE_FORMAT), static_cast<unsigned>(d.hifzDue));
  } else {
    snprintf(footer, sizeof(footer), "%lu / %u", static_cast<unsigned long>(d.hifzMemorized),
             static_cast<unsigned>(quran::ayahCount()));
  }
  const int footerH = renderer.getLineHeight(kLabelFont);
  const int footerY = r.y + r.height - kPad - footerH;
  const std::string footerText = renderer.truncatedText(kLabelFont, footer, right - left);
  renderer.drawText(kLabelFont, left, footerY, footerText.c_str());

  // Middle: surah name, and the ayah numbers under it.
  if (!d.hifzAvailable) {
    const auto lines = renderer.wrappedText(kLabelFont, tr(STR_HIFZ_NO_TEXT_SHORT), right - left, 2);
    int y = captionBottom + 6;
    for (const auto& l : lines) {
      drawCenteredIn(renderer, kLabelFont, r, y, l.c_str());
      y += footerH;
    }
    return;
  }
  if (d.hifzFinished || d.hifzCount == 0) {
    drawCenteredIn(renderer, kLabelFont, r, captionBottom + (footerY - captionBottom - footerH) / 2,
                   tr(STR_HIFZ_COMPLETE));
    return;
  }
  uint8_t surah = 0;
  uint16_t ayah = 0;
  quran::locate(d.hifzStart, surah, ayah);
  const char* name = quran::surahName(surah);
  std::string ayahs;
  quran::appendArabicNumber(ayahs, ayah);
  if (d.hifzCount > 1) {
    ayahs += "\xE2\x80\x93";
    quran::appendArabicNumber(ayahs, ayah + d.hifzCount - 1);
  }
  const int nameFont = UI_12_FONT_ID;
  const int nameH = renderer.getLineHeightForText(nameFont, name) - 6;
  const int ayahsH = renderer.getLineHeightForText(kLabelFont, ayahs.c_str()) - 6;
  const int blockY = captionBottom + std::max(0, (footerY - captionBottom - nameH - ayahsH) / 2) - 4;
  const std::string nameText = renderer.truncatedText(nameFont, name, right - left);
  drawCenteredIn(renderer, nameFont, r, blockY, nameText.c_str(), EpdFontFamily::BOLD, Dir::RTL);
  drawCenteredIn(renderer, kLabelFont, r, blockY + nameH, ayahs.c_str(), EpdFontFamily::REGULAR, Dir::RTL);
}

// A counter tile: caption, a large number centred below it, and an optional footer.
void drawCounter(const GfxRenderer& renderer, const Rect& r, const bool selected, const char* label,
                 const char* note, const char* number, const char* unit, const uint8_t* footerIcon,
                 const char* footer) {
  frame(renderer, r, selected);
  const int left = r.x + kPad + 2;
  const int right = r.x + r.width - kPad - 2;
  const int captionBottom = drawCaption(renderer, r, label, note);

  // Both counter tiles keep their number on the same line, footer or not.
  constexpr int footerH = 24;
  const int footerY = r.y + r.height - kPad - footerH + 2;
  if (footer) {
    int textX = left;
    if (footerIcon) {
      renderer.drawIcon(footerIcon, left, footerY, 24);
      textX += 24 + 6;
    }
    const std::string text = renderer.truncatedText(kLabelFont, footer, right - textX);
    renderer.drawText(kLabelFont, textX, footerY + (footerH - renderer.getLineHeight(kLabelFont)) / 2,
                      text.c_str());
  }

  const int numberH = renderer.getLineHeight(DESKTOP_DIGITS_FONT_ID);
  const int numberW = renderer.getTextWidth(DESKTOP_DIGITS_FONT_ID, number);
  const int unitW = unit ? renderer.getTextWidth(kLabelFont, unit) + 6 : 0;
  const int numberY = captionBottom + std::max(0, (footerY - captionBottom - numberH) / 2);
  const int numberX = r.x + (r.width - numberW - unitW) / 2;
  renderer.drawText(DESKTOP_DIGITS_FONT_ID, numberX, numberY, number);
  if (unit) {
    // Share the digits' baseline.
    const int unitY = numberY + renderer.getFontAscenderSize(DESKTOP_DIGITS_FONT_ID) -
                      renderer.getFontAscenderSize(kLabelFont);
    renderer.drawText(kLabelFont, numberX + numberW + 6, unitY, unit);
  }
}

// Shortcuts are open: no box, only a ring when selected.
void drawShortcut(const GfxRenderer& renderer, const Rect& r, const uint8_t* icon, const char* label,
                  const bool selected) {
  frame(renderer, r, selected, false);
  const auto lines = renderer.wrappedText(kLabelFont, label, r.width - 8, 2);
  const int lineH = renderer.getLineHeight(kLabelFont);
  int y = r.y + (r.height - kShortcutIcon - 4 - static_cast<int>(lines.size()) * lineH) / 2;
  renderer.drawIcon(icon, r.x + (r.width - kShortcutIcon) / 2, y, kShortcutIcon);
  y += kShortcutIcon + 4;
  for (const auto& line : lines) {
    drawCenteredIn(renderer, kLabelFont, r, y, line.c_str());
    y += lineH;
  }
}
}  // namespace

Layout computeLayout(const GfxRenderer& renderer) {
  // No button hints on the tile home: it uses the whole screen.
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  Layout l;
  l.header = Rect{safe.x + kSideMargin, safe.y + 4, safe.width - 2 * kSideMargin, kStatusHeight - 4};

  const int x = safe.x + kSideMargin;
  const int w = safe.width - 2 * kSideMargin;
  const int top = safe.y + kStatusHeight + 2;
  const int bottom = safe.y + safe.height - kBottomMargin;

  const int shortcutW = (w - 3 * kGap) / 4;
  int labelLines = 1;
  for (int i = 0; i < 4; ++i) {
    if (renderer.getTextWidth(kLabelFont, shortcutLabel(i)) > shortcutW - 8) labelLines = 2;
  }
  const int shortcutH = kShortcutIcon + 4 + labelLines * renderer.getLineHeight(kLabelFont) + 14;
  const int avail = std::max(0, bottom - top - shortcutH - 3 * kGap);
  const int booksH = avail * 40 / 100;
  const int row2H = avail * 34 / 100;
  const int row3H = avail - booksH - row2H;

  l.booksRow = Rect{x, top, w, booksH};
  const int coverW = (w - 2 * kGap) / kMaxBooks;
  for (int i = 0; i < kMaxBooks; ++i) {
    l.covers[i] = Rect{x + i * (coverW + kGap), top, coverW, booksH};
  }

  const int halfW = (w - kGap) / 2;
  int y = top + booksH + kGap;
  l.adhkar = Rect{x, y, halfW, row2H};
  l.clock = Rect{x + halfW + kGap, y, w - halfW - kGap, row2H};
  y += row2H + kGap;
  // Hifz a little wider than the two counters beside it.
  const int hifzW = (w - 2 * kGap) * 38 / 100;
  const int counterW = (w - 2 * kGap - hifzW) / 2;
  l.hifz = Rect{x, y, hifzW, row3H};
  l.tasbeeh = Rect{x + hifzW + kGap, y, counterW, row3H};
  l.reading = Rect{x + hifzW + counterW + 2 * kGap, y, w - hifzW - counterW - 2 * kGap, row3H};
  y += row3H + kGap;
  for (int i = 0; i < 4; ++i) {
    l.shortcuts[i] = Rect{x + i * (shortcutW + kGap), y, i == 3 ? w - 3 * (shortcutW + kGap) : shortcutW,
                          shortcutH};
  }
  return l;
}

void coverThumbSize(const GfxRenderer& renderer, int& width, int& height) {
  // Must match the area drawBook() fits the cover into.
  const Layout l = computeLayout(renderer);
  width = std::max(1, l.covers[0].width - 2 * kCoverRing);
  height = std::max(1, l.covers[0].height - 2 * kCoverRing);
}

int rowSize(const int row, const int bookCount) {
  switch (row) {
    case 0:
      return std::clamp(bookCount, 1, kMaxBooks);
    case 1:
      return 2;
    case 2:
      return 3;
    default:
      return 4;
  }
}

Tile tileAt(const int row, const int col) {
  switch (row) {
    case 0:
      return static_cast<Tile>(static_cast<int>(Tile::Book0) + std::clamp(col, 0, kMaxBooks - 1));
    case 1:
      return col == 0 ? Tile::Adhkar : Tile::Clock;
    case 2:
      return col == 0 ? Tile::Hifz : (col == 1 ? Tile::Tasbeeh : Tile::Reading);
    default:
      return static_cast<Tile>(static_cast<int>(Tile::Library) + std::clamp(col, 0, 3));
  }
}

void draw(const GfxRenderer& renderer, const Layout& layout, const Data& data, const int selectedRow,
          const int selectedCol) {
  auto isSelected = [&](const int row, const int col) { return row == selectedRow && col == selectedCol; };

  // Status line: battery only.
  const auto& metrics = UITheme::getInstance().getMetrics();
  const bool showPercentage =
      SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_BATTERY_PERCENTAGE::HIDE_ALWAYS;
  GUI.drawBatteryRight(renderer,
                       Rect{layout.header.x + layout.header.width - metrics.batteryWidth,
                            layout.header.y + (layout.header.height - metrics.batteryHeight) / 2,
                            metrics.batteryWidth, metrics.batteryHeight},
                       showPercentage);

  const int bookCount = data.books ? std::min(static_cast<int>(data.books->size()), kMaxBooks) : 0;
  if (bookCount == 0) {
    drawNoBooks(renderer, layout.booksRow, isSelected(0, 0));
  }
  for (int i = 0; i < bookCount; ++i) {
    drawBook(renderer, layout.covers[i], (*data.books)[i], data.progress[i], isSelected(0, i));
  }

  drawAdhkar(renderer, layout.adhkar, data, isSelected(1, 0));
  drawClock(renderer, layout.clock, data, isSelected(1, 1));

  char number[12];
  snprintf(number, sizeof(number), "%lu", static_cast<unsigned long>(data.tasbeeh));
  drawHifz(renderer, layout.hifz, data, isSelected(2, 0));
  drawCounter(renderer, layout.tasbeeh, isSelected(2, 1), tr(STR_TASBEEH), tr(STR_DEVOTION_TODAY), number, nullptr,
              nullptr, nullptr);

  char streak[48];
  if (data.streak == 0) {
    snprintf(streak, sizeof(streak), "%s", tr(STR_STATS_NO_STREAK));
  } else {
    snprintf(streak, sizeof(streak), tr(STR_STATS_DAY_STREAK_FORMAT), static_cast<unsigned>(data.streak));
  }
  snprintf(number, sizeof(number), "%u", static_cast<unsigned>(data.readingMinutes));
  drawCounter(renderer, layout.reading, isSelected(2, 2), tr(STR_DEVOTION_READING), tr(STR_DEVOTION_TODAY), number,
              "min", StreakIcon, streak);

  const uint8_t* const icons[4] = {LibraryIcon, FolderIcon, TransferIcon, Settings2Icon};
  for (int i = 0; i < 4; ++i) {
    drawShortcut(renderer, layout.shortcuts[i], icons[i], shortcutLabel(i), isSelected(3, i));
  }
}

namespace {
// Seven beads on a ring with a short tassel: the tasbeeh glyph (32 px box).
void drawBeads(const GfxRenderer& renderer, const int x, const int y) {
  constexpr int bead = 7;
  static const int8_t ring[7][2] = {{12, 0}, {21, 4}, {24, 13}, {19, 21}, {5, 21}, {0, 13}, {3, 4}};
  for (const auto& p : ring) {
    renderer.fillRoundedRect(x + p[0] + 1, y + p[1] + 1, bead, bead, bead / 2, Color::Black);
  }
  renderer.fillRect(x + 15, y + 25, 2, 5, true);
  renderer.fillRoundedRect(x + 13, y + 29, 6, 3, 1, Color::Black);
}
}  // namespace

void drawGridScreen(const GfxRenderer& renderer, const char* title, const GridItem* items, const int count,
                    const int columns, const int selected) {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  const int x = safe.x + kSideMargin;
  const int w = safe.width - 2 * kSideMargin;

  // Title on the left, battery on the right.
  const int titleY = safe.y + 8;
  renderer.drawText(UI_12_FONT_ID, x + 2, titleY, title, true, EpdFontFamily::BOLD);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const bool showPercentage =
      SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_BATTERY_PERCENTAGE::HIDE_ALWAYS;
  GUI.drawBatteryRight(renderer,
                       Rect{x + w - metrics.batteryWidth,
                            titleY + (renderer.getLineHeight(UI_12_FONT_ID) - metrics.batteryHeight) / 2,
                            metrics.batteryWidth, metrics.batteryHeight},
                       showPercentage);
  if (count <= 0 || columns <= 0) return;

  const int top = titleY + renderer.getLineHeight(UI_12_FONT_ID) + 12;
  const int bottom = safe.y + safe.height - kBottomMargin;
  const int rows = (count + columns - 1) / columns;
  const int tileW = (w - (columns - 1) * kGap) / columns;
  // Tiles fill the height, but never grow taller than they are wide.
  const int tileH = std::min(tileW * 4 / 3, std::max(1, (bottom - top - (rows - 1) * kGap) / rows));
  constexpr int labelFont = COMPACT_12_FONT_ID;
  const int labelH = renderer.getLineHeight(labelFont);
  const int detailH = renderer.getLineHeight(kLabelFont);

  for (int i = 0; i < count; ++i) {
    const GridItem& item = items[i];
    const Rect r{x + (i % columns) * (tileW + kGap), top + (i / columns) * (tileH + kGap), tileW, tileH};
    frame(renderer, r, i == selected);

    const auto labelLines = renderer.wrappedText(labelFont, item.label, r.width - 2 * 8, 2,
                                                 EpdFontFamily::BOLD);
    std::vector<std::string> detailLines;
    if (item.detail) {
      const int room = r.height - 2 * kPad - item.iconSize - 10 - static_cast<int>(labelLines.size()) * labelH - 6;
      const int maxDetail = std::clamp(room / std::max(1, detailH), 0, 3);
      if (maxDetail > 0) detailLines = renderer.wrappedText(kLabelFont, item.detail, r.width - 2 * kPad, maxDetail);
    }
    const int blockH = item.iconSize + 10 + static_cast<int>(labelLines.size()) * labelH +
                       (detailLines.empty() ? 0 : 6 + static_cast<int>(detailLines.size()) * detailH);
    int y = r.y + std::max(kPad, (r.height - blockH) / 2);

    const int iconX = r.x + (r.width - item.iconSize) / 2;
    if (item.beads) {
      drawBeads(renderer, iconX, y);
    } else if (item.icon) {
      renderer.drawIcon(item.icon, iconX, y, item.iconSize);
    }
    y += item.iconSize + 10;
    for (const auto& line : labelLines) {
      drawCenteredIn(renderer, labelFont, r, y, line.c_str(), EpdFontFamily::BOLD);
      y += labelH;
    }
    if (!detailLines.empty()) {
      y += 6;
      for (const auto& line : detailLines) {
        drawCenteredIn(renderer, kLabelFont, r, y, line.c_str());
        y += detailH;
      }
    }
  }
}

int gridMove(const int index, const int count, const int columns, const int dx, const int dy) {
  if (count <= 0) return 0;
  if (dx != 0) return ((index + dx) % count + count) % count;
  if (dy == 0 || columns <= 0) return index;
  const int rows = (count + columns - 1) / columns;
  const int col = index % columns;
  int row = ((index / columns + dy) % rows + rows) % rows;
  // The last row may be short: stay in it, on its last tile.
  return std::min(row * columns + col, count - 1);
}

void gregorianToHijri(const ReadingStatsDate& date, int& year, int& month, int& day) {
  // Julian day number of the Gregorian date.
  const int a = (14 - date.month) / 12;
  const long y = static_cast<long>(date.year) + 4800 - a;
  const long m = date.month + 12 * a - 3;
  const long jd = date.day + (153 * m + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400 - 32045;

  // Kuwaiti algorithm (tabular calendar).
  long l = jd - 1948440 + 10632;
  const long n = (l - 1) / 10631;
  l = l - 10631 * n + 354;
  const long j = ((10985 - l) / 5316) * ((50 * l) / 17719) + (l / 5670) * ((43 * l) / 15238);
  l = l - ((30 - j) / 15) * ((17719 * j) / 50) - (j / 16) * ((15238 * j) / 43) + 29;
  month = static_cast<int>((24 * l) / 709);
  day = static_cast<int>(l - (709 * month) / 24);
  year = static_cast<int>(30 * n + j - 30);
}

}  // namespace DesktopHome
