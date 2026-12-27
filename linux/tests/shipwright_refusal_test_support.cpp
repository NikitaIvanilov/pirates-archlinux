#include "utf8_name_lifecycle_support.h"

#include <cstdint>
#include <string>
#include <vector>

namespace LifecycleTest {
std::vector<std::uint8_t> disk;
std::size_t filePosition = 0;
bool fileExists = false;
std::string cityVersion = "1";
std::string Fixture(const char*) { return {}; }
}

bool g_bTalkLikeAPirateDay = false;
char g_bCanadian = 0;
