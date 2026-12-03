# Adhkar data

Both sources follow *Hisn al-Muslim* (حصن المسلم) by Sa'id bin Ali bin Wahf al-Qahtani.

- `ar.json` and `LICENSE`: morning and evening adhkar, from
  [Seen-Arabic/Morning-And-Evening-Adhkar-DB](https://github.com/Seen-Arabic/Morning-And-Evening-Adhkar-DB)
  (MIT License).
- `after_prayer.json` and `LICENSE-hisnmuslim_app`: the chapter "الأذكار بعد السلام من الصلاة" (adhkar after
  the salam of the prayer), extracted unchanged from `public/json/hisnmuslim.json` in
  [rn0x/hisnmuslim_app](https://github.com/rn0x/hisnmuslim_app) (MIT License).

`scripts/build_adhkar.py` turns these files into `src/devotion/AdhkarData.h`. For the after-prayer texts it
only changes presentation: it removes the `(( ))` quote marks, shows the instruction that follows a dhikr
(for example "after Maghrib and Fajr") in parentheses, and uses "،" between the verses of the three Quls as
the morning data does. Run it again after updating the JSON files.
