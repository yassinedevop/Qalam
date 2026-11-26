#pragma once

// Reading fonts have generated variants with identical variable names:
//   default: emoji/symbol fallback + PHM CJK fallback
//   OMIT_EMOJI_FONTS: primary fonts only, no emoji and no PHM CJK
//
// Generate the variants with lib/EpdFont/scripts/convert-builtin-fonts.sh.
//
// Per-size guards:
//   OMIT_TEENSY_FONT - excludes 8px (Teensy) reading fonts; used by env:xlarge
//   OMIT_ITTY_BITTY_FONT  - excludes 9px (Itty Bitty) reading fonts; used by env:xlarge
//   OMIT_TINY_FONT   - excludes 10px (Tiny) reading fonts; used by env:xlarge
//   OMIT_SMALL_FONT  - excludes 12px (Small) reading fonts
//   OMIT_MEDIUM_FONT - excludes 14px (Medium) reading fonts
//   OMIT_LARGE_FONT  - excludes 16px (Large) reading fonts
//   OMIT_XLARGE_FONT - excludes 18px (Extra Large) reading fonts; used by env:tiny
//   OMIT_HUGE_FONT   - excludes 20px (Huge) reading fonts; used by all firmware envs except env:xlarge
#ifdef OMIT_EMOJI_FONTS
#define BUILTIN_READING_FONT_HEADER(name) <builtinFonts/noemoji/name.h>
#else
#define BUILTIN_READING_FONT_HEADER(name) <builtinFonts/name.h>
#endif

#ifndef OMIT_TEENSY_FONT
#include BUILTIN_READING_FONT_HEADER(bitter_8_bold)
#include BUILTIN_READING_FONT_HEADER(bitter_8_bolditalic)
#include BUILTIN_READING_FONT_HEADER(bitter_8_italic)
#include BUILTIN_READING_FONT_HEADER(bitter_8_regular)
#endif
#ifndef OMIT_ITTY_BITTY_FONT
#include BUILTIN_READING_FONT_HEADER(bitter_9_bold)
#include BUILTIN_READING_FONT_HEADER(bitter_9_bolditalic)
#include BUILTIN_READING_FONT_HEADER(bitter_9_italic)
#include BUILTIN_READING_FONT_HEADER(bitter_9_regular)
#endif
#ifndef OMIT_TINY_FONT
#include BUILTIN_READING_FONT_HEADER(bitter_10_bold)
#include BUILTIN_READING_FONT_HEADER(bitter_10_bolditalic)
#include BUILTIN_READING_FONT_HEADER(bitter_10_italic)
#include BUILTIN_READING_FONT_HEADER(bitter_10_regular)
#endif
#ifndef OMIT_SMALL_FONT
#include BUILTIN_READING_FONT_HEADER(bitter_12_bold)
#include BUILTIN_READING_FONT_HEADER(bitter_12_bolditalic)
#include BUILTIN_READING_FONT_HEADER(bitter_12_italic)
#include BUILTIN_READING_FONT_HEADER(bitter_12_regular)
#endif
#ifndef OMIT_MEDIUM_FONT
#include BUILTIN_READING_FONT_HEADER(bitter_14_bold)
#include BUILTIN_READING_FONT_HEADER(bitter_14_bolditalic)
#include BUILTIN_READING_FONT_HEADER(bitter_14_italic)
#include BUILTIN_READING_FONT_HEADER(bitter_14_regular)
#endif
#ifndef OMIT_LARGE_FONT
#include BUILTIN_READING_FONT_HEADER(bitter_16_bold)
#include BUILTIN_READING_FONT_HEADER(bitter_16_bolditalic)
#include BUILTIN_READING_FONT_HEADER(bitter_16_italic)
#include BUILTIN_READING_FONT_HEADER(bitter_16_regular)
#endif
#ifndef OMIT_XLARGE_FONT
#include BUILTIN_READING_FONT_HEADER(bitter_18_bold)
#include BUILTIN_READING_FONT_HEADER(bitter_18_bolditalic)
#include BUILTIN_READING_FONT_HEADER(bitter_18_italic)
#include BUILTIN_READING_FONT_HEADER(bitter_18_regular)
#endif
#ifndef OMIT_HUGE_FONT
#include BUILTIN_READING_FONT_HEADER(bitter_20_bold)
#include BUILTIN_READING_FONT_HEADER(bitter_20_bolditalic)
#include BUILTIN_READING_FONT_HEADER(bitter_20_italic)
#include BUILTIN_READING_FONT_HEADER(bitter_20_regular)
#endif

