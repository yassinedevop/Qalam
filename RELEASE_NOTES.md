# Qalam 1.0.0

First release of Qalam, an Arabic-focused firmware for the Xteink X3 and X4 based on YACP.

## Install

1. Download `Qalam-1.0.0-qalam-large16.bin` below.
2. Copy it to the root of your SD card.
3. Hold the **upper side button** and press **Power**, then choose the file on the firmware update screen.

**Keep a working firmware file on the SD card.** If an update ever goes wrong, the same side button + Power
screen lets you flash it again.

## What's new

- **New home screen:** tiles for your last three books (cover and % read), the morning or evening adhkar for
  the time of day with today's progress and after-prayer count, a clock with the weekday and Hijri date,
  today's tasbeeh, today's reading time and streak, and shortcuts to Books & Stats, Browse Files, File
  Transfer and Settings. Left and Right move tile by tile, the side buttons move between rows, OK opens
  the tile (the adhkar tile opens the session directly) and Back opens the full menu.
- **Adhkar (أذكار الصباح والمساء):** the morning and evening adhkar from Hisn al-Muslim, with full tashkeel.
  Each dhikr has its own screen and a repetition counter (for example ×3 or ×100), and long ones such as
  Ayat al-Kursi span several pages. Progress is kept for the day, so you can stop and continue later. The
  session is pre-selected from the time of day.
- **Adhkar after the prayer (أذكار بعد الصلاة):** the adhkar after the salam, plus a second session with the
  extra adhkar said after Fajr and Maghrib. They start from the top each time, and every completion counts
  toward today's prayers (for example 3/5).
- **Tasbeeh:** count with any page button. The after-prayer set (سبحان الله 33, الحمد لله 33, الله أكبر 34)
  moves on by itself, plus free counting for أستغفر الله, لا إله إلا الله and الصلاة على النبي ﷺ. Hold Back to
  reset.
- **Today dashboard:** today's tasbeeh, morning and evening adhkar, after-prayer adhkar and reading time,
  plus the last 7 days.
- **Hifz (Warsh 'an Nafi'):** memorize a daily portion (10 ayahs by default, never past the end of a surah)
  in mushaf order: each ayah, then all of the portion's ayahs so far joined together. Finished portions come
  back for review on a spaced schedule: the first words as a cue, recite from memory, show the text, then
  mark it good (longer until next time) or weak (again tomorrow). A home tile shows today's portion and the
  review waiting. The Quran text is read from `/.crosspoint/quran/quran.bin` on the SD card (KFGQPC Warsh
  data, not included in the release: see the README to build it).
- **Grid menus:** the menu (Back on the home screen) is a grid of icon tiles, and Settings opens on a grid of
  its four categories (Display, Reader, Controls, System); OK opens a category and Back returns to the grid.
- **18 pt reading size:** Settings → Reader → Font Size now offers 18 pt as well as 16 pt for English and
  other Latin text. Arabic keeps its size.
- **No flash on new chapters:** with Screen Cleanup set to "No Flash (X3)", opening a chapter or turning past
  a picture no longer flashes the screen.
- **Arabic reading:** shaping and right-to-left layout in books and menus, including Quranic marks.
- **More reliable and lighter:** one reading font that covers Latin, Arabic and symbols, with much smaller
  memory buffers. This fixes out-of-memory errors when opening some files.
- **Faster pages by default:** text anti-aliasing is now off for new installs (one draw and one screen refresh
  per page). It can be turned back on in the reader settings.

## Known limitations

- One reading font in two sizes (16 and 18 pt for Latin text; Arabic is the same at both). Bold and italic
  text shows as regular.
- Fonts on the SD card are no longer supported, and the web portal's Fonts page was removed.
- The single Bismillah character ﷽ is not shown (normally typed Bismillah text is fine).
- Days in the Today dashboard need the clock to be set: connect to Wi-Fi once.
- The Hijri date is calculated (tabular calendar) and can differ by a day from the local moon sighting.

## Credits

Built on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) and
[YACP](https://github.com/Sichroteph/YACP). Fonts: Amiri, Noto Sans, Inter and IBM Plex Sans Hebrew (SIL OFL 1.1).
Adhkar text from [Morning and Evening Adhkar DB](https://github.com/Seen-Arabic/Morning-And-Evening-Adhkar-DB)
and [hisnmuslim_app](https://github.com/rn0x/hisnmuslim_app) (both MIT), following *Hisn al-Muslim*.
