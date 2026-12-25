#include "utf8_name_lifecycle_support.h"
#include "townmenu_visit_test_support.h"
#include "town/TownMenuPlatform.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <string>

#include "audio/AudioControl.h"
#include "core/AssetIndex.h"
#include "core/StringTable.h"
#include "core/Thread.h"
#include "game/CityEconomy.h"
#include "game/CrewAllocation.h"
#include "game/EventLog.h"
#include "game/GameGlobals.h"
#include "game/GameState.h"
#include "input/Input.h"
#include "sailing/ShipNavigation.h"
#include "sailing/WorldClock.h"
#include "town/TownMenu.h"
#include "town/TownScene.h"
#include "town/Tavern.h"
#include "ui/MessageBox.h"

using namespace LifecycleTest;

namespace LifecycleTest {
std::vector<std::uint8_t> disk;
std::size_t filePosition = 0;
bool fileExists = false;
std::string cityVersion = "1";
std::string Fixture(const char*) { return {}; }
}

int g_curSpecialItemOffered;
int g_curUpgradeOffered;
int g_curRecruitableMen;
int g_curCityPrices[GOOD_TYPE_COUNT];
int g_curCityPrevStock[GOOD_TYPE_COUNT];
int g_curCityStock[GOOD_TYPE_COUNT];
int g_talkedToInTavern;
int g_tavernRecruitResult;
int g_screenId;
int g_screenDepth;
int g_screenStack[100];
int g_townMusicVariant;
float g_leaderSceneFlash;
float g_pendingScreenFlash;
char g_bWeddingMusicPlaying;
char g_bMusicPlaying;
char g_bMusic2Playing;
Sound2D* g_musicSound;
Sound2D* g_merchantSpeech;
Sound2D* g_governorSpeech;
SoundGroup* g_townAmbience;
StringTable* g_pStringTable = nullptr;
bool g_fixEnabled[FIX_COUNT] = {};
bool g_bIndianRelations = false;
bool g_bPirateHavenRelations = false;
bool g_bEnemyMerchantsRefuse = false;
NiTArray<StringTable*>* g_openStringTables = nullptr;
int g_tempFileCount = 0;

char g_bCanadian = 0;
bool g_bTalkLikeAPirateDay = false;
TlsSlot g_threadSlot;
Mutex g_fileMutex;

// TextFormat.cpp and StringTable.cpp are linked as production code; keep their
// external asset/thread services at the native-test boundary.
AssetIndex* MountAssetIndex(const char*, const char*) { return nullptr; }
bool OutputIniParserRemarksF(int, const char*, ...) { return true; }
// The locale integration fixture reads loose checkout files; packed archive entries are outside this harness.
// Keep these engine archive edges linkable without pretending to exercise FPK I/O.
DWORD FpkArchive::ReadEntry(DWORD count, AssetEntry* entry, void* destination) {
    (void)count;
    (void)entry;
    (void)destination;
    return 0;
}
unsigned int AssetEntry::Seek(LONG distance, DWORD method) {
    long long next = static_cast<long long>(position);
    if (method == FILE_BEGIN) {
        next = distance;
    } else if (method == FILE_CURRENT) {
        next += distance;
    } else if (method == FILE_END) {
        next = size + static_cast<long long>(distance);
    }
    if (next < 0) next = 0;
    if (next > static_cast<long long>(size)) next = size;
    position = static_cast<unsigned int>(next);
    return position;
}
bool AssetExists(const char* path) {
#if defined(PIRATES_TEST_SOURCE_DIR)
    if (path == nullptr) return false;
    const std::string fullPath = std::string(PIRATES_TEST_SOURCE_DIR) + "/" + path;
    std::ifstream input(fullPath, std::ios::binary);
    return input.good();
#else
    (void)path;
    return false;
#endif
}
TlsSlot::~TlsSlot() {
    if (m_index != TLS_OUT_OF_INDEXES) TlsFree(m_index);
}
DWORD Thread::Wait(HANDLE handle, DWORD milliseconds) {
    return WaitForSingleObject(handle, milliseconds);
}

