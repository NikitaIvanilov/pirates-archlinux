#include "game/SaveGame.h"

#include <string.h>

#include "core/AssetIndex.h"
#include "core/FileStream.h"
#include "core/Remarks.h"
#include "core/String.h"
#include "core/TextFormat.h"
#include "core/TextWrap.h"
#include "game/Challenge.h"
#include "game/CityQueries.h"
#include "game/GameGlobals.h"
#include "game/GameState.h"
#ifdef PIRATES_MODERN
#include "game/P64XSaveExtension.h"
#include "game/Utf8Names.h"
#endif
#include "game/ShipSpawn.h"
#include "platform/MovieAndGamepad.h"
#include "quest/Missions.h"
#include "ui/MapScreen.h"
#include "ui/MessageBox.h"
#include "ui/StatusScreen.h"

enum {
    SAVE_STREAM_BUFFER_SIZE = 0x8000,
    SAVE_MAX_DESCRIPTION_LENGTH = 4095,
    SAVE_OLD_EVENT_LOG_ENTRIES = 256,
    SAVE_CHAMPION_RECORD_SIZE = 44,
    SAVE_DEFAULT_ERA_START_YEAR = 1660,
    // A map cell (200, 200) whose distance from land is never 0 once that map is built; 0 there means it is not.
    SAVE_COAST_MAP_PROBE_CELL = 200 * MAP_HEIGHT + 200,
};

static bool LoadOrSaveData(void* data, unsigned long size) {
    unsigned long done;
    if (g_bLoadingSave) {
        done = g_stream.Read(data, size);
    } else {
        done = g_stream.Write(data, size);
    }
    return done == size;
}

#ifdef PIRATES_MODERN
// Saves stay loadable by the original game. What it does not know goes in an extension after its data, which it
// never reads and drops when it saves (the file is created anew); its own fields get the nearest value it can hold.

// The city table as the original holds it: its population is a byte.
struct SavedCityStats {
    int xPosLo;
    int yPosLo;
    eCityFlags flags;
    char nation;
    unsigned char populationLevel;
    char garrisonLevel;
    char unused0F;
    int treasure;
    int wealthLevel;
    eCityType type;
    int eras;
};
static_assert(sizeof(SavedCityStats) == 32, "the original's CityStats");

static bool LoadOrSaveCityStats() {
    SavedCityStats saved[CITY_COUNT];
    if (!g_bLoadingSave) {
        for (int i = 0; i < CITY_COUNT; ++i) {
            const CityStats& stats = g_cityStats[i];
            SavedCityStats& out = saved[i];
            out.xPosLo = stats.xPosLo;
            out.yPosLo = stats.yPosLo;
            out.flags = stats.flags;
            out.nation = stats.nation;
            out.populationLevel = (unsigned char)(stats.populationLevel > CITY_BYTE_POPULATION_MAX
                                                      ? CITY_BYTE_POPULATION_MAX
                                                      : stats.populationLevel);
            out.garrisonLevel = stats.garrisonLevel;
            out.unused0F = stats.unused0F;
            out.treasure = stats.treasure;
            out.wealthLevel = stats.wealthLevel;
            out.type = stats.type;
            out.eras = stats.eras;
        }
    }
    bool ok = LoadOrSaveData(saved, sizeof(saved));
    if (g_bLoadingSave) {
        for (int i = 0; i < CITY_COUNT; ++i) {
            const SavedCityStats& in = saved[i];
            CityStats& stats = g_cityStats[i];
            stats.xPosLo = in.xPosLo;
            stats.yPosLo = in.yPosLo;
            stats.flags = in.flags;
            stats.nation = in.nation;
            stats.populationLevel = in.populationLevel;
            stats.garrisonLevel = in.garrisonLevel;
            stats.unused0F = in.unused0F;
            stats.treasure = in.treasure;
            stats.wealthLevel = in.wealthLevel;
            stats.type = in.type;
            stats.eras = in.eras;
        }
    }
    return ok;
}

