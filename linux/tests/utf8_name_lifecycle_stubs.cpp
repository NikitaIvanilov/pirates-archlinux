#include "utf8_name_lifecycle_support.h"

#if defined(PIRATES_TOWNMENU_REAL_FORMATTER) || defined(PIRATES_FORMATTER_PACKAGE_3A_TEST)
#include <fstream>
#endif
#if defined(PIRATES_TOWNMENU_REAL_FORMATTER)
#include <iterator>
#include <string>
#endif
#ifdef PIRATES_FORMATTER_PACKAGE_3A_TEST
#include "formatter_package_3a_test_support.h"
#endif
#ifdef PIRATES_FORMATTER_PACKAGE_3C_TEST
#include "formatter_package_3c_test_support.h"
#endif

#ifdef PIRATES_SHIPWRIGHT_REFUSAL_TESTING
int ShipwrightPackage3CaptureMessageBox(int x, int y, const char* image,
                                        unsigned int disabledOptions, unsigned int timeoutMs,
                                        MessageBoxSceneFn drawScene, MessageBoxFrameFn onFrame,
                                        int defaultOption, bool playMusic, bool noEscape);
#endif

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
int GovernorPackage3ECaptureMessageBox(int x, int y, unsigned int timeoutMs, const char* text);
void GovernorPackage3ERecordQueuedSound(int script, int volume, int pan, int pitch,
                                        Sound2D** handle, float fadeIn, int variant);
#endif

using namespace LifecycleTest;

#ifdef PIRATES_TAVERN_UTF8_TEST
void TavernSceneCaptureMessageBox();
int TavernSceneNextMessageBoxResult();
#endif

// Minimal globals needed by the retained production function sections.
FileStream g_stream;
NameRecord g_playerName, g_sTmpShipName;
NameRecord g_topPirateNames[TOP_PIRATE_COUNT], g_evilNames[3], g_criminalNames[5];
NameRecord g_shipNames[960], g_playerShipNames[FLEET_SIZE], g_cityNames[CITY_COUNT];
NameRecord g_locationNames[7 * 20], g_nationalPirateNames[16][4];
#if !defined(PIRATES_FORMATTER_PACKAGE_3A_TEST) && !defined(PIRATES_TOWNMENU_REAL_FORMATTER)
PiratesTextFormatter g_textFormatter;
#endif
Ship g_ships[SHIP_COUNT];
ShipType g_shipTypes[SHIP_TYPE_COUNT];
PlayerData g_player;
CityStats g_cityStats[CITY_COUNT];
City g_cities[CITY_COUNT];
LogEntry g_eventLog[EVENT_LOG_CAPACITY];
int g_cityLastShipTicks[CITY_COUNT];
eWarPeace g_warPeace[NATION_SLOTS * NATION_SLOTS];
Mission g_missions[MISSION_COUNT];
DeliveryMission g_deliveryMissions[DELIVERY_MISSION_COUNT];
int g_logEventCount;
short g_heightMap[MAP_CELL_COUNT];
char g_featureMap[MAP_CELL_COUNT];
MapQuest g_mapQuests[MQ_MontalbansHideout + 1];
unsigned char g_mapFlags[MAP_CELL_COUNT];
LandmarkRecord g_oldEventLog[OLD_EVENT_LOG_SIZE];
int g_treasureShipCity, g_treasureShipCityIndex;
TopPirate g_topPirates[TOP_PIRATE_COUNT];
VillainQuest g_villainQuests[VILLAIN_QUEST_COUNT];
int g_hintFlags, g_unusedSavedValue, g_eraStartYear = 1660;
CityLocation g_cityLocations[CITY_COUNT];
signed char g_landCountMap[MAP_CELL_COUNT];
LandingParty g_landingParty;
double g_currentScaledInputLogTimeSecs;
int g_inputLogTimerCounter;
ePlayerSkill g_playerSkill;
OldPlayerData g_oldPlayer;
int g_bLoadingSave, g_difficulty, g_lastCityVisited, g_sailingFrameCount, g_elapsedGameTicks;
unsigned int g_gameFlags;
int g_playerXPosLo, g_playerYPosLo, g_hudWidth = 1280, g_hudHeight = 800;
short g_clickRegionCount;
signed char g_distFromLandMap[MAP_CELL_COUNT];
char g_bQuitting;
unsigned short g_shipWakeAges[SHIP_COUNT];
ShipWake* g_shipWakes[SHIP_WAKE_COUNT];
HCURSOR g_hWaitCursor;
char g_strBuffer[4096];
#ifndef PIRATES_SHIPWRIGHT_REFUSAL_TESTING
bool g_bIronManCareer, g_bIronManResolving;
char g_ironManSaveName[IRON_MAN_SAVE_NAME_SIZE];
IronManFight g_ironManFight;
#endif
String g_emptyString, g_numberText;
int g_daysPerMonth[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
int g_elapsedYears;
int g_locationNamesUsed[7];
int g_bOutputRemarks;
unsigned __int64 g_remarkLevels;
const char* g_mainRemarkGroup = "MAIN";

#ifndef PIRATES_FORMATTER_PACKAGE_3A_TEST
// In-memory file boundary; real SaveGame and P64X code drive this stream.
int FileStream::OpenWide(const wchar_t*, eFileMode, eFileFlags, int) { return FR_OpenFailed; }
int FileStream::Open(const char* path, eFileMode mode, eFileFlags, int) {
    if (path == nullptr) return FR_OpenFailed;
    if (mode == FM_Write) { disk.clear(); fileExists = true; }
    else if (mode == FM_Read && !fileExists) return FR_OpenFailed;
    filePosition = 0;
    m_mode = mode;
    m_handle = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(1));
    m_length = static_cast<DWORD>(disk.size());
    m_path = path;
    return FR_Ok;
}
int FileStream::Close() {
    m_handle = nullptr;
    m_length = static_cast<DWORD>(disk.size());
    return FR_Ok;
}
void FileStream::SetLength(DWORD length) {
    disk.resize(length);
    m_length = length;
    if (filePosition > length) filePosition = length;
}
DWORD FileStream::Seek(LONG distance, DWORD method) {
    long long next = static_cast<long long>(filePosition);
    if (method == FILE_BEGIN) next = distance;
    else if (method == FILE_CURRENT) next += distance;
    else if (method == FILE_END) next = static_cast<long long>(disk.size()) + distance;
    if (next < 0) next = 0;
    if (next > static_cast<long long>(disk.size())) next = static_cast<long long>(disk.size());
    filePosition = static_cast<std::size_t>(next);
    return static_cast<DWORD>(filePosition);
}
DWORD FileStream::Read(void* destination, DWORD count) {
    if (destination == nullptr || filePosition > disk.size()) return 0;
    const std::size_t amount = std::min<std::size_t>(count, disk.size() - filePosition);
    if (amount) std::memcpy(destination, disk.data() + filePosition, amount);
    filePosition += amount;
    return static_cast<DWORD>(amount);
}
DWORD FileStream::Write(const void* source, DWORD count) {
    if (source == nullptr || (m_mode & FM_Write) == 0) return 0;
    if (filePosition + count > disk.size()) disk.resize(filePosition + count);
    if (count) std::memcpy(disk.data() + filePosition, source, count);
    filePosition += count;
    m_length = static_cast<DWORD>(disk.size());
    return count;
}

