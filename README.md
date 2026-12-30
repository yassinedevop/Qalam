# Qalam

E-reader firmware for the Xteink X3 and X4, built on [YACP](https://github.com/Sichroteph/YACP) and tuned for
reliability, speed and Arabic reading.

- **Tile home:** your last three books, the adhkar for the time of day, a clock with the Hijri date, today's
  tasbeeh and reading time, and shortcuts to the library, files, file transfer and settings.
- **Arabic reading:** shaping and right-to-left layout in books and the UI, full tashkeel and Quranic marks.
- **One light reading font:** Noto Sans + Inter for Latin, Greek, Cyrillic and symbols, Amiri for Arabic. Small
  decompression buffers keep memory use low.
- **Adhkar:** morning and evening adhkar (أذكار الصباح والمساء) and the adhkar after the prayer
  (أذكار بعد الصلاة, with the extra adhkar after Fajr and Maghrib), from Hisn al-Muslim, with a repetition
  counter for each dhikr.
- **Hifz:** memorize the Quran (Warsh 'an Nafi') a daily portion at a time, each ayah and then the portion's
  ayahs joined together, with spaced review of everything memorized. Needs the Quran text file on the SD card,
  see below.
- **Tasbeeh:** a counter for the after-prayer set (33 / 33 / 34) and free counting, using any page button.
- **Today:** a dashboard of today's tasbeeh, adhkar (including how many prayers) and reading time, plus the
  last 7 days.

## Install

1. Download `Qalam-<version>-large16.bin` from the [releases](https://github.com/yassinedevop/Qalam/releases).
2. Copy it to the root of the SD card.
3. Hold the **upper side button** and press **Power**, then choose the file on the firmware update screen.

The same screen is the way back if an update ever fails: keep a known-good firmware file on the SD card.
Once Qalam is installed, *Settings → Check for Updates* finds new releases over Wi-Fi.

## Quran text for Hifz

Hifz reads the Quran from `/.crosspoint/quran/quran.bin` on the SD card. The text is the King Fahd Glorious
Quran Printing Complex (KFGQPC) Warsh data; it is not part of this repository or the releases. To make the file:

1. Download `warshData_v10.json` (KFGQPC Warsh Uthmanic Data) from the
   [KFGQPC developer page](https://qurancomplex.gov.sa/en/techquran/dev/) (also mirrored in
   [quran-data-kfgqpc](https://github.com/thetruetruth/quran-data-kfgqpc/tree/main/warsh/data)).
2. Run `python3 scripts/build_quran.py warshData_v10.json -o quran.bin`.
3. Copy `quran.bin` to `/.crosspoint/quran/` on the SD card.

The ayah texts are copied unchanged; on screen, each surah but At-Tawbah opens with the Basmala and each ayah
ends with an ornate ﴿n﴾ marker. Progress is kept in `/.crosspoint/hifz.bin`.

## Build

```bash
pio run -e large16                 # firmware: .pio/build/large16/firmware-large16.bin
pio run -e simulator_x3            # desktop simulator (X3 screen)
pio run -e large16 -t unit-tests   # host unit tests
```

Release assets must be named `Qalam-<version>-large16.bin`; the updater ignores other names.

## Credits

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) and
  [YACP](https://github.com/Sichroteph/YACP), the firmware Qalam is built on (MIT, see [LICENSE](LICENSE)).
- Fonts, all under the SIL Open Font License 1.1 (license files next to each font in
  `lib/EpdFont/builtinFonts/source/`):
  [Amiri](https://github.com/aliftype/amiri),
  [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic),
  [Inter](https://github.com/rsms/inter) and
  [IBM Plex Sans Hebrew](https://github.com/IBM/plex).
- Adhkar text, following *Hisn al-Muslim* by Sa'id bin Ali bin Wahf al-Qahtani (see `assets/adhkar/`):
  [Morning and Evening Adhkar DB](https://github.com/Seen-Arabic/Morning-And-Evening-Adhkar-DB) by Seen Arabic
  (MIT) and [hisnmuslim_app](https://github.com/rn0x/hisnmuslim_app) by rn0x (MIT).

## License

Qalam is released under the MIT License, see [LICENSE](LICENSE). Bundled fonts, data and libraries keep their own
licenses (for example `freeink-sdk/LICENSE`, the font license files above and `assets/adhkar/LICENSE`).