namespace TownMenuVisitTest {
static std::vector<CapturedCard> s_cards;
static std::vector<std::string> s_events;
static std::vector<int> s_choices;
static std::size_t s_choiceIndex = 0;
static int s_crewHappiness = 2;
static int s_merchantVisits = 0;
static int s_shipwrightVisits = 0;
static int s_statusVisits = 0;
static int s_leaderVisits = 0;
static int s_tavernVisits = 0;
static int s_waterDetail = 3;
static bool s_landscapeAttached = true;
static unsigned int s_streamingInterval = 0;
static int s_crewAtAllocation = -1;
static int s_allocationCalls = 0;

void Reset() {
    s_cards.clear();
    s_events.clear();
    s_choices.clear();
    s_choiceIndex = 0;
    s_crewHappiness = 2;
    s_merchantVisits = s_shipwrightVisits = s_statusVisits = 0;
    s_leaderVisits = s_tavernVisits = 0;
    s_waterDetail = 3;
    s_landscapeAttached = true;
    s_streamingInterval = 0;
    s_crewAtAllocation = -1;
    s_allocationCalls = 0;
}

void SetChoices(const std::vector<int>& choices) {
    s_choices = choices;
    s_choiceIndex = 0;
}
void SetCrewHappiness(int value) { s_crewHappiness = value; }
const std::vector<CapturedCard>& Cards() { return s_cards; }
const std::vector<std::string>& Events() { return s_events; }
int MerchantVisits() { return s_merchantVisits; }
int ShipwrightVisits() { return s_shipwrightVisits; }
int StatusVisits() { return s_statusVisits; }
int LeaderVisits() { return s_leaderVisits; }
int TavernVisits() { return s_tavernVisits; }
int WaterDetail() { return s_waterDetail; }
bool LandscapeAttached() { return s_landscapeAttached; }
unsigned int StreamingInterval() { return s_streamingInterval; }
int CrewAtAllocation() { return s_crewAtAllocation; }
int AllocationCalls() { return s_allocationCalls; }
void Event(const char* value);
int CrewHappiness() { return s_crewHappiness; }
void SetWaterDetail(int detail) { s_waterDetail = detail; }
void SetStreamingInterval(unsigned int interval) { s_streamingInterval = interval; }
void DetachLandscape() { s_landscapeAttached = false; }
void AttachLandscape() { s_landscapeAttached = true; }
void RecordAllocation(int crew) { s_crewAtAllocation = crew; ++s_allocationCalls; }
void RecordMerchantVisit() { ++s_merchantVisits; Event("merchant"); }
void RecordShipwrightVisit() { ++s_shipwrightVisits; Event("shipwright"); }
void RecordStatusVisit() { ++s_statusVisits; Event("status"); }
void RecordLeaderVisit() { ++s_leaderVisits; Event("leader"); }
void RecordTavernVisit() { ++s_tavernVisits; Event("tavern"); }

int NextChoice() {
    if (s_choiceIndex < s_choices.size()) return s_choices[s_choiceIndex++];
    return TOWN_OPTION_STATUS + 1;
}
void Capture(int timeout, int disabled, int city, int highlighted) {
    s_cards.push_back({timeout, disabled, city, highlighted, g_strBuffer});
}
void Event(const char* value) { s_events.emplace_back(value); }
} // namespace TownMenuVisitTest

// The card itself is the test's scripted UI boundary. VisitTown remains real.
int ShowTownCard(int timeout, int disabledOptions, int cityIndex, int highlighted) {
    TownMenuVisitTest::Capture(timeout, disabledOptions, cityIndex, highlighted);
    if (timeout == TOWN_CARD_WAIT) return TownMenuVisitTest::NextChoice();
    return 0;
}

void TownMenuSetStreamingInterval(unsigned int interval) {
    TownMenuVisitTest::SetStreamingInterval(interval);
}
void TownMenuStopSailingSounds() {}
void TownMenuStartTownSounds(bool keepMusic) { (void)keepMusic; }
void TownMenuStopTownSounds(bool keepMusic) { (void)keepMusic; }
void TownMenuStartSailingSounds() {}
void TownMenuPlayTownMusic(int music) { (void)music; }
void TownMenuPlayArrivalMusic() {}
void TownMenuPlayReturnMusic() {}
void TownMenuPostTownAmbiencePlay(int group) { (void)group; }
void TownMenuPostTownAmbienceStop(float fadeTime) { (void)fadeTime; }
void TownMenuRenderFrame(float flashDuration) { (void)flashDuration; }
void TownMenuFadeIntoScene(int disabledOptions, int cityIndex) {
    (void)disabledOptions;
    (void)cityIndex;
}
void TownMenuFadeOutScene() {}
int TownMenuDetachLandscape() {
    TownMenuVisitTest::DetachLandscape();
    const int detail = TownMenuVisitTest::WaterDetail();
    if (detail > 0) TownMenuVisitTest::SetWaterDetail(1);
    return detail;
}
void TownMenuRestoreLandscape(int waterDetail) {
    TownMenuVisitTest::SetWaterDetail(waterDetail);
    TownMenuVisitTest::AttachLandscape();
}
void TownMenuRunStatusMenu() { TownMenuVisitTest::RecordStatusVisit(); }
void TownMenuReleaseSound(Sound2D** handle) { if (handle) *handle = nullptr; }

void VisitMerchant(int cityIndex) {
    (void)cityIndex;
    TownMenuVisitTest::RecordMerchantVisit();
}
void VisitShipwright(int cityIndex) {
    (void)cityIndex;
    TownMenuVisitTest::RecordShipwrightVisit();
}
bool DivideLoot() { return false; }

int AddLogEvent(char, int, int, int) { return 0; }
int GetCrewHappiness() { return TownMenuVisitTest::CrewHappiness(); }
int GetAgeLevel() { return 1; }
eCityRank GetCityRank(int) { return CL_Colony; }
void SetGoodPrices(int cityIndex) { (void)cityIndex; }
int GetCityNearShip(int shipIndex) { return shipIndex + 17; }
bool HasHavenCaptainGrudge(int cityIndex) { (void)cityIndex; return false; }
void UpdateCrewAndCargoAllocation(int gatherFleet, int updateCargo) {
    (void)gatherFleet;
    (void)updateCargo;
    TownMenuVisitTest::RecordAllocation(g_player.crew);
}
void PassTime(int ticks) { (void)ticks; }
void UpdateTownListener() {}
void VisitTavern(int cityIndex) { (void)cityIndex; TownMenuVisitTest::RecordTavernVisit(); }
void SpeakToLeader(int cityIndex) { (void)cityIndex; TownMenuVisitTest::RecordLeaderVisit(); }
PadTownMenuScope::PadTownMenuScope() {}
PadTownMenuScope::~PadTownMenuScope() {}
bool IsLastInputGamepad() { return false; }
int ApproachTown(int cityIndex) { (void)cityIndex; return 1; }
