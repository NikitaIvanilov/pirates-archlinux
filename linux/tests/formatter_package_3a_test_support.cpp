#include "formatter_package_3a_test_support.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <deque>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "audio/GameAudio.h"
#include "core/AssetIndex.h"
#include "core/StringTable.h"
#include "core/TextFormat.h"
#include "core/Utf8.h"
#include "core/Utf8FormatName.h"
#include "core/Utf8Text.h"
#include "game/GameGlobals.h"
#include "game/GameState.h"
#include "game/Utf8Names.h"
#include "input/Input.h"
#include "platform/Gamepad.h"
#include "render/FrameRender.h"
#include "render/HudDraw.h"
#include "render/InterfaceTexture.h"
#include "render/SceneModel.h"
#include "render/HudPanel.h"
#include "render/Widescreen.h"
#include "town/TradeScreen.h"
#include "utf8_name_lifecycle_support.h"
#include "ui/FFont.h"
#include "ui/MessageBox.h"


namespace {
std::vector<Package3AEvent> s_events;
std::deque<int> s_input;
}

int g_package3ATestShipIndex = 0;
int g_package3ATestHitRegion = -1;

// Globals normally owned by the engine/game initialisation.
Mutex g_fileMutex;
TlsSlot g_threadSlot;
bool g_bTalkLikeAPirateDay = false;
char g_bCanadian = 0;
bool g_fixEnabled[FIX_COUNT] = {};

DWORD Thread::Wait(HANDLE handle, DWORD milliseconds) {
    return WaitForSingleObject(handle, milliseconds);
}
TlsSlot::~TlsSlot() {
    if (m_index != TLS_OUT_OF_INDEXES) TlsFree(m_index);
}

AssetIndex* MountAssetIndex(const char*, const char*) { return NULL; }
bool AssetExists(const char*) { return false; }
bool MoveUtf8PlayerShipName(int, int) { return false; }

// The headless consumer target never constructs or owns an engine model. This
// test-only key function emits SceneModel's vtable without pulling in the renderer.
SceneModel::~SceneModel() {}

// The formatter and consumers are real; these are the headless engine-state globals.
int g_interfaceWidth = 640, g_interfaceHeight = 480;
int g_hudTextSize = 100, g_hudModelCount = 0;
double g_elapsedScaledInputLogTimeMs = 0.0, g_currentScaledInputLogTimeMs = 0.0;
double g_elapsedScaledInputLogTimeSecs = 0.0;
bool g_bHudDepthReversed = false;
int g_hudDrawShiftX = 0, g_hudDrawShiftY = 0;
float g_hudDrawSubX = 0.0f, g_hudDrawSubY = 0.0f;
FFont* g_pDefaultFont = NULL;
FFont* g_pCurrentFont = NULL;
NiTArray<StringTable*>* g_openStringTables = NULL;
StringTable* g_pStringTable = NULL;
NiTStringMap<int>* g_boundKeyToGameKey = NULL;
Sound2D* g_menuHighlightSound = NULL;
Sound2D* g_menuRefusedSound = NULL;
Sound2D* g_tradeCoinSound = NULL;
int g_leaderScenePlayingAnim = 0, g_leaderScenePrevAnim = 0, g_leaderSceneQueuedAnim = 0;

short g_clickRegionY1[CLICK_REGION_MAX];
short g_clickRegionX1[CLICK_REGION_MAX];
short g_clickRegionY0[CLICK_REGION_MAX];
short g_clickRegionX0[CLICK_REGION_MAX];
short g_clickRegionIds[CLICK_REGION_MAX];
int g_cursorX = 0, g_cursorY = 0, g_clickX = 0, g_clickY = 0;
int g_clickButton = 0, g_mouseButtons = 0, g_clickShift = 0, g_clickCtrl = 0;

void Package3ARecord(const char* source, bool formatted, bool utf8Formatted, const char* text) {
    s_events.push_back({source == NULL ? "" : source, formatted, utf8Formatted, text == NULL ? "" : text});
}

void Package3AReset() {
    s_events.clear();
    s_input.clear();
    g_package3ATestHitRegion = -1;
}

const std::vector<Package3AEvent>& Package3AEvents() {
    return s_events;
}

bool Package3AHas(const char* source) {
    const Package3AEvent* event = Package3AFindLast(source);
    return event != NULL && event->formatted;
}