#endif  // !PIRATES_FORMATTER_PACKAGE_3A_TEST

// Package 3A uses the production FileStream to read real localization files.
// The TownMenu formatter target reads those assets from its explicit test source tree.
int AssetStream::OpenWide(const wchar_t* path, eFileMode mode, eFileFlags flags, int bufferSize) {
#ifdef PIRATES_FORMATTER_PACKAGE_3A_TEST
    return FileStream::OpenWide(path, mode, flags, bufferSize);
#else
    (void)path;
    (void)mode;
    (void)flags;
    (void)bufferSize;
    return FR_OpenFailed;
#endif
}
int AssetStream::Open(const char* path, eFileMode mode, eFileFlags flags, int bufferSize) {
#ifdef PIRATES_FORMATTER_PACKAGE_3A_TEST
    return FileStream::Open(path, mode, flags, bufferSize);
#elif defined(PIRATES_TOWNMENU_REAL_FORMATTER) && defined(PIRATES_TEST_SOURCE_DIR)
    if (path == nullptr) return FR_OpenFailed;
    const std::string fullPath = std::string(PIRATES_TEST_SOURCE_DIR) + "/" + path;
    std::ifstream input(fullPath, std::ios::binary);
    if (!input) return FR_OpenFailed;

    const std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    disk.assign(bytes.begin(), bytes.end());
    filePosition = 0;
    m_mode = mode;
    m_handle = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(1));
    m_length = static_cast<DWORD>(disk.size());
    m_path = path;
    return FR_Ok;
#else
    (void)path;
    (void)mode;
    (void)flags;
    (void)bufferSize;
    return FR_OpenFailed;
