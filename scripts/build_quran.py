#!/usr/bin/env python3
"""Build the Quran text file for Hifz from the KFGQPC Warsh data.

    python3 scripts/build_quran.py warshData_v10.json -o quran.bin

Input: "KFGQPC Warsh Uthmanic Data" (warshData_vNN.json) from the King Fahd Glorious
Quran Printing Complex (https://qurancomplex.gov.sa/en/techquran/dev/). Its text is not
part of this repository: download it yourself and copy the output to the SD card as
/.crosspoint/quran/quran.bin.

The ayah texts are copied unchanged. The firmware shows the Basmala at the top of
each surah except At-Tawbah, taken from An-Naml 30, and draws the ayah number that
ends each ayah as an ornate ﴿n﴾ marker.

File layout (little endian):
  magic "QRN1", u16 ayahCount, u16 surahCount (114), char[32] riwayah label (UTF-8),
  u16 surahAyahs[114], u32 offsets[N + 1], then the UTF-8 strings. Strings 0..113 are
  the surah names, 114 the Basmala, 115.. the ayahs in mushaf order. Offsets are
  relative to the start of the strings.
"""
import argparse
import json
import struct

RIWAYAH = "ورش عن نافع"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("source", help="KFGQPC warshData_vNN.json")
    ap.add_argument("-o", "--output", default="quran.bin")
    args = ap.parse_args()

    rows = json.load(open(args.source, encoding="utf-8-sig"))
    rows.sort(key=lambda r: r["id"])
    surah_ayahs = [0] * 114
    names = [""] * 114
    for r in rows:
        s = r["sura_no"] - 1
        surah_ayahs[s] += 1
        assert r["aya_no"] == surah_ayahs[s], (r["sura_no"], r["aya_no"])
        names[s] = r["sura_name_ar"].strip()
    assert all(surah_ayahs) and all(names)

    # The Basmala as KFGQPC writes it in Warsh: the last four words of An-Naml 30.
    naml30 = next(r["aya_text"] for r in rows if r["sura_no"] == 27 and r["aya_no"] == 30)
    basmala = " ".join(naml30.split("\u00a0")[0].split(" ")[-4:])

    strings = [n.encode("utf-8") for n in names] + [basmala.encode("utf-8")]
    strings += [r["aya_text"].encode("utf-8") for r in rows]
    offsets = [0]
    for b in strings:
        offsets.append(offsets[-1] + len(b))

    label = RIWAYAH.encode("utf-8")[:31].ljust(32, b"\0")
    with open(args.output, "wb") as f:
        f.write(b"QRN1")
        f.write(struct.pack("<HH", len(rows), 114))
        f.write(label)
        f.write(struct.pack("<114H", *surah_ayahs))
        f.write(struct.pack("<%dI" % len(offsets), *offsets))
        for b in strings:
            f.write(b)
    print("wrote", args.output, "ayahs", len(rows), "bytes", offsets[-1], "basmala", basmala)


if __name__ == "__main__":
    main()
