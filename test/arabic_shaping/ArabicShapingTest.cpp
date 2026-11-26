#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "BidiUtils.h"
#include "Utf8.h"

namespace {

std::string fromCodepoints(const std::vector<uint32_t>& cps) {
  std::string out;
  for (const uint32_t cp : cps) utf8AppendCodepoint(cp, out);
  return out;
}

std::vector<uint32_t> visual(const std::vector<uint32_t>& logical, BidiUtils::GlyphCoverFn covers = nullptr) {
  std::string out;
  EXPECT_TRUE(BidiUtils::applyBidiVisual(fromCodepoints(logical).c_str(), out, -1, covers, nullptr));
  std::vector<uint32_t> cps;
  const auto* p = reinterpret_cast<const unsigned char*>(out.c_str());
  while (const uint32_t cp = utf8NextCodepoint(&p)) cps.push_back(cp);
  return cps;
}

bool noPresentationForms(const void*, uint32_t cp) { return cp < 0xFB00; }

}  // namespace

// كتب: kaf initial, teh medial, beh final; reversed for left-to-right drawing.
TEST(ArabicShaping, JoinsDualJoiningLetters) {
  EXPECT_EQ(visual({0x0643, 0x062A, 0x0628}), (std::vector<uint32_t>{0xFE90, 0xFE98, 0xFEDB}));
}

// سلام: lam + alef fuse into the final lam-alef ligature; meem stays isolated
// because alef never joins forward.
TEST(ArabicShaping, FusesLamAlef) {
  EXPECT_EQ(visual({0x0633, 0x0644, 0x0627, 0x0645}), (std::vector<uint32_t>{0xFEE1, 0xFEFC, 0xFEB3}));
}

// الأول: letters after a lam-alef ligature must stay in the same reversed run.
TEST(ArabicShaping, LamAlefMidWordKeepsRunTogether) {
  EXPECT_EQ(visual({0x0627, 0x0644, 0x0623, 0x0648, 0x0644}), (std::vector<uint32_t>{0xFEDD, 0xFEED, 0xFEF7, 0xFE8D}));
}

// A forced-LTR path keeps the ellipsis first and the whole Arabic run reversed after it.
TEST(ArabicShaping, LtrParagraphWithArabicPath) {
  std::string out;
  const std::string in = fromCodepoints({0x2026, 0x0020, 0x0627, 0x0644, 0x0623, 0x0648, 0x0644});
  ASSERT_TRUE(BidiUtils::applyBidiVisual(in.c_str(), out, 0));
  EXPECT_EQ(out, fromCodepoints({0x2026, 0x0020, 0xFEDD, 0xFEED, 0xFEF7, 0xFE8D}));
}

// Words are reordered right-to-left and each word is shaped independently.
TEST(ArabicShaping, ReordersWordsInRtlParagraph) {
  EXPECT_EQ(visual({0x0645, 0x062C, 0x0644, 0x062F, 0x0020, 0x0627, 0x0644, 0x0643, 0x062A, 0x0628}),
            (std::vector<uint32_t>{0xFE90, 0xFE98, 0xFEDC, 0xFEDF, 0xFE8D, 0x0020, 0xFEAA, 0xFEE0, 0xFEA0, 0xFEE3}));
}

// Harakat are transparent for joining and follow their base after reversal.
TEST(ArabicShaping, KeepsMarksAfterTheirBase) {
  EXPECT_EQ(visual({0x0628, 0x0650, 0x0633, 0x0652, 0x0645}),
            (std::vector<uint32_t>{0xFEE2, 0xFEB4, 0x0652, 0xFE91, 0x0650}));
}

// A font without presentation forms keeps the base letters instead of
// substituting glyphs it cannot draw.
TEST(ArabicShaping, SkipsFormsTheFontCannotDraw) {
  EXPECT_EQ(visual({0x0643, 0x062A, 0x0628}, noPresentationForms), (std::vector<uint32_t>{0x0628, 0x062A, 0x0643}));
}

// Latin-led text stays LTR; the Arabic run and its digits are placed per UAX#9.
TEST(ArabicShaping, MixedLatinArabicDigits) {
  const std::vector<uint32_t> logical{'B', 'o', 'o', 'k', 's', ' ', 0x0643, 0x062A, 0x0628, ' ', '2', '0', '2', '4'};
  EXPECT_EQ(visual(logical), (std::vector<uint32_t>{'B', 'o', 'o', 'k', 's', ' ', '2', '0', '2', '4', ' ', 0xFE90,
                                                    0xFE98, 0xFEDB}));
}

TEST(ArabicShaping, DetectsArabicAsRtl) {
  EXPECT_TRUE(BidiUtils::startsWithRtl(fromCodepoints({0x0643, 0x062A, 0x0628}).c_str()));
  EXPECT_FALSE(BidiUtils::startsWithRtl("Books"));
}

// Measurement shapes without reordering: same forms as drawing, logical order.
TEST(ArabicShaping, ShapeOnlyKeepsLogicalOrder) {
  std::string out;
  ASSERT_TRUE(BidiUtils::shapeArabic(fromCodepoints({0x0643, 0x062A, 0x0628}).c_str(), out));
  EXPECT_EQ(out, fromCodepoints({0xFEDB, 0xFE98, 0xFE90}));
  ASSERT_TRUE(BidiUtils::shapeArabic(fromCodepoints({0x0633, 0x0644, 0x0627, 0x0645}).c_str(), out));
  EXPECT_EQ(out, fromCodepoints({0xFEB3, 0xFEFC, 0xFEE1}));
  EXPECT_FALSE(BidiUtils::shapeArabic("Books", out));
}
