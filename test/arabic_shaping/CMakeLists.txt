enable_language(C)

add_executable(ArabicShapingTest
  ArabicShapingTest.cpp
  ${REPO_ROOT}/lib/MiniBidi/BidiUtils.cpp
  ${REPO_ROOT}/lib/MiniBidi/minibidi.c
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
)

target_include_directories(ArabicShapingTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stub
  ${REPO_ROOT}/lib/MiniBidi
  ${REPO_ROOT}/lib/Utf8
)

target_link_libraries(ArabicShapingTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ArabicShapingTest)
