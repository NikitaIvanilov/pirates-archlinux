#pragma once

// The headless consumer target compiles the production screen logic with renderer,
// input and asset boundaries supplied by linux/tests. In the game this compiles
// to a false constant and a no-op observer, with no test-harness dependency.
#ifdef PIRATES_FORMATTER_PACKAGE_3A_TEST
#include "formatter_package_3a_test_support.h"
namespace FormatterPackage3A {
inline constexpr bool Headless = true;
inline int TestShipIndex() {
    return g_package3ATestShipIndex;
}
inline void Record(const char* source, bool formatted, bool utf8Formatted, const char* text) {
    Package3ARecord(source, formatted, utf8Formatted, text);
}
} // namespace FormatterPackage3A
#else
namespace FormatterPackage3A {
inline constexpr bool Headless = false;
inline int TestShipIndex() {
    return 0;
}
inline void Record(const char*, bool, bool, const char*) {}
} // namespace FormatterPackage3A
#endif
