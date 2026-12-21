#pragma once

// Qalam's one reading font: 16 pt, regular style only (bold/italic text falls back
// to regular). Latin, Greek, Cyrillic and symbols come from Noto Sans + Inter;
// Arabic comes from the Amiri fallback, sized ~25% larger. Both are 2-bit
// compressed with 8 KB groups so a page never needs a large decompression buffer.
// Regenerate with lib/EpdFont/scripts/convert-builtin-fonts.sh.
#include <builtinFonts/qalam_16_regular.h>
#include <builtinFonts/qalam_18_regular.h>
#include <builtinFonts/amiri_reader_16.h>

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

// Large counter digits for the Tasbeeh screen (Inter Bold 44, digits and '/' only,
// 1-bit uncompressed so drawing needs no decompression buffer).
#include <builtinFonts/tasbeeh_digits.h>
#include <builtinFonts/desktop_digits.h>
// Large Arabic for the Tasbeeh phrases (Amiri 30, letters + presentation forms only).
#include <builtinFonts/tasbeeh_arabic.h>