const Package3AEvent* Package3AFindLast(const char* source) {
    if (source == NULL) return NULL;
    for (auto it = s_events.rbegin(); it != s_events.rend(); ++it) {
        if (it->source == source) return &*it;
    }
    return NULL;
}

void Package3ASetInput(const std::vector<int>& keys) {
    s_input.assign(keys.begin(), keys.end());
}

void Package3AInitializeFormatter() {
    g_textFormatter.Reset();
    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_stringTable = new StringTable;
    g_textFormatter.m_stringTable->m_isUtf8Catalogue = true;
    g_textFormatter.m_output = g_strBuffer;
    g_textFormatter.m_outputSize = sizeof(g_strBuffer);
    g_textFormatter.m_tokenPrefix = '@';

    const auto addVariable = [](const char* name, eTextTokenKind kind,
                                const std::vector<std::string>& values, bool utf8) {
        TextVariable* variable = new TextVariable;
        variable->name = name;
        variable->kind = kind;
        variable->valuesAreUtf8 = utf8;
        for (const std::string& value : values) {
            String entry(value.c_str());
            TextVariable_AddValue(variable, &entry);
        }
        g_textFormatter.m_variables.Add(variable);
    };

    const std::vector<std::string> goods = {
        "Золото", "Провизия", "Предметы роскоши", "Товары", "Пряности", "Сахар", "Пушки"
    };
    const std::vector<std::string> traders = {"Торговец", "Добыча!", "За борт"};
    const std::vector<std::string> shipTypes = {
        "Боевое каноэ", "Шлюп", "Бригантина", "Прибрежная барка", "Флейт", "Торговое судно", "Фрегат",
        "Быстрый галеон", "Торговый галеон", "Пинас", "Военный шлюп", "Бриг", "Барк", "Большой флейт",
        "Большое торговое судно", "Большой фрегат", "Боевой галеон", "Королевский галеон", "Почтовый корабль",
        "Королевский шлюп", "Военный бриг", "Океанская барка", "Вест-индский торговец", "Ост-индский торговец",
        "Линейный корабль", "Флагманский галеон", "Галеон с сокровищами"
    };
    const std::vector<std::string> upgrades = {
        "Медная обшивка", "Хлопковые паруса", "Тройные гамаки", "Железный набор корпуса", "Цепные ядра",
        "Картечь", "Мелкозернистый порох", "Бронзовые пушки"
    };
    const std::vector<std::string> upgraded = {
        "быстрее поворачивать", "ходить под парусами быстрее", "брать на борт больше команды",
        "лучше выдерживать повреждения", "повреждать паруса противника", "наносить урон команде противника",
        "стрелять на большее расстояние", "стрелять точнее"
    };
    if (shipTypes.size() != SHIP_TYPE_COUNT) {
        throw std::runtime_error("Russian SHIPTYPE fixture count does not match the game enum");
    }

    addVariable("NUM", TTK_NUMBER, {}, false);
    addVariable("ITEM", TTK_LIST, goods, true);
    addVariable("TRADER", TTK_LIST, traders, true);
    addVariable("SHIPTYPE", TTK_LIST, shipTypes, true);
    addVariable("UPGRADE", TTK_LIST, upgrades, true);
    addVariable("UPGRADED", TTK_LIST, upgraded, true);
    addVariable("PCNAME", TTK_MALE, {}, false);
    addVariable("SHIPNAME", TTK_PERSON, {}, false);
    addVariable("GENERIC_TEST", TTK_GENERIC, {}, false);
    memset(g_strBuffer, 0, sizeof(g_strBuffer));
}

void Package3ASetPlayerNames() {
    const std::string playerName("\xC8\xE2\xE0\xED", 4); // Иван, CP1251
    const std::string shipName("\xC0\xEB\xFC\xE1\xE0\xF2\xF0\xEE\xF1", 9); // Альбатрос, CP1251
    LifecycleTest::SetRecord(g_playerName, playerName, NG_MALE, 0);
    LifecycleTest::SetRecord(g_playerShipNames[0], shipName, NG_FEMALE, 0);
    LifecycleTest::SetRecord(g_playerShipNames[1], shipName, NG_FEMALE, 0);
}

