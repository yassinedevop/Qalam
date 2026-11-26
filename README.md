# Qalam

E-reader firmware for the Xteink X3 and X4, built on [YACP](https://github.com/Sichroteph/YACP) and tuned for speed and Arabic reading.

- Arabic shaping and right-to-left layout in books and the UI, with built-in Amiri fallback fonts
- Fast chapter indexing and low power use with SD-card fonts
- Large (16 px and up) UI and reading fonts

## Build

```bash
pio run -e large16            # firmware: .pio/build/large16/firmware-large16.bin
pio run -e simulator_x3       # desktop simulator (X3 screen)
```

Install by copying `firmware-large16.bin` to the SD card and using the device's firmware update screen
(hold the upper side button while pressing Power).

Full documentation is coming.

## License

See [LICENSE](LICENSE). Bundled fonts and libraries keep their own licenses (for example `freeink-sdk/LICENSE`,
`lib/EpdFont/builtinFonts/source/Amiri/OFL.txt`).
