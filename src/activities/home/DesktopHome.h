#pragma once

#include <cstdint>
#include <vector>

#include "activities/reader/ReadingStatsUtils.h"
#include "components/themes/BaseTheme.h"

class GfxRenderer;
struct RecentBook;

// Qalam's tile home ("desktop"): the last three books on top, the adhkar for the
// time of day beside a clock with the Hijri date, today's tasbeeh and reading
// time, and four shortcuts. Drawing only: HomeActivity owns state and input.
namespace DesktopHome {

constexpr int kMaxBooks = 3;

enum class Tile : uint8_t {
  Book0,
  Book1,
  Book2,
  Adhkar,
  Clock,
  Hifz,
  Tasbeeh,
  Reading,
  Library,
  Files,
  Transfer,
  Settings,
};

struct Layout {
  Rect header;
  Rect booksRow;
  Rect covers[kMaxBooks];
  Rect adhkar;
  Rect clock;
  Rect hifz;
  Rect tasbeeh;
  Rect reading;
  Rect shortcuts[4];
};

Layout computeLayout(const GfxRenderer& renderer);

// Size of the cover thumbnails the tile home draws (fixed per screen size).
void coverThumbSize(const GfxRenderer& renderer, int& width, int& height);

struct Data {
  const std::vector<RecentBook>* books = nullptr;
  float progress[kMaxBooks] = {-1.0f, -1.0f, -1.0f};

  bool morning = true;          // morning adhkar (else evening) for the time of day
  uint8_t adhkarPos = 0;        // dhikr reached in that session today
  uint8_t adhkarTotal = 0;      // adhkar in that session
  bool adhkarDone = false;      // that session finished today
  uint8_t afterPrayer = 0;      // after-prayer adhkar completed today (of 5)

  // Hifz: today's portion (in progress, done or next), and the review due.
  bool hifzAvailable = false;  // the Quran text file is on the card
  bool hifzFinished = false;
  bool hifzDoneToday = false;
  uint16_t hifzStart = 0;
  uint8_t hifzCount = 0;
  uint8_t hifzStep = 0;
  uint8_t hifzSteps = 0;
  bool hifzStarted = false;  // the portion has been opened
  uint16_t hifzDue = 0;
  uint32_t hifzMemorized = 0;

  uint32_t tasbeeh = 0;         // tasbeeh counts today
  uint16_t readingMinutes = 0;  // reading time today
  uint16_t streak = 0;          // reading streak in days

  bool hasTime = false;
  ReadingStatsDateTime now;
  bool use12Hour = false;
};

// Rows: 0 = books (one slot when there are none), 1 = adhkar + clock,
// 2 = hifz + tasbeeh + reading, 3 = the four shortcuts.
constexpr int kRowCount = 4;
int rowSize(int row, int bookCount);
Tile tileAt(int row, int col);

void draw(const GfxRenderer& renderer, const Layout& layout, const Data& data, int selectedRow, int selectedCol);

// Full-screen grid of icon tiles in the same style (the home menu, the Settings
// categories): a title, the battery, and `columns` tiles per row filling the screen.
struct GridItem {
  const char* label = "";
  const char* detail = nullptr;    // optional quiet second text, wrapped under the label
  const uint8_t* icon = nullptr;   // nullptr with beads = false draws no icon
  int iconSize = 32;
  bool beads = false;              // draw a prayer-bead glyph instead of a bitmap
};

void drawGridScreen(const GfxRenderer& renderer, const char* title, const GridItem* items, int count, int columns,
                    int selected);

// Moves a grid selection: dx steps through the tiles in reading order (wrapping), dy
// moves a whole row up or down (wrapping between the first and last rows).
int gridMove(int index, int count, int columns, int dx, int dy);

// Tabular Islamic calendar (civil, epoch 16 July 622). May differ by a day from
// the local moon sighting.
void gregorianToHijri(const ReadingStatsDate& date, int& year, int& month, int& day);

}  // namespace DesktopHome
