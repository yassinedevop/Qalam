#include "BidiUtils.h"

extern "C" {
#include "minibidi.h"
}

#undef when
#undef otherwise

#include <Logging.h>
#include <Utf8.h>

#include "arab_shaping_data.h"

#include <cstring>

namespace {

bool isNaturalDirectionClass(const uchar cls) {
  switch (cls) {
    case L:
    case R:
    case AL:
    case EN:
    case AN:
      return true;
    default:
      return false;
  }
}

uint8_t arabJoin(uint32_t cp) {
  if (cp >= arab::kJoinLo && cp <= arab::kJoinHi) return arab::kJoinType[cp - arab::kJoinLo];
  return arab::kU;
}

const arab::Forms* arabFormsFor(uint32_t cp) {
  uint32_t lo = 0, hi = arab::kFormsCount;
  while (lo < hi) {
    const uint32_t mid = (lo + hi) / 2;
    if (arab::kForms[mid].base < cp) lo = mid + 1;
    else hi = mid;
  }
  return lo < arab::kFormsCount && arab::kForms[lo].base == static_cast<uint16_t>(cp) ? &arab::kForms[lo] : nullptr;
}

const arab::LamAlef* lamAlefFor(uint32_t alefCp) {
  for (uint32_t i = 0; i < arab::kLamAlefCount; ++i) {
    if (arab::kLamAlef[i].alef == alefCp) return &arab::kLamAlef[i];
  }
  return nullptr;
}

// Arabic contextual shaping on a logical-order line (run before do_bidi): picks
// isolated/final/initial/medial forms and fuses lam-alef. A consumed alef gets
// wc = 0 for the caller to remove. Context is read from origwc so earlier
// substitutions never affect later decisions.
void shapeArabicInPlace(bidi_char* line, int count, BidiUtils::GlyphCoverFn covers, const void* coverCtx) {
  bool hasArabic = false;
  for (int i = 0; i < count; ++i) {
    if (line[i].origwc >= arab::kJoinLo && line[i].origwc <= arab::kJoinHi) {
      hasArabic = true;
      break;
    }
  }
  if (!hasArabic) return;

  const auto canDraw = [covers, coverCtx](uint32_t cp) { return cp != 0 && (!covers || covers(coverCtx, cp)); };

  bool prevJoins = false;  // previous non-transparent letter connects forward
  for (int i = 0; i < count; ++i) {
    const uint32_t cp = line[i].origwc;
    const uint8_t jt = arabJoin(cp);
    if (jt == arab::kT) continue;

    const arab::Forms* forms = arabFormsFor(cp);
    if (!forms) {
      prevJoins = jt == arab::kC || jt == arab::kD || jt == arab::kL;
      continue;
    }

    int nextIdx = -1;
    for (int j = i + 1; j < count; ++j) {
      if (arabJoin(line[j].origwc) != arab::kT) {
        nextIdx = j;
        break;
      }
    }

    if (cp == 0x0644 && nextIdx == i + 1) {
      if (const arab::LamAlef* la = lamAlefFor(line[nextIdx].origwc)) {
        const uint32_t lig = prevJoins ? la->final : la->isolated;
        if (canDraw(lig)) {
          line[i].wc = lig;
          line[nextIdx].wc = 0;
          i = nextIdx;
          prevJoins = false;
          continue;
        }
      }
    }

    const uint8_t njt = nextIdx >= 0 ? arabJoin(line[nextIdx].origwc) : static_cast<uint8_t>(arab::kU);
    const bool nextAccepts = njt == arab::kD || njt == arab::kR || njt == arab::kC;
    const bool joinsPrev = prevJoins && (jt == arab::kD || jt == arab::kR);
    const bool joinsNext = jt == arab::kD && nextAccepts;

    int formIndex = 0;  // isolated, final, initial, medial
    if (joinsPrev && joinsNext) formIndex = 3;
    else if (joinsPrev) formIndex = 1;
    else if (joinsNext) formIndex = 2;

    if (canDraw(forms->forms[formIndex])) {
      line[i].wc = forms->forms[formIndex];
    } else if (canDraw(forms->forms[0])) {
      line[i].wc = forms->forms[0];
    }
    prevJoins = jt == arab::kD;
  }
}

}  // namespace

