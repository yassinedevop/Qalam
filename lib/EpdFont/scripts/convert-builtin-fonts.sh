#!/bin/bash

set -e

cd "$(dirname "$0")"

# Qalam's one reading font: 16 pt, regular only. Noto Sans gives Latin, Greek and
# Cyrillic; Inter fills in arrows, math, shapes and other symbols. Groups are
# capped at 8 KB so rendering a page never needs a large decompression buffer.
python fontconvert.py qalam_16_regular 16 \
  ../builtinFonts/source/NotoSans/NotoSans-Regular.ttf \
  ../builtinFonts/source/Inter/Inter-Regular.ttf \
  --additional-intervals 0x0370,0x03FF --additional-intervals 0x2100,0x218F --additional-intervals 0x2300,0x23FF \
  --additional-intervals 0x2460,0x24FF --additional-intervals 0x2500,0x27BF --additional-intervals 0x2B00,0x2BFF \
  --2bit --compress --pnum --darken-aa --max-group-bytes 8192 > ../builtinFonts/qalam_16_regular.h
echo "Generated ../builtinFonts/qalam_16_regular.h"

# The same reading font at 18 pt (the "18 pt" font size). Arabic keeps its Amiri fallback.
python fontconvert.py qalam_18_regular 18 \
  ../builtinFonts/source/NotoSans/NotoSans-Regular.ttf \
  ../builtinFonts/source/Inter/Inter-Regular.ttf \
  --additional-intervals 0x0370,0x03FF --additional-intervals 0x2100,0x218F --additional-intervals 0x2300,0x23FF \
  --additional-intervals 0x2460,0x24FF --additional-intervals 0x2500,0x27BF --additional-intervals 0x2B00,0x2BFF \
  --2bit --compress --pnum --darken-aa --max-group-bytes 8192 > ../builtinFonts/qalam_18_regular.h
echo "Generated ../builtinFonts/qalam_18_regular.h"

# Arabic fallback for the reading font - Amiri at 20 (~25% above 16, since Naskh
# letter bodies are smaller per point): Arabic, Arabic Supplement/Extended-A,
# presentation forms and the common religious ligatures (U+FD3E-FD3F, U+FDF0-FDFC; U+FDFD is wider than a glyph can be).
python fontconvert.py amiri_reader_16 20 ../builtinFonts/source/Amiri/Amiri-Regular.ttf --only-additional-intervals \
  --additional-intervals 0x0600,0x06FF --additional-intervals 0x0750,0x077F --additional-intervals 0x08A0,0x08FF \
  --additional-intervals 0xFB50,0xFBFF --additional-intervals 0xFD3E,0xFD3F --additional-intervals 0xFDF0,0xFDFC \
  --additional-intervals 0xFE70,0xFEFF --2bit --compress --darken-aa --max-group-bytes 8192 \
  > ../builtinFonts/amiri_reader_16.h
echo "Generated ../builtinFonts/amiri_reader_16.h"

# UI Font - Inter

UI_FONT_SIZES=(16 20)
UI_FONT_STYLES=("Regular" "Bold")

for size in ${UI_FONT_SIZES[@]}; do
  for style in ${UI_FONT_STYLES[@]}; do
    font_name="inter_${size}_$(echo $style | tr '[:upper:]' '[:lower:]')"
    font_path="../builtinFonts/source/Inter/Inter-${style}.ttf"
    hebrew_path="../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-${style}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    python fontconvert.py $font_name $size $font_path $hebrew_path $viet_path \
      --additional-intervals 0x05D0,0x05EA > $output_path
    echo "Generated $output_path"
  done
done

# Small UI Font - Inter

python fontconvert.py inter_14_regular 14 \
  ../builtinFonts/source/Inter/Inter-Regular.ttf \
  ../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-Regular.ttf \
  --additional-intervals 0x05D0,0x05EA > ../builtinFonts/inter_14_regular.h

# Compact UI fonts for dense dashboards (stats, battery) - Inter at the original 8/10/12 sizes

for spec in "8 Regular" "10 Regular" "10 Bold" "12 Bold"; do
  set -- $spec
  font_name="compact_${1}_$(echo $2 | tr '[:upper:]' '[:lower:]')"
  python fontconvert.py $font_name $1 ../builtinFonts/source/Inter/Inter-${2}.ttf \
    ../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-${2}.ttf \
    --additional-intervals 0x05D0,0x05EA --2bit --compress --no-kerning --max-group-bytes 8192 > ../builtinFonts/${font_name}.h
  echo "Generated ../builtinFonts/${font_name}.h"
done

# Arabic for the compact small font (reader status bar)
python fontconvert.py amiri_status_11 11 ../builtinFonts/source/Amiri/Amiri-Regular.ttf \
  --only-additional-intervals --additional-intervals 0x0600,0x06FF --additional-intervals 0xFB50,0xFBFF \
  --additional-intervals 0xFE70,0xFEFF --2bit --compress --darken-aa --max-group-bytes 8192 > ../builtinFonts/amiri_status_11.h

# Arabic fallback for UI fonts - Amiri (sized ~25% above the matching Inter size)

for spec in "18 Regular" "20 Regular"; do
  set -- $spec
  font_name="amiri_${1}_$(echo $2 | tr '[:upper:]' '[:lower:]')"
  python fontconvert.py $font_name $1 ../builtinFonts/source/Amiri/Amiri-${2}.ttf \
    --only-additional-intervals --additional-intervals 0x0600,0x06FF \
    --additional-intervals 0xFB50,0xFBFF --additional-intervals 0xFE70,0xFEFF > ../builtinFonts/${font_name}.h
  echo "Generated ../builtinFonts/${font_name}.h"
done

# Large counter digits for the Tasbeeh screen (1-bit, uncompressed: no decompression RAM).
python fontconvert.py tasbeeh_digits 44 ../builtinFonts/source/Inter/Inter-Bold.ttf --only-additional-intervals \
  --additional-intervals 0x0020,0x0020 --additional-intervals 0x002F,0x0039 --no-kerning > ../builtinFonts/tasbeeh_digits.h
echo "Generated ../builtinFonts/tasbeeh_digits.h"

# Clock and counter digits for the tile home (1-bit, uncompressed).
python fontconvert.py desktop_digits 28 ../builtinFonts/source/Inter/Inter-Bold.ttf --only-additional-intervals \
  --additional-intervals 0x0020,0x0020 --additional-intervals 0x002F,0x0039 --no-kerning > ../builtinFonts/desktop_digits.h
echo "Generated ../builtinFonts/desktop_digits.h"

# Large Arabic for the Tasbeeh phrases: Amiri 30, Arabic letters, harakat, presentation
# forms B and the ﷲ / ﷺ ligatures only.
python fontconvert.py tasbeeh_arabic 30 ../builtinFonts/source/Amiri/Amiri-Regular.ttf --only-additional-intervals \
  --additional-intervals 0x0020,0x0020 --additional-intervals 0x0621,0x0652 --additional-intervals 0xFDF2,0xFDF2 \
  --additional-intervals 0xFDFA,0xFDFA --additional-intervals 0xFE70,0xFEFC --2bit --compress --darken-aa \
  --max-group-bytes 8192 > ../builtinFonts/tasbeeh_arabic.h
echo "Generated ../builtinFonts/tasbeeh_arabic.h"

echo ""
echo "Running compression verification..."
python verify_compression.py ../builtinFonts/