#ifndef OMIT_TEENSY_FONT
#include BUILTIN_READING_FONT_HEADER(lexenddeca_8_bold)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_8_bolditalic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_8_italic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_8_regular)
#endif
#ifndef OMIT_ITTY_BITTY_FONT
#include BUILTIN_READING_FONT_HEADER(lexenddeca_9_bold)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_9_bolditalic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_9_italic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_9_regular)
#endif
#ifndef OMIT_TINY_FONT
#include BUILTIN_READING_FONT_HEADER(lexenddeca_10_bold)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_10_bolditalic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_10_italic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_10_regular)
#endif
#ifndef OMIT_SMALL_FONT
#include BUILTIN_READING_FONT_HEADER(lexenddeca_12_bold)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_12_bolditalic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_12_italic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_12_regular)
#endif
#ifndef OMIT_MEDIUM_FONT
#include BUILTIN_READING_FONT_HEADER(lexenddeca_14_bold)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_14_bolditalic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_14_italic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_14_regular)
#endif
#ifndef OMIT_LARGE_FONT
#include BUILTIN_READING_FONT_HEADER(lexenddeca_16_bold)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_16_bolditalic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_16_italic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_16_regular)
#endif
#ifndef OMIT_XLARGE_FONT
#include BUILTIN_READING_FONT_HEADER(lexenddeca_18_bold)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_18_bolditalic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_18_italic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_18_regular)
#endif
#ifndef OMIT_HUGE_FONT
#include BUILTIN_READING_FONT_HEADER(lexenddeca_20_bold)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_20_bolditalic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_20_italic)
#include BUILTIN_READING_FONT_HEADER(lexenddeca_20_regular)
#endif

#undef BUILTIN_READING_FONT_HEADER

// Arabic fallback for reading fonts (Amiri, 2-bit compressed, ~25% above the reading size).
#ifndef OMIT_TEENSY_FONT
#include <builtinFonts/amiri_reader_8.h>
#endif
#ifndef OMIT_ITTY_BITTY_FONT
#include <builtinFonts/amiri_reader_9.h>
#endif
#ifndef OMIT_TINY_FONT
#include <builtinFonts/amiri_reader_10.h>
#endif
#ifndef OMIT_SMALL_FONT
#include <builtinFonts/amiri_reader_12.h>
#endif
#ifndef OMIT_MEDIUM_FONT
#include <builtinFonts/amiri_reader_14.h>
#endif
#ifndef OMIT_LARGE_FONT
#include <builtinFonts/amiri_reader_16.h>
#endif
#ifndef OMIT_XLARGE_FONT
#include <builtinFonts/amiri_reader_18.h>
#endif
#ifndef OMIT_HUGE_FONT
#include <builtinFonts/amiri_reader_20.h>
#endif

// UI fonts - no emoji or PHM variants.
#include <builtinFonts/inter_14_regular.h>
#include <builtinFonts/inter_16_bold.h>
#include <builtinFonts/inter_16_regular.h>
#include <builtinFonts/inter_20_bold.h>
#include <builtinFonts/inter_20_regular.h>

// Compact UI fonts (old 8/10/12 px sizes) for dense dashboards; 2-bit compressed, no kerning.
#include <builtinFonts/compact_10_bold.h>
#include <builtinFonts/compact_10_regular.h>
#include <builtinFonts/compact_12_bold.h>
#include <builtinFonts/compact_8_regular.h>
#include <builtinFonts/amiri_status_11.h>  // Arabic for the compact small font (reader status bar)

// Arabic fallback for UI fonts (Amiri, base + presentation forms), ~25% larger
// than the Latin size because Naskh letter bodies are smaller per point.
#include <builtinFonts/amiri_18_regular.h>
#include <builtinFonts/amiri_20_regular.h>