void Package3AResetGameState() {
    memset(g_ships, 0, sizeof(g_ships));
    for (int i = 0; i < SHIP_COUNT; ++i) g_ships[i].type = ST_None;
    memset(g_shipTypes, 0, sizeof(g_shipTypes));
    memset(&g_player, 0, sizeof(g_player));
    memset(g_cityStats, 0, sizeof(g_cityStats));
    memset(g_cities, 0, sizeof(g_cities));
    memset(g_topPirates, 0, sizeof(g_topPirates));
    g_player.nShips = 1;
    g_ships[0].type = ST_Sloop;
    g_shipTypes[ST_Sloop].size = 50;
    g_shipTypes[ST_Sloop].maxCargo = 200;
    g_shipTypes[ST_Sloop].maxCrew = 80;
    g_shipTypes[ST_Sloop].maxCannons = 20;
    g_cityStats[0].nation = NAT_English;
    g_cityStats[0].type = CT_EnglishCity;
    g_player.stock[GT_Gold] = 100000;
    g_player.crew = 20;
    g_bQuitting = 0;
    g_strBuffer[0] = '\0';
    g_hudTextSize = 100;
    g_hudModelCount = 0;
    g_bHudDepthReversed = false;
    g_clickRegionCount = 0;
    g_cursorX = 0;
    g_cursorY = 0;
    g_clickX = 0;
    g_clickY = 0;
    g_clickButton = 0;
    g_mouseButtons = 0;
    g_clickShift = 0;
    g_clickCtrl = 0;
    g_hudDrawShiftX = 0;
    g_hudDrawShiftY = 0;
    g_hudDrawSubX = 0.0f;
    g_hudDrawSubY = 0.0f;
    g_interfaceWidth = 640;
    g_interfaceHeight = 480;
}

void Package3AAddNameMetadataTranslation(int gender, int plural, const char* translated) {
    std::string key = "@GENERIC_TEST";
    key += gender == NG_MALE ? "__MALE" : gender == NG_FEMALE ? "__FEMALE" : "__NEUTER";
    key += plural ? "_PLURAL0" : "0";
    unsigned int hash = 0;
    for (unsigned char byte : key) hash = hash * 33 + byte;
    g_textFormatter.m_stringTable->m_utf8Translations[hash] = translated;
}

int GetRawInput(const char*) {
    if (s_input.empty()) return VK_ESCAPE;
    int key = s_input.front();
    s_input.pop_front();
    return key;
}

bool WasRawInputFromGamepad() { return false; }
int WithPlainPauseKey(const char*, int key) { return key; }
bool UsePadPrompts() { return false; }
bool IsLastInputGamepad() { return false; }
bool IsLastButtonInputGamepad() { return false; }
int GetInterfacePixelWidth() { return 1024; }
int GetInterfacePixelHeight() { return 768; }
int HitTestClickRegions(int, int) { return g_package3ATestHitRegion; }
void AddClickRegionSized(int id, int x, int y, int width, int height) {
    AddClickRegion(id, x, y, x + width, y + height);
}
void DrawHudPanel(int, int, int, int, int) {}

float MeasureText(FFont*, const char* text, bool firstLineOnly) {
    if (text == NULL) return 0.0f;
    const std::string value(text);
    std::size_t count = 0;
    const std::size_t newline = firstLineOnly ? value.find('\n') : std::string::npos;
    const std::string_view view(value.data(), newline == std::string::npos ? value.size() : newline);
    if (!Utf8::CountCodePoints(view, count)) count = view.size();
    return static_cast<float>(count * 8);
}

float MeasureTextHeight(const char* text, FFont*) {
    if (text == NULL || *text == '\0') return 0.0f;
    int lines = 1;
    for (const char* p = text; *p != '\0'; ++p) if (*p == '\n') ++lines;
    return static_cast<float>(lines * 14);
}

void DrawHudText(FFont*, const char*, int, int, int, unsigned int, int, int, int) {}
NiTriStrips* DrawHudQuad(NiTexture*, int, int, int, int, int, int, int, int, unsigned int, int) { return NULL; }
void DrawHudImage(const char*, int, int, int, int, int, int, int, int, unsigned int, int) {}
NiTexture* LoadInterfaceTexture(const char*, int, int, int* width, int* height) {
    if (width != NULL) *width = 0;
    if (height != NULL) *height = 0;
    return NULL;
}
SceneModel* DrawHudModel(SceneModel*, int, int, float, float) { return NULL; }
void DrawContinueButton(int, bool, int, int) {}
void RenderFrame(bool, float, const NiPoint3*) {}
void QueuePlayOrResume2D(Sound2D**, int, int, int, int, float, int) {}
void QueueStopSound2D(Sound2D**, int, float) {}
void PlayMenuSound(int) {}