// P64X uses the original legacy chunks plus an optional, bounded tag-4 UTF-8 name payload.
// FileStream remains the owner of the file cursor; this adapter exposes only the operations the parser needs.
class SaveGameP64XStream final : public P64XSaveExtension::Stream {
public:
    std::size_t Read(void* destination, std::size_t size) override {
        return g_stream.Read(destination, static_cast<DWORD>(size));
    }
    std::size_t Write(const void* source, std::size_t size) override {
        return g_stream.Write(source, static_cast<DWORD>(size));
    }
    std::uint64_t Position() override {
        return g_stream.Seek(0, FILE_CURRENT);
    }
    std::uint64_t Length() override {
        return g_stream.GetLength();
    }
};

static void LoadLegacySaveChunk(
    std::uint32_t tag,
    P64XSaveExtension::ChunkInput& chunk,
    void*) {
    if (tag == P64XSaveExtension::TAG_CITY_POPULATION &&
        chunk.Size() == sizeof(unsigned short) * CITY_COUNT) {
        unsigned short population[CITY_COUNT];
        if (!chunk.Read(population, sizeof(population))) return;

        // A level is taken only where the byte agrees with it, in case something edited the byte since.
        for (int i = 0; i < CITY_COUNT; ++i) {
            int byte = population[i] > CITY_BYTE_POPULATION_MAX ? CITY_BYTE_POPULATION_MAX : population[i];
            if (g_cityStats[i].populationLevel == byte) {
                g_cityStats[i].populationLevel = population[i];
            }
        }
        return;
    }

    if (tag == P64XSaveExtension::TAG_IRON_MAN &&
        chunk.Size() == sizeof(g_ironManSaveName)) {
        char saveName[sizeof(g_ironManSaveName)] = {};
        if (!chunk.Read(saveName, sizeof(saveName))) return;
        memcpy(g_ironManSaveName, saveName, sizeof(saveName));
        g_ironManSaveName[sizeof(g_ironManSaveName) - 1] = '\0';
        g_bIronManCareer = g_ironManSaveName[0] != '\0';
        return;
    }

    if (tag == P64XSaveExtension::TAG_IRON_MAN_FIGHT &&
        chunk.Size() == sizeof(g_ironManFight)) {
        IronManFight fight;
        if (!chunk.Read(&fight, sizeof(fight))) return;
        if (fight.kind > IMF_None && fight.kind <= IMF_Prison && fight.scenes >= 0
            && fight.scenes <= IRON_MAN_MAX_SCENES) {
            g_ironManFight = fight;
        }
    }
}

#ifdef PIRATES_MODERN
static bool PrepareUtf8NamesForSave() {
    if (!EnsureUtf8NamesInitialized()) {
        OutputRemarkToDebugger(
            "Refusing to save because UTF-8 names could not be initialized from legacy data.", 1);
        return false;
    }
    if (!ReconcileUtf8NamesWithLegacy()) {
        OutputRemarkToDebugger(
            "Refusing to save because legacy name changes could not be reconciled with UTF-8 names.", 1);
        return false;
    }
    return true;
}
#endif

