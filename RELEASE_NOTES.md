# Qalam 1.0.0

First release of Qalam, an Arabic-focused firmware for the Xteink X3 and X4 based on YACP.

## Install

1. Download `Qalam-1.0.0-qalam-large16.bin` below.
2. Copy it to the root of your SD card.
3. Hold the **upper side button** and press **Power**, then choose the file on the firmware update screen.

**Keep a working firmware file on the SD card.** If an update ever goes wrong, the same side button + Power
screen lets you flash it again.

## What's new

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
- **Arabic reading:** shaping and right-to-left layout in books and menus, including Quranic marks.
- **More reliable and lighter:** one reading font that covers Latin, Arabic and symbols, with much smaller
  memory buffers. This fixes out-of-memory errors when opening some files.
- **Faster pages by default:** text anti-aliasing is now off for new installs (one draw and one screen refresh
  per page). It can be turned back on in the reader settings.

## Known limitations

- One reading font at one size; bold and italic text shows as regular.
- Fonts on the SD card are no longer supported, and the web portal's Fonts page was removed.
- The single Bismillah character ﷽ is not shown (normally typed Bismillah text is fine).
- Days in the Today dashboard need the clock to be set: connect to Wi-Fi once.

## Credits

Built on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) and
[YACP](https://github.com/Sichroteph/YACP). Fonts: Amiri, Noto Sans, Inter and IBM Plex Sans Hebrew (SIL OFL 1.1).
Adhkar text from [Morning and Evening Adhkar DB](https://github.com/Seen-Arabic/Morning-And-Evening-Adhkar-DB)
and [hisnmuslim_app](https://github.com/rn0x/hisnmuslim_app) (both MIT), following *Hisn al-Muslim*.