#endif
}
int AssetStream::Close() { return FileStream::Close(); }
DWORD AssetStream::GetLength() { return m_length; }
bool AssetStream::IsOpen() { return FileStream::IsOpen(); }
DWORD AssetStream::Seek(LONG d, DWORD m) { return FileStream::Seek(d, m); }
DWORD AssetStream::Read(void* p, DWORD n) { return FileStream::Read(p, n); }
#if !defined(PIRATES_FORMATTER_PACKAGE_3A_TEST) && !defined(PIRATES_TOWNMENU_REAL_FORMATTER)
TextFileStream::~TextFileStream() {}
int TextFileStream::Close() { return AssetStream::Close(); }
DWORD TextFileStream::GetLength() { return 0; }
DWORD TextFileStream::Seek(LONG, DWORD) { return 0; }
DWORD TextFileStream::Read(void*, DWORD) { return 0; }
DWORD TextFileStream::Write(const void*, DWORD) { return 0; }
void TextFileStream::DetectEncoding() {}
void TextFileStream::LoadText() {}
int TextFileStream::ReadLineNarrow(String*) { return 0; }
int TextFileStream::ReadLine(String*) { return 0; }
int TextFileStream::ReadLineWide(WideString*) { return 0; }
int TextFileStream::WriteLine(String*) { return 0; }
int TextFileStream::WriteNarrowLine(String*) { return 0; }
int TextFileStream::WriteWideLine(WideString*) { return 0; }
bool TextFileStream::ReadCharNarrow(char*) { return false; }
bool TextFileStream::ReadChar(char*) { return false; }
bool TextFileStream::ReadWideChar(wchar_t*) { return false; }
void TextFileStream::UnreadChar(char) {}

#endif  // !PIRATES_FORMATTER_PACKAGE_3A_TEST

// The asset reader's disk/archive boundary; production UTF-8 validation and table parsing remain active.
bool ReadUtf8TextAssetWithDiagnostics(const char* path, Utf8Text& output, const char** failureStage) {
    if (failureStage) *failureStage = "UTF-8 validation";
    const std::string bytes = Fixture(path);
    if (bytes.empty()) return false;
    const bool ok = Utf8Text::TryCreate(bytes, output);
    if (ok && failureStage) *failureStage = "";
    return ok;
}
bool ReadUtf8TextAsset(const char* path, Utf8Text& output) {
    return ReadUtf8TextAssetWithDiagnostics(path, output, nullptr);
}

#ifdef PIRATES_FORMATTER_PACKAGE_3C_TEST
int Package3CCaptureMessageBox(int, int, const char*, unsigned int, unsigned int,
                               MessageBoxSceneFn, MessageBoxFrameFn, int, bool, bool);
#endif

// Only formatter/UI presentation is stubbed. Lifecycle wrappers and game/save code are production-linked.
#if !defined(PIRATES_FORMATTER_PACKAGE_3A_TEST) && !defined(PIRATES_TOWNMENU_REAL_FORMATTER)
TextFormatter::TextFormatter() {
    m_language = LANGUAGE_ENGLISH_US;
    m_stringTable = nullptr;
    m_outputSize = 0;
    m_output = nullptr;
    m_tokenPrefix = '@';
}
TextFormatter::~TextFormatter() {}
String TextFormatter::GetLanguageCode() { return String("_ENU"); }
void TextFormatter::GetStringTableName(int, String* name) { if (name) name->Clear(); }
void TextFormatter::SelectDefaultLanguage(bool) {}
String PiratesTextFormatter::GetLanguageCode() { return String("_ENU"); }
void PiratesTextFormatter::GetStringTableName(int language, String* name) {
    if (name) { if (language == LANGUAGE_ENGLISH_US) name->Clear(); else *name = "_ENU"; }
}
void PiratesTextFormatter::SelectDefaultLanguage(bool) {}
void PiratesTextFormatter::OnTextFormatted(String*) {}
char* TextFormatter::SetTextArgs(const char* format, ...) {
    g_strBuffer[0] = '\0';
    va_list args;
    va_start(args, format);
    if (format && std::strcmp(format, "@PCNAME|") == 0) {
        const NameRecord* name = va_arg(args, const NameRecord*);
        if (name) {
            const std::size_t n = std::min<std::size_t>(
                static_cast<std::size_t>(std::max(0, name->text.Length())), sizeof(g_strBuffer) - 2);
            std::memcpy(g_strBuffer, name->text.m_chars, n);
            g_strBuffer[n] = '|';
            g_strBuffer[n + 1] = '\0';
        }
    } else if (format) {
        const std::size_t n = std::min<std::size_t>(std::strlen(format), sizeof(g_strBuffer) - 1);
        std::memcpy(g_strBuffer, format, n);
        g_strBuffer[n] = '\0';
    }
    va_end(args);
    return g_strBuffer;
}
char* TextFormatter::AppendTextArgs(const char* format, ...) {
    if (format) {
        const std::size_t used = std::strlen(g_strBuffer);
        if (used < sizeof(g_strBuffer) - 1) {
            const std::size_t n = std::min<std::size_t>(
                std::strlen(format), sizeof(g_strBuffer) - used - 1);
            std::memcpy(g_strBuffer + used, format, n);
            g_strBuffer[used + n] = '\0';
        }
    }
    return g_strBuffer;
}
void ParseNameRecord(const String* line, NameRecord* name) {
    if (line && name) name->text = line->m_chars;
}
#endif  // !PIRATES_FORMATTER_PACKAGE_3A_TEST