static bool LoadOrSaveExtension() {
    if (!g_bLoadingSave) {
        if (!PrepareUtf8NamesForSave()) return false;

        unsigned short population[CITY_COUNT];
        for (int i = 0; i < CITY_COUNT; ++i) {
            population[i] = g_cityStats[i].populationLevel;
        }

        SaveGameP64XStream stream;
        const bool written = P64XSaveExtension::Write(
            stream,
            population,
            sizeof(population),
            g_bIronManCareer,
            g_ironManSaveName,
            sizeof(g_ironManSaveName),
            &g_ironManFight,
            sizeof(g_ironManFight),
            &GetUtf8Names());
        if (!written) {
            OutputRemarkToDebugger(
                "Failed to write the complete P64X extension, including UTF-8 names; save is incomplete.", 1);
        }
        return written;
    }

    // The core and player-name description have now been restored. Start with an explicit CP1251
    // interpretation of their legacy bytes; a valid tag 4 replaces the complete set at END.
    ResetUtf8NamesFromLegacy();

    g_bIronManCareer = false;
    g_ironManSaveName[0] = '\0';
    memset(&g_ironManFight, 0, sizeof(g_ironManFight));
    g_bIronManResolving = false;

    SaveGameP64XStream stream;
    Utf8NamesCodec::Names names;
    bool hasUtf8Names = false;
    const P64XSaveExtension::ReadResult extensionResult = P64XSaveExtension::Read(
        stream,
        LoadLegacySaveChunk,
        NULL,
        names,
        hasUtf8Names);
    if (hasUtf8Names) {
        SetUtf8Names(names);
    } else if (extensionResult == P64XSaveExtension::ReadResult::Utf8NamesRejected) {
        OutputRemarkToDebugger(
            "Ignoring invalid P64X UTF-8 names chunk; using the legacy name fields.", 1);
    } else if (extensionResult == P64XSaveExtension::ReadResult::Invalid) {
        OutputRemarkToDebugger(
            "Ignoring damaged P64X extension; the legacy save core remains loaded.", 1);
    }

    // P64X is optional: a missing, malformed, or unsupported extension never invalidates the legacy core.
    return true;
}