namespace BidiUtils {

bool startsWithRtl(const char* utf8, int maxStrongChars) {
  if (!utf8 || maxStrongChars <= 0) return false;

  auto* p = reinterpret_cast<const unsigned char*>(utf8);
  int checked = 0;
  while (*p) {
    const uint32_t cp = utf8NextCodepoint(&p);
    if (!cp || cp == REPLACEMENT_GLYPH) break;

    const uchar cls = bidi_class(cp);
    if (cls == R || cls == AL) return true;
    if (cls == L) return false;
    checked++;
    if (checked >= maxStrongChars) break;
  }
  return false;
}

int detectParagraphLevel(const char* utf8, const int fallbackLevel, const int maxStrongChars) {
  if (!utf8 || maxStrongChars <= 0) return fallbackLevel & 1;

  auto* p = reinterpret_cast<const unsigned char*>(utf8);
  int checked = 0;
  while (*p) {
    const uint32_t cp = utf8NextCodepoint(&p);
    if (!cp || cp == REPLACEMENT_GLYPH) break;

    const uchar cls = bidi_class(cp);
    if (cls == R || cls == AL) return 1;
    if (cls == L) return 0;
    checked++;
    if (checked >= maxStrongChars) break;
  }

  return fallbackLevel & 1;
}

bool applyBidiVisual(const char* utf8, std::string& out, int paragraphLevel, GlyphCoverFn covers,
                     const void* coverCtx) {
  if (!utf8 || !*utf8) return false;

  static bidi_char line[BIDI_MAX_LINE];
  int count = 0;
  auto* p = reinterpret_cast<const unsigned char*>(utf8);
  while (*p) {
    if (count >= BIDI_MAX_LINE) {
      LOG_DBG("BIDI", "applyBidiVisual: input exceeds BIDI_MAX_LINE (%d chars), returning unprocessed", BIDI_MAX_LINE);
      return false;
    }

    const uint32_t cp = utf8NextCodepoint(&p);
    if (!cp || cp == REPLACEMENT_GLYPH) break;
    line[count].origwc = line[count].wc = cp;
    line[count].index = static_cast<uint16_t>(count);
    count++;
  }
  if (!count) return false;

  shapeArabicInPlace(line, count, covers, coverCtx);

  // Drop alefs consumed by lam-alef ligatures before bidi; a placeholder would
  // be classed as a neutral and split the RTL run around it.
  int kept = 0;
  for (int i = 0; i < count; i++) {
    if (line[i].wc != 0) line[kept++] = line[i];
  }
  count = kept;

  const bool autodir = (paragraphLevel < 0);
  const int level = autodir ? 0 : (paragraphLevel & 1);
  do_bidi(autodir, level, line, count);

  // Reversed runs put marks before their base; the renderer attaches a mark to
  // the glyph drawn just before it, so move each reversed base ahead of its marks.
  for (int i = 0; i < count;) {
    if (bidi_class(line[i].origwc) != NSM) {
      ++i;
      continue;
    }
    int j = i;
    while (j < count && bidi_class(line[j].origwc) == NSM) ++j;
    if (j < count && line[j].index < line[i].index) {
      const bidi_char base = line[j];
      std::memmove(&line[i + 1], &line[i], static_cast<size_t>(j - i) * sizeof(bidi_char));
      line[i] = base;
      i = j + 1;
    } else {
      i = j;
    }
  }

  out.clear();
  out.reserve(std::strlen(utf8));
  for (int i = 0; i < count; i++) {
    utf8AppendCodepoint(line[i].wc, out);
  }
  return true;
}

bool shapeArabic(const char* utf8, std::string& out, GlyphCoverFn covers, const void* coverCtx) {
  if (!utf8 || !*utf8) return false;

  static bidi_char line[BIDI_MAX_LINE];
  int count = 0;
  bool hasArabic = false;
  auto* p = reinterpret_cast<const unsigned char*>(utf8);
  while (*p) {
    if (count >= BIDI_MAX_LINE) return false;
    const uint32_t cp = utf8NextCodepoint(&p);
    if (!cp || cp == REPLACEMENT_GLYPH) break;
    hasArabic = hasArabic || (cp >= arab::kJoinLo && cp <= arab::kJoinHi);
    line[count].origwc = line[count].wc = cp;
    line[count].index = static_cast<uint16_t>(count);
    count++;
  }
  if (!hasArabic) return false;

  shapeArabicInPlace(line, count, covers, coverCtx);

  out.clear();
  out.reserve(std::strlen(utf8));
  for (int i = 0; i < count; i++) {
    if (line[i].wc != 0) utf8AppendCodepoint(line[i].wc, out);
  }
  return true;
}

bool computeVisualWordOrder(const std::vector<std::string>& words, bool paragraphIsRtl,
                            std::vector<uint16_t>& visualOrder) {
  visualOrder.clear();
  const size_t nWords = words.size();
  if (nWords <= 1 || nWords > BIDI_MAX_LINE) return false;

  static bidi_char line[BIDI_MAX_LINE];
  int count = 0;
  bool truncated = false;

  for (size_t w = 0; w < nWords && !truncated; w++) {
    auto* p = reinterpret_cast<const unsigned char*>(words[w].c_str());
    while (*p) {
      if (count >= BIDI_MAX_LINE) {
        truncated = true;
        break;
      }
      const uint32_t cp = utf8NextCodepoint(&p);
      if (!cp || cp == REPLACEMENT_GLYPH) break;
      line[count].origwc = line[count].wc = cp;
      line[count].index = static_cast<uint16_t>(w);
      count++;
    }

    if (!truncated && w + 1 < nWords) {
      if (count >= BIDI_MAX_LINE) {
        truncated = true;
        break;
      }
      line[count].origwc = line[count].wc = ' ';
      line[count].index = static_cast<uint16_t>(nWords);
      count++;
    }
  }

  if (truncated || count == 0) return false;

  // Fast-path for homogeneous lines: skip UAX#9 if there's no mixing.
  bool hasL = false, hasR = false;
  for (int i = 0; i < count; i++) {
    uchar bc = bidi_class(line[i].wc);
    if (bc == L || bc == EN || bc == AN)
      hasL = true;
    else if (bc == R || bc == AL)
      hasR = true;
  }

  // Purely LTR line in RTL paragraph: identity order, but we might still need to reorder
  // if some characters are mirrored or neutral resolution differs.
  // Actually, UAX#9 rule L1/L2 says purely LTR in RTL para stays as is (identity).
  // Purely RTL line: just reverse the words.
  if (!hasL && hasR && paragraphIsRtl) {
    visualOrder.reserve(nWords);
    for (int i = static_cast<int>(nWords) - 1; i >= 0; i--) {
      visualOrder.push_back(static_cast<uint16_t>(i));
    }
    return true;
  }
  if (!hasR) {
    if (!paragraphIsRtl) {
      // Pure LTR in LTR paragraph: nothing to do.
      return false;
    }
    // Pure LTR in RTL paragraph: no word reordering, but must use the
    // willReorder (left-to-right) positioning path, not the RTL right-to-left path.
    visualOrder.reserve(nWords);
    for (size_t i = 0; i < nWords; i++) {
      visualOrder.push_back(static_cast<uint16_t>(i));
    }
    return true;
  }

  do_bidi(/*autodir=*/false, paragraphIsRtl ? 1 : 0, line, count);

  uint16_t firstAny[BIDI_MAX_LINE];
  uint16_t firstNatural[BIDI_MAX_LINE];
  for (size_t w = 0; w < nWords; w++) {
    firstAny[w] = UINT16_MAX;
    firstNatural[w] = UINT16_MAX;
  }

  for (int i = 0; i < count; i++) {
    const uint16_t w = line[i].index;
    if (w >= nWords) continue;

    if (firstAny[w] == UINT16_MAX) {
      firstAny[w] = static_cast<uint16_t>(i);
    }

    if (firstNatural[w] == UINT16_MAX && isNaturalDirectionClass(bidi_class(line[i].wc))) {
      firstNatural[w] = static_cast<uint16_t>(i);
    }
  }

  visualOrder.reserve(nWords);
  for (int i = 0; i < count; i++) {
    const uint16_t w = line[i].index;
    if (w >= nWords) continue;

    const uint16_t anchor = firstNatural[w] != UINT16_MAX ? firstNatural[w] : firstAny[w];
    if (anchor == UINT16_MAX) {
      visualOrder.clear();
      return false;
    }
    if (anchor == static_cast<uint16_t>(i)) {
      visualOrder.push_back(w);
    }
  }

  if (visualOrder.size() != nWords) {
    visualOrder.clear();
    return false;
  }

  // Check if the order is exactly the same as the original input
  bool needsReorder = false;
  for (size_t i = 0; i < nWords; i++) {
    if (visualOrder[i] != i) {
      needsReorder = true;
      break;
    }
  }

  if (!needsReorder) {
    visualOrder.clear();
    return false;
  }

  return true;
}

}  // namespace BidiUtils