// Non-name UI/world queries are stub boundaries for the production save calls.
// Package 3A links FileStream.cpp for its real loose-file localization readers,
// which already provides these two filesystem functions.
#ifndef PIRATES_FORMATTER_PACKAGE_3A_TEST
bool DoesPathExist(const char* path) {
#ifdef PIRATES_SHIPWRIGHT_REFUSAL_TESTING
    if (path == nullptr) return false;
    const std::string fullPath = std::string(PIRATES_TEST_SOURCE_DIR) + "/" + path;
    std::ifstream input(fullPath, std::ios::binary);
    return static_cast<bool>(input);
#else
    return fileExists;
#endif
}
String GetUserGameDirectory() { return String(); }
#endif
#ifdef PIRATES_FORMATTER_PACKAGE_3C_TEST
int GetClosestCity(int x, int y, int nationMask, int maxDistance, int unwantedFlags) {
    return Package3CGetClosestCity(x, y, nationMask, maxDistance, unwantedFlags);
}
#else
int GetClosestCity(int, int, int, int, int) { return 0; }
#endif
void ResetInputLogTime(double) {}
void ShowTransientPopupMessage() {}
#ifndef PIRATES_TOWNMENU_VISIT_TESTING
int ShowMessageBox(int x, int y, const char* image, unsigned int disabledOptions,
                   unsigned int timeoutMs, MessageBoxSceneFn drawScene,
                   MessageBoxFrameFn onFrame, int defaultOption, bool playMusic, bool noEscape) {
#ifdef PIRATES_TAVERN_UTF8_TEST
    (void)x; (void)y; (void)image; (void)disabledOptions; (void)timeoutMs;
    (void)drawScene; (void)onFrame; (void)defaultOption; (void)playMusic; (void)noEscape;
    TavernSceneCaptureMessageBox();
    return TavernSceneNextMessageBoxResult();
#elif defined(PIRATES_FORMATTER_PACKAGE_3C_TEST)
    return Package3CCaptureMessageBox(x, y, image, disabledOptions, timeoutMs, drawScene,
                                      onFrame, defaultOption, playMusic, noEscape);
#elif defined(PIRATES_SHIPWRIGHT_REFUSAL_TESTING)
    return ShipwrightPackage3CaptureMessageBox(x, y, image, disabledOptions, timeoutMs, drawScene,
                                               onFrame, defaultOption, playMusic, noEscape);
#elif defined(PIRATES_FORMATTER_PACKAGE_3A_TEST)
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    (void)x; (void)y; (void)image; (void)disabledOptions; (void)timeoutMs;
    (void)drawScene; (void)onFrame; (void)defaultOption; (void)playMusic; (void)noEscape;
    return GovernorPackage3ECaptureMessageBox(x, y, timeoutMs, g_strBuffer);
#else
    (void)x; (void)y; (void)image; (void)disabledOptions; (void)timeoutMs;
    (void)drawScene; (void)onFrame; (void)defaultOption; (void)playMusic; (void)noEscape;
    ++g_package3ATestMessageBoxCount;
    return 1;
#endif
#else
    (void)x; (void)y; (void)image; (void)disabledOptions; (void)timeoutMs;
    (void)drawScene; (void)onFrame; (void)defaultOption; (void)playMusic; (void)noEscape;
    return 0;
#endif
}
#endif // !PIRATES_TOWNMENU_VISIT_TESTING

#if !defined(PIRATES_FORMATTER_PACKAGE_3A_TEST) && !defined(PIRATES_TOWNMENU_REAL_WORDWRAP)
int WordWrap(int, int) { return 0; }
#endif
void InitializeMinDistFromCoastMap() {}
#ifndef PIRATES_TOWNMENU_VISIT_TESTING
void QueuePlaySound2D(int script, int volume, int pan, int pitch,
                       Sound2D** handle, float fadeIn, int variant) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ERecordQueuedSound(script, volume, pan, pitch, handle, fadeIn, variant);
#else
    (void)script; (void)volume; (void)pan; (void)pitch; (void)handle; (void)fadeIn; (void)variant;
#endif
}
#endif // !PIRATES_TOWNMENU_VISIT_TESTING

ShipWake::~ShipWake() {}
HCURSOR SdlLoadCursor(LPCSTR) { return nullptr; }
HCURSOR SdlSetCursor(HCURSOR cursor) { return cursor; }
HCURSOR SdlGetCursor() { return nullptr; }
void NoteBusyForHangWatchdog(int) {}
void OutputRemarkToDebugger(const char*, int) {}
void OutputDebugStringF(const char*, ...) {}