bool PatchIronManFightInSave() {
    if (!g_bIronManCareer) {
        return false;
    }
    // The fight chunk's bytes end where the end chunk's tag and size begin.
    String path = GetSaveFilePath(g_ironManSaveName);
    HANDLE file = CreateFileA(path.m_chars, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER offset;
    offset.QuadPart = -(LONGLONG)(sizeof(g_ironManFight) + 8);
    DWORD written = 0;
    bool ok = SetFilePointerEx(file, offset, NULL, FILE_END)
              && WriteFile(file, &g_ironManFight, sizeof(g_ironManFight), &written, NULL)
              && written == sizeof(g_ironManFight);
    CloseHandle(file);
    return ok;
}
#endif

void ResetPlayer(bool bResetMissions, eResetPlayer resetType) {
    if (bResetMissions) {
        for (int i = 0; i < (int)(sizeof(g_missions) / sizeof(g_missions[0])); ++i) {
            if (g_missions[i].basicType > 0) {
                HandleMissionOutcome(i, MS_Canceled);
            }
        }
        memset(g_missions, 0xff, sizeof(g_missions));
        memset(g_deliveryMissions, 0xff, sizeof(g_deliveryMissions));
        if (resetType == RST_LoseEverything) {
            memset(g_villainQuests, 0, sizeof(g_villainQuests));
        }
    }
    g_player.monthsAtSea = 0;
    g_player.weariness = 0;
    g_player.crew = 40;
    g_player.stock[GT_Cannons] = 8;
    g_player.stock[GT_Gold] = g_difficulty != 0 ? 100 : 1000;
    g_player.stock[GT_Food] = 20;
    g_player.stock[GT_Sugar] = 0;
    g_player.stock[GT_Spice] = 0;
    g_player.stock[GT_Goods] = 0;
    g_player.stock[GT_Luxuries] = 0;
    g_ships[0].hullDamage = 0;
    g_ships[0].sailDamage = 0;
    if (resetType == RST_LoseEverything) {
        memset(g_player.specialItems, 0, sizeof(g_player.specialItems));
        g_ships[0].type = ST_Sloop;
        g_ships[0].flags = SF_Persistent | SF_InView;
        g_ships[0].upgrades = SU_ChainShot | SU_GrapeShot;
        g_ships[0].crewCount = (short)g_player.crew;
        g_ships[0].cannon = (short)g_player.stock[GT_Cannons];
        g_ships[0].maneuverability = 4;
        g_ships[0].sailDamage = 0;
        g_ships[0].hullDamage = 0;
        g_player.nShips = 1;
    } else {
        g_player.stock[GT_Cannons] = g_shipTypes[g_ships[0].type].maxCannons;
    }
    if (resetType != RST_KeepAllShips) {
        for (int i = 1; i < FLEET_SIZE; ++i) {
            g_ships[i].type = ST_None;
        }
    }
    if (resetType == RST_KeepFlagship) {
        g_player.nShips = 1;
    }
    for (int nation = NAT_Spanish; nation <= NAT_Pirate; ++nation) {
        if (g_player.favorWithNations[nation] < 0) {
            g_player.favorWithNations[nation] /= 2;
        }
    }
    for (int i = 0; i < MAJOR_CITY_COUNT; ++i) {
        g_cities[i].angerAtPlayer = 0;
        g_cities[i].playerFavor /= 2;
        g_cityStats[i].flags = g_cityStats[i].flags & ~CF_PlayerInstalledGovernor;
    }
    g_gameFlags &= ~GF_CrewComplained;
}

// Each string as its length and characters, then the record's gender and plural words.
bool LoadOrSaveStrings(NameRecord* strings, int count) {
    String buffer;
    bool ok = true;
    if (!g_bLoadingSave) {
        for (int i = 0; i < count; ++i) {
            int length = strings[i].text.Length();
            ok &= g_stream.Write(&length, 4) == 4;
            if (length != 0) {
                ok &= g_stream.Write(strings[i].text.m_chars, length) == length;
            }
            int gender = strings[i].gender;
            unsigned long written0 = g_stream.Write(&gender, 4);
            int plural = strings[i].plural;
            unsigned long written4 = g_stream.Write(&plural, 4);
            ok &= (written0 == 4) & (written4 == 4);
        }
    } else {
        for (int i = 0; i < count; ++i) {
            int length;
            ok &= g_stream.Read(&length, 4) == 4;
            if (length == 0) {
                buffer.Clear();
            } else {
                ok &= g_stream.Read(buffer.GetBuffer(length), length) == length;
                buffer.ReleaseBuffer(length);
            }
            strings[i].text = buffer.m_chars;
            int gender;
            unsigned long read0 = g_stream.Read(&gender, 4);
            strings[i].gender = gender;
            int plural;
            unsigned long read4 = g_stream.Read(&plural, 4);
            strings[i].plural = plural;
            ok &= (read0 == 4) & (read4 == 4);
        }
    }
    return ok;
}

bool LoadOrSaveGameCore(int mode) {
    g_bLoadingSave = mode > 0 ? 1 : (mode < 0 ? -1 : 0);
    double inputLogTime = g_currentScaledInputLogTimeSecs;
    bool ok = LoadOrSaveData(&g_difficulty, sizeof(g_difficulty));
    ok &= LoadOrSaveData(&g_lastCityVisited, sizeof(g_lastCityVisited));
    ok &= LoadOrSaveStrings(g_cityNames, CITY_COUNT);
    ok &= LoadOrSaveData(&g_sailingFrameCount, sizeof(g_sailingFrameCount));
    ok &= LoadOrSaveData(&g_elapsedGameTicks, sizeof(g_elapsedGameTicks));
    ok &= LoadOrSaveData(&g_gameFlags, sizeof(g_gameFlags));
    if (mode == SV_LoadOld) {
        ok &= LoadOrSaveData(&g_oldPlayer, sizeof(g_oldPlayer));
    } else {
        ok &= LoadOrSaveData(&g_player, sizeof(g_player));
    }
    ok &= LoadOrSaveData(g_ships, sizeof(g_ships));
#ifdef PIRATES_MODERN
    ok &= LoadOrSaveCityStats();
#else
    ok &= LoadOrSaveData(g_cityStats, sizeof(g_cityStats));
#endif
    ok &= LoadOrSaveData(g_cities, sizeof(g_cities));
    if (mode == SV_LoadOld) {
        ok &= LoadOrSaveData(g_eventLog, SAVE_OLD_EVENT_LOG_ENTRIES * sizeof(g_eventLog[0]));
    } else {
        ok &= LoadOrSaveData(g_eventLog, sizeof(g_eventLog));
    }
    ok &= LoadOrSaveData(g_cityLastShipTicks, sizeof(g_cityLastShipTicks));
    ok &= LoadOrSaveData(g_warPeace, sizeof(g_warPeace));
    ok &= LoadOrSaveData(&g_elapsedGameTicks, sizeof(g_elapsedGameTicks));
    ok &= LoadOrSaveData(g_missions, sizeof(g_missions));
    ok &= LoadOrSaveData(g_deliveryMissions, sizeof(g_deliveryMissions));
    ok &= LoadOrSaveData(&g_logEventCount, sizeof(g_logEventCount));
    ok &= LoadOrSaveData(g_heightMap, sizeof(g_heightMap));
    ok &= LoadOrSaveData(g_featureMap, sizeof(g_featureMap));
    ok &= LoadOrSaveData(g_mapQuests, sizeof(g_mapQuests));
    ok &= LoadOrSaveData(g_mapFlags, sizeof(g_mapFlags));
    ok &= LoadOrSaveData(g_oldEventLog, sizeof(g_oldEventLog));
    ok &= LoadOrSaveData(&g_treasureShipCity, sizeof(g_treasureShipCity));
    ok &= LoadOrSaveData(&g_treasureShipCityIndex, sizeof(g_treasureShipCityIndex));
    ok &= LoadOrSaveData(g_topPirates, sizeof(g_topPirates));
    ok &= LoadOrSaveData(g_villainQuests, sizeof(g_villainQuests));
    ok &= LoadOrSaveData(&g_hintFlags, sizeof(g_hintFlags));
    ok &= LoadOrSaveData(&g_unusedSavedValue, sizeof(g_unusedSavedValue));
    ok &= LoadOrSaveData(&g_eraStartYear, sizeof(g_eraStartYear));
    ok &= LoadOrSaveData(g_cityLocations, sizeof(g_cityLocations));
    ok &= LoadOrSaveData(g_landCountMap, sizeof(g_landCountMap));
    ok &= LoadOrSaveData(&g_landingParty, sizeof(g_landingParty));
    ok &= LoadOrSaveData(&inputLogTime, sizeof(inputLogTime));
    if (g_bLoadingSave) {
#ifdef PIRATES_MODERN
        // The clock goes on from this session's time: carried on from the save it grew over a whole career, and the
        // engine is given it in single precision (whose steps reached milliseconds after hours). Nothing kept in the
        // save is stamped with it; what is stamped (animations, blinks, a scene's timers) is this session's.
        ResetInputLogTime(g_currentScaledInputLogTimeSecs);
#else
        ResetInputLogTime(inputLogTime);
#endif
    }
    ok &= LoadOrSaveData(&g_inputLogTimerCounter, sizeof(g_inputLogTimerCounter));
    ok &= LoadOrSaveStrings(g_playerShipNames, FLEET_SIZE);
    ok &= LoadOrSaveData(&g_playerSkill, sizeof(g_playerSkill));
    if (g_playerSkill == -1) {
        g_playerSkill = PS_Fencing;
    }
    if (mode == SV_LoadOld) {
        memcpy(&g_player, &g_oldPlayer, sizeof(g_oldPlayer));
        memcpy(&g_player.allegiance, g_oldPlayer.allegianceOn, sizeof(g_oldPlayer.allegianceOn));
        for (int nation = 0; nation < 8; ++nation) {
            g_player.promotions[nation] &= 0xff;
        }
    }
#ifdef PIRATES_MODERN
    ok &= LoadOrSaveExtension();
#endif
    return ok;
}

String GetSaveFilePath(const char* saveName) {
    String path;
    path = saveName;
    if (path.Find(':') < 0 && path.Find('\\') < 0 && path.Find('/') < 0 && path.Find('.') < 0) {
        path = GetUserGameDirectory();
        path += saveName;
        path += ".pirates_savegame";
    }
    return path;
}

bool CopySavedGame(char* srcSaveName, char* destSaveName, bool bShowFeedbackMessage) {
    WaitCursor waitCursor;
    String destPath;
    String srcPath;
    srcPath = GetSaveFilePath(srcSaveName);
    destPath = GetSaveFilePath(destSaveName);
    bool ok = CopyAssetFile(srcPath.m_chars, destPath.m_chars, true) == 0;
    if (bShowFeedbackMessage) {
        g_textFormatter.SetText(ok ? "Game saved." : "ERROR saving game.");
        ShowTransientPopupMessage();
    }
    return ok;
}

// The file: a header (description, the player's position, SAVE_FORMAT_MARKER) that the load menu reads alone, then
// the game state (LoadOrSaveGameCore).
bool SaveGame(char* saveName, const char* confirmOverwriteGraphic, bool bShowFeedbackMessage) {
    WaitCursor waitCursor;
    String description;
    String path;
    path = GetSaveFilePath(saveName);
    if (confirmOverwriteGraphic != NULL && DoesPathExist(path.m_chars)) {
        g_textFormatter.SetText("Are you sure you want to overwrite this game?\n Yes\n No\n");
        WordWrap(32, 0);
        g_clickRegionCount = 0;
        if (ShowMessageBox(g_hudWidth / 4, g_hudHeight / 4 + 1, confirmOverwriteGraphic, 0, -1, NULL,
                                  NULL, -1, 0, 0) != 0) {
            return false;
        }
    }
#ifdef PIRATES_MODERN
    // Validate before opening with FM_Write: a failed UTF-8 name conversion must not truncate an old save.
    if (!PrepareUtf8NamesForSave()) {
        if (bShowFeedbackMessage) {
            g_textFormatter.SetText("ERROR saving game: UTF-8 names could not be preserved.");
            ShowTransientPopupMessage();
        }
        return false;
    }
#endif
    bool ok = g_stream.Open(path.m_chars, FM_Write, FF_None, SAVE_STREAM_BUFFER_SIZE) == 0;
    g_textFormatter.SetText("@PCNAME|", g_playerName);
    int city = GetClosestCity(g_playerXPosLo, g_playerYPosLo, ALL_NATIONS, ANY_DISTANCE, CF_Invisible);
    g_textFormatter.AppendText("(@DIFFICULTY)|", g_difficulty);
    if (g_cityStats[city].xPosLo == g_playerXPosLo && g_cityStats[city].yPosLo == g_playerYPosLo) {
        g_textFormatter.AppendText("in @CITYNAME|", g_cityNames[city]);
    } else {
        g_textFormatter.AppendText("near @CITYNAME|", g_cityNames[city]);
    }
    g_textFormatter.AppendText("@NUM @MONTH, @NUM", GetDayOfMonth(g_elapsedGameTicks),
                    g_elapsedGameTicks / TICKS_PER_MONTH % 12,
                    g_elapsedGameTicks / 12 / TICKS_PER_MONTH + g_eraStartYear);
    description = g_strBuffer;
    int length = description.Length();
    if (length < 0) {
        length = 0;
    } else if (length > SAVE_MAX_DESCRIPTION_LENGTH) {
        length = SAVE_MAX_DESCRIPTION_LENGTH;
    }
    ok &= g_stream.Write(&length, 4) == 4;
    if (length > 0) {
        ok &= g_stream.Write(description.m_chars, length) == length;
    }
    ok &= g_stream.Write(&g_playerXPosLo, 4) == 4;
    ok &= g_stream.Write(&g_playerYPosLo, 4) == 4;
    int marker = SAVE_FORMAT_MARKER;
    ok &= g_stream.Write(&marker, 4) == 4;
    g_bLoadingSave = 0;
    ok &= LoadOrSaveGameCore(SV_Save);
    ok &= g_stream.Close() == 0;
    if (bShowFeedbackMessage) {
        g_textFormatter.SetText(ok ? "Game saved." : "ERROR saving game.");
        ShowTransientPopupMessage();
    }
    return ok;
}

// With bHeaderOnly, reads the description into g_strBuffer and the position, and leaves the game alone. A full load
// returns true even when it failed; only the message says so.
bool LoadSavedGame(int* pXPosLo, char* saveName, int bHeaderOnly, bool bShowFeedbackMessage, int* pYPosLo) {
    WaitCursor waitCursor;
    strcpy(g_strBuffer, GetSaveFilePath(saveName).m_chars);
    if (DoesPathExist(g_strBuffer)
        && g_stream.Open(g_strBuffer, FM_Read, FF_None, SAVE_STREAM_BUFFER_SIZE) == 0) {
        int length;
        bool ok = g_stream.Read(&length, 4) == 4;
        if (length < 0) {
            length = 0;
        } else if (length > SAVE_MAX_DESCRIPTION_LENGTH) {
            length = SAVE_MAX_DESCRIPTION_LENGTH;
        }
        g_strBuffer[0] = '\0';
        if (length > 0) {
            ok &= g_stream.Read(g_strBuffer, length) == length;
            g_strBuffer[length] = '\0';
        }
        int xPosLo;
        int yPosLo;
        ok &= g_stream.Read(&xPosLo, 4) == 4;
        ok &= g_stream.Read(&yPosLo, 4) == 4;
        if (pXPosLo != NULL) {
            *pXPosLo = xPosLo;
        }
        if (pYPosLo != NULL) {
            *pYPosLo = yPosLo;
        }
        if (bHeaderOnly) {
            bool closed = g_stream.Close() == 0;
            return closed & ok;
        }
        String description;
        description = g_strBuffer;
        int index = 0;
        g_playerName.text = description.Tokenize(&index, '|').m_chars;
        g_bLoadingSave = 1;
        ok &= g_stream.Read(&g_difficulty, 4) == 4;
        int mode = SV_Load;
        if (g_difficulty != SAVE_FORMAT_MARKER) {
            mode = SV_LoadOld;
        }
        ok &= LoadOrSaveGameCore(mode);
        ok &= g_stream.Close() == 0;
        if (g_eraStartYear == 0) {
            g_eraStartYear = SAVE_DEFAULT_ERA_START_YEAR;
        }
        if (g_distFromLandMap[SAVE_COAST_MAP_PROBE_CELL] == 0) {
            InitializeMinDistFromCoastMap();
        }
        if (bShowFeedbackMessage) {
            g_textFormatter.SetText(ok ? "Game loaded." : "ERROR loading game.");
            ShowTransientPopupMessage();
        }
        return true;
    }
    g_textFormatter.SetText("Empty");
    return false;
}

// A format word (written 0, ignored on load), the newest entry's index, the records, then the names.
void LoadOrSaveChampions(int* pNewestIndex, void* records, NameRecord* names, int count) {
    int format = 0;
    LoadOrSaveData(&format, sizeof(format));
    LoadOrSaveData(pNewestIndex, sizeof(*pNewestIndex));
    char* record = (char*)records;
    for (int i = 0; i < count; ++i) {
        LoadOrSaveData(record, SAVE_CHAMPION_RECORD_SIZE);
        record += SAVE_CHAMPION_RECORD_SIZE;
    }
    for (int i = 0; i < count; ++i) {
        LoadOrSaveStrings(names, count);
    }
}

// A missing file is not an error: the table stays as it is.
bool LoadChampions(const char* fileName, int* pNewestIndex, void* records, NameRecord* names, int count) {
    String path;
    path = GetUserGameDirectory();
    path += fileName;
    if (DoesPathExist(path.m_chars)) {
        if (g_stream.Open(path.m_chars, FM_Read, FF_None, SAVE_STREAM_BUFFER_SIZE) != 0) {
            return false;
        }
        g_bLoadingSave = 1;
        LoadOrSaveChampions(pNewestIndex, records, names, count);
        g_stream.Close();
    }
    return true;
}

bool SaveChampions(const char* fileName, int newestIndex, void* records, NameRecord* names, int count) {
    String path;
    path = GetUserGameDirectory();
    path += fileName;
    if (g_stream.Open(path.m_chars, FM_Write, FF_None, SAVE_STREAM_BUFFER_SIZE) != 0) {
        return false;
    }
    g_bLoadingSave = 0;
    LoadOrSaveChampions(&newestIndex, records, names, count);
    g_stream.Close();
    return true;
}
