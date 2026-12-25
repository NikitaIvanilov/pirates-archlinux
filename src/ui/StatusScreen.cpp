#include "ui/StatusScreen.h"

#include <string.h>

#include "audio/AudioScripts.h"
#include "audio/GameAudio.h"
#include "core/String.h"
#include "core/TextFormat.h"
#ifdef PIRATES_MODERN
#include "core/Utf8FormatBuffer.h"
#include "core/Utf8FormatName.h"
#endif
#include "core/TextWrap.h"
#include "game/GameGlobals.h"
#include "game/GameState.h"
#include "input/Input.h"
#include "menu/PauseMenu.h"
#include "render/HudDraw.h"
#include "render/SceneModel.h"
#include "ui/FxWidgets.h"
#include "ui/MessageBox.h"
#ifdef PIRATES_MODERN
#include "ui/PadLegend.h"
#endif
#ifdef PIRATES_MODERN
#include "ui/PadLegend.h"
#endif


#ifdef PIRATES_MODERN
namespace {

template <typename... Arguments>
bool TryGroupAUtf8SetTokensToBuffer(
    const char* source, char* destination, std::size_t capacity, Arguments... arguments)
{
    return TryFormatUtf8TokensToBuffer(
        g_textFormatter, LANGUAGE_RUSSIAN, source,
        std::initializer_list<Utf8FormatArgument>{arguments...}, destination, capacity);
}

template <typename... Arguments>
bool TryGroupAUtf8AppendTokensToBuffer(
    const char* source, char* destination, std::size_t capacity, Arguments... arguments)
{
    return TryAppendUtf8TokensToBuffer(
        g_textFormatter, LANGUAGE_RUSSIAN, source,
        std::initializer_list<Utf8FormatArgument>{arguments...}, destination, capacity);
}

template <typename... Arguments>
bool TryGroupAUtf8SetTokens(const char* source, Arguments... arguments)
{
    return TryGroupAUtf8SetTokensToBuffer(
        source, g_strBuffer, sizeof(g_strBuffer), arguments...);
}

template <typename... Arguments>
bool TryGroupAUtf8SetNameTokensToBuffer(
    const char* source, const NameRecord& record,
    char* destination, std::size_t capacity, Arguments... arguments)
{
    const auto name = Utf8FormatName::TryCreate(record);
    return name.has_value() &&
        TryGroupAUtf8SetTokensToBuffer(source, destination, capacity, *name, arguments...);
}

template <typename... Arguments>
bool TryGroupAUtf8SetNameTokens(
    const char* source, const NameRecord& record, Arguments... arguments)
{
    return TryGroupAUtf8SetNameTokensToBuffer(
        source, record, g_strBuffer, sizeof(g_strBuffer), arguments...);
}

[[maybe_unused]] inline bool TryGroupAUtf8SetCharacterNameTokens(
    const char* source, char character, const NameRecord& record)
{
    const auto name = Utf8FormatName::TryCreate(record);
    return name.has_value() && TryGroupAUtf8SetTokens(
        source,
        Utf8FormatArgument::Character(static_cast<unsigned char>(character)),
        *name);
}

[[maybe_unused]] inline bool TryGroupAUtf8SetLiteralToBuffer(
    const char* source, char* destination, std::size_t capacity)
{
    return TryFormatUtf8LiteralToBuffer(
        g_textFormatter, LANGUAGE_RUSSIAN, source, destination, capacity);
}

[[maybe_unused]] inline bool TryGroupAUtf8AppendLiteralToBuffer(
    const char* source, char* destination, std::size_t capacity)
{
    return TryAppendUtf8LiteralToBuffer(
        g_textFormatter, LANGUAGE_RUSSIAN, source, destination, capacity);
}

inline bool TryGroupAUtf8SetLiteral(const char* source)
{
    return TryGroupAUtf8SetLiteralToBuffer(
        source, g_strBuffer, sizeof(g_strBuffer));
}

}  // namespace
#endif  // PIRATES_MODERN

// Special items listed at once; with more, the page gets a scrollbar.
static const int s_statusVisibleItems = 5;
static const int s_statusStartingAge = 18;
// @ERAS takes the era as (start year - 1600) / 20.
static const int s_statusEraYearOrigin = 1600;
static const int s_statusYearsPerEra = 20;
// Food lasts (stock * 10 + loose tenths) / ((crew + 1) / 2) months, (crew + 1) / 3 eating with a cooper aboard;
// this many with no one eating.
static const int s_statusMonthsWithoutEaters = 12;
static const int s_statusDescriptionWidth = 350;
static const unsigned int s_statusTextColour = 0xffffffff;

// GetPauseMenuInput: a tab was clicked; and the "Menu" input map's keys (characters as they are, other keys as
// 0x100 + the virtual key).

void ShowStatusScreen()
{
    // [0][item]: the item's model, [1][item]: its second kind's; made when first shown.
    SceneModelPtr itemModels[2][SPECIAL_ITEM_COUNT];
    bool done = false;
    int itemCount = 0;
    for (int item = 0; item < SPECIAL_ITEM_COUNT; ++item) {
        itemCount += g_player.specialItems[item] != 0;
    }
    NiPointer<FxScrollbar> scroller;
    if (itemCount > s_statusVisibleItems) {
        scroller = new FxScrollbar("StatusScroller", "ScrollBarTile.tga", "ScrollBarThumb.nif", "ScrollBarUP.nif",
                                   "ScrollBarDOWN.nif", 880.0f, 428.0f, -10.0f, 360.0f, 16.0f, -1.0f, 0, true);
        FxWidgetManager* widgets = g_pPauseMenu->m_widgets;
        widgets->AddWidget(scroller);
        widgets->m_root->AttachChild(scroller, true);
        scroller->UpdateProperties();
        scroller->Update(0.0f);
        scroller->SetStepCount(itemCount - s_statusVisibleItems);
        scroller->SetStep(0);
    }

    int first = 0;
#ifdef PIRATES_MODERN
    DismissKeys dismiss;
    // The pad's legend, over the page's (menu/PauseMenu.cpp): the scrolling only when the special items take more
    // than the page.
    PadLegendScope legend(scroller ? "<DPADUP> <DPADDOWN> Scroll   <B> Resume"
                                   : "<B> Resume");
#endif
    do {
        if (g_bQuitting) {
            done = true;
        }
        DrawPauseMenuBackdrop(g_pPauseMenu, false);
        g_clickRegionCount = 0;
        if (scroller) {
            bool scrolled = false;
            if (g_zoomLevel > 0) {
                if (first < itemCount - s_statusVisibleItems) {
                    ++first;
                    scrolled = true;
                    QueuePlayOrResume2D(&g_menuHighlightSound, S2D_Generic_IFMouseOver, -1, -1, -1, -1.0f, -1);
                }
            } else if (g_zoomLevel < 0 && first != 0) {
                --first;
                scrolled = true;
                QueuePlayOrResume2D(&g_menuHighlightSound, S2D_Generic_IFMouseOver, -1, -1, -1, -1.0f, -1);
            }
            g_zoomLevel = 0;
            if (!scrolled) {
                first = scroller->GetStep();
            }
            scroller->SetStep(first);
        }

#ifdef PIRATES_MODERN
        if (!TryGroupAUtf8SetNameTokens("The Illustrious Captain @PCNAME", g_playerName))
#endif
        {
            g_textFormatter.SetText("The Illustrious Captain @PCNAME", g_playerName);
        }
        g_hudTextSize = 100;
        DrawHudText(g_fonts[MENU_FONT_HEADING], g_strBuffer, g_infoColumnX[0], g_infoRowY[1] - 30, g_hudTextSize,
                    s_statusTextColour, HUD_ALIGN_LEFT, -1, 0);
        bool utf8StatusReady = false;
#ifdef PIRATES_MODERN
        // Build the complete paragraph off-buffer so a failed fragment cannot leave a mixed-encoding prefix.
        char utf8StatusBuffer[sizeof(g_strBuffer)] = {};
        utf8StatusReady = TryGroupAUtf8SetTokensToBuffer(
            "You started your career in @ERAS as @ANATIONALITY captain. ",
            utf8StatusBuffer, sizeof(utf8StatusBuffer),
            Utf8FormatArgument::ListIndex(static_cast<std::size_t>(
                (g_eraStartYear - s_statusEraYearOrigin) / s_statusYearsPerEra)),
            Utf8FormatArgument::ListIndex(static_cast<std::size_t>(g_player.allegiance)));
        if (utf8StatusReady) {
            utf8StatusReady = TryGroupAUtf8AppendTokensToBuffer(
                "You are currently @ADIFFICULTY captain with @SPECIALSKILL. ",
                utf8StatusBuffer, sizeof(utf8StatusBuffer),
                Utf8FormatArgument::ListIndex(static_cast<std::size_t>(g_difficulty)),
                Utf8FormatArgument::ListIndex(static_cast<std::size_t>(g_playerSkill)));
        }
        if (utf8StatusReady) {
            utf8StatusReady = TryGroupAUtf8AppendTokensToBuffer(
                "You are now @NUM years old and in @HEALTH health. ",
                utf8StatusBuffer, sizeof(utf8StatusBuffer),
                Utf8FormatArgument::Number(g_elapsedYears + s_statusStartingAge),
                Utf8FormatArgument::ListIndex(static_cast<std::size_t>(GetAgeLevel())));
        }
        if (utf8StatusReady && g_player.monthsAtSea > 1) {
            utf8StatusReady = TryGroupAUtf8AppendTokensToBuffer(
                "You've been at sea for @NUM months. ",
                utf8StatusBuffer, sizeof(utf8StatusBuffer),
                Utf8FormatArgument::Number(g_player.monthsAtSea));
        }
        if (utf8StatusReady) {
            utf8StatusReady = TryGroupAUtf8AppendTokensToBuffer(
                "Your crew of @NUM is @HAPPY.",
                utf8StatusBuffer, sizeof(utf8StatusBuffer),
                Utf8FormatArgument::Number(g_player.crew),
                Utf8FormatArgument::ListIndex(static_cast<std::size_t>(GetCrewHappiness())));
        }
        if (utf8StatusReady) {
            strcpy(g_strBuffer, utf8StatusBuffer);
        }
#endif
        if (!utf8StatusReady) {
            g_textFormatter.SetText("You started your career in @ERAS as @ANATIONALITY captain. ",
                                    (g_eraStartYear - s_statusEraYearOrigin) / s_statusYearsPerEra,
                                    g_player.allegiance);
            g_textFormatter.AppendText("You are currently @ADIFFICULTY captain with @SPECIALSKILL. ",
                                       g_difficulty, g_playerSkill);
            g_textFormatter.AppendText("You are now @NUM years old and in @HEALTH health. ",
                                       g_elapsedYears + s_statusStartingAge, GetAgeLevel());
            if (g_player.monthsAtSea > 1) {
                g_textFormatter.AppendText("You've been at sea for @NUM months. ", g_player.monthsAtSea);
            }
            g_textFormatter.AppendText("Your crew of @NUM is @HAPPY.", g_player.crew, GetCrewHappiness());
        }
        WordWrap(100, 0);
        DrawHudText(NULL, g_strBuffer, g_infoColumnX[0], g_infoRowY[1], 67, s_statusTextColour, HUD_ALIGN_LEFT, -1,
                    0);

        int x = g_infoColumnX[0];
        int y = g_infoRowY[2];
#ifdef PIRATES_MODERN
        if (!TryGroupAUtf8SetLiteral("Fleet stores"))
#endif
        {
            g_textFormatter.SetText("Fleet stores");
        }
        g_hudTextSize = 80;
        DrawHudText(NULL, g_strBuffer, x, y - 2, g_hudTextSize, s_statusTextColour, HUD_ALIGN_LEFT, -1, 0);
        y += 29;
        for (int good = 0; good < GOOD_TYPE_COUNT; ++good) {
#ifdef PIRATES_MODERN
            if (!TryGroupAUtf8SetTokens("@ITEM: @NUM", Utf8FormatArgument::ListIndex(static_cast<std::size_t>(good)), Utf8FormatArgument::Number(g_player.stock[good])))
#endif
            {
                g_textFormatter.SetText("@ITEM: @NUM", good, g_player.stock[good]);
            }
            g_hudTextSize = 80;
            DrawHudText(NULL, g_strBuffer, x + 64, y, g_hudTextSize, s_statusTextColour, HUD_ALIGN_LEFT, -1,
                        0);
            DrawHudModel(&g_goodIcons[good], 89, y + 9, 48.0f, 0.0f);
            if (good == GT_Food) {
                int eaters = (g_player.crew + 1) / (((g_player.specialists & SP_Cooper) | 8) >> 2);
                int months = eaters != 0 ? (g_nFoodTenthTonsExtra + g_player.stock[GT_Food] * 10) / eaters
                                         : s_statusMonthsWithoutEaters;
#ifdef PIRATES_MODERN
                if (!TryGroupAUtf8SetTokens("(@NUM months)", Utf8FormatArgument::Number(months)))
#endif
                {
                    g_textFormatter.SetText("(@NUM months)", months);
                }
                g_hudTextSize = 50;
                DrawHudText(NULL, g_strBuffer, x + 64, y + 16, g_hudTextSize, s_statusTextColour,
                            HUD_ALIGN_LEFT, -1, 0);
            }
            y += 32;
            if (good == GT_Gold) {
                y += 4;
            }
        }

        x = g_infoColumnX[1];
        y = g_infoRowY[2];
        WordWrap(40, 0);
#ifdef PIRATES_MODERN
        if (!TryGroupAUtf8SetLiteral("Special items"))
#endif
        {
            g_textFormatter.SetText("Special items");
        }
        g_hudTextSize = 80;
        DrawHudText(NULL, g_strBuffer, x + 12, y - 2, g_hudTextSize, s_statusTextColour, HUD_ALIGN_LEFT, -1,
                    0);
        y += 29;
        // An item counts once for each kind the player has (1: the first, 2 and up: the second); the first `first`
        // of those are scrolled away.
        int shown = 0;
        int listed = 0;
        for (int item = 0; item < SPECIAL_ITEM_COUNT; ++item) {
            if (shown >= s_statusVisibleItems || shown >= itemCount) {
                continue;
            }
            if (g_player.specialItems[item] == 1 && listed++ >= first) {
#ifdef PIRATES_MODERN
                if (!TryGroupAUtf8SetTokens("@PROP1", Utf8FormatArgument::ListIndex(static_cast<std::size_t>(item))))
#endif
                {
                    g_textFormatter.SetText("@PROP1", item);
                }
                g_hudTextSize = 80;
                DrawHudText(NULL, g_strBuffer, x + 70, y, g_hudTextSize, s_statusTextColour,
                            HUD_ALIGN_LEFT, -1, 0);
                y += 17;
#ifdef PIRATES_MODERN
                if (!TryGroupAUtf8SetTokens("@PROP3", Utf8FormatArgument::ListIndex(static_cast<std::size_t>(item))))
#endif
                {
                    g_textFormatter.SetText("@PROP3", item);
                }
                g_hudTextSize = 50;
                DrawHudText(NULL, g_strBuffer, x + 70, y, g_hudTextSize, s_statusTextColour,
                            HUD_ALIGN_WRAP | HUD_ALIGN_LEFT, s_statusDescriptionWidth, 0);
                itemModels[0][item] = CreateSpecialItemModel(item);
                DrawSceneModelScaled(itemModels[0][item], x + 45, y + 1, 17.0f);
                y += 29;
                ++shown;
            }
            if (g_player.specialItems[item] >= 2 && listed++ >= first && shown < s_statusVisibleItems) {
#ifdef PIRATES_MODERN
                if (!TryGroupAUtf8SetTokens("@PROP2.\n ", Utf8FormatArgument::ListIndex(static_cast<std::size_t>(item))))
#endif
                {
                    g_textFormatter.SetText("@PROP2.\n ", item);
                }
                String name(g_strBuffer);
                name.TrimEnd(".\n ");
                g_hudTextSize = 80;
                DrawHudText(NULL, name.m_chars, x + 70, y, g_hudTextSize, s_statusTextColour,
                            HUD_ALIGN_LEFT, -1, 0);
                y += 17;
#ifdef PIRATES_MODERN
                if (!TryGroupAUtf8SetTokens("@PROP3", Utf8FormatArgument::ListIndex(static_cast<std::size_t>(item))))
#endif
                {
                    g_textFormatter.SetText("@PROP3", item);
                }
                g_hudTextSize = 50;
                DrawHudText(NULL, g_strBuffer, x + 70, y, g_hudTextSize, s_statusTextColour,
                            HUD_ALIGN_WRAP | HUD_ALIGN_LEFT, s_statusDescriptionWidth, 0);
                itemModels[0][item] = CreateSpecialItemModel(item);
                DrawSceneModelScaled(itemModels[0][item], x + 18, y + 5, 12.0f);
                itemModels[1][item] = CreateSpecialItemModel(item + SPECIAL_ITEM_COUNT);
                DrawSceneModelScaled(itemModels[1][item], x + 45, y + 1, 20.0f);
                y += 29;
                ++shown;
            }
        }
        if (shown == 0) {
#ifdef PIRATES_MODERN
            if (!TryGroupAUtf8SetLiteral("none"))
#endif
            {
                g_textFormatter.SetText("none");
            }
            g_hudTextSize = 80;
            DrawHudText(NULL, g_strBuffer, x + 62, y, g_hudTextSize, s_statusTextColour, HUD_ALIGN_LEFT, -1,
                        0);
        }

        int input = GetPauseMenuInput(g_pPauseMenu, false);
#ifdef PIRATES_MODERN
        // Enter (the message boxes' keys) leaves too; the original takes Escape, Space and the tabs.
        if (dismiss.Accepts(input)) {
            input = MI_Escape;
        }
#endif
        if (input == MI_PageChanged || input == MI_Escape || input == MI_Space) {
            done = true;
        }
        if (input == INPUT_KEY_VIRTUAL + VK_UP) {
            if (first != 0) {
                --first;
                scroller->SetStep(first);
                QueuePlayOrResume2D(&g_menuHighlightSound, S2D_Generic_IFMouseOver, -1, -1, -1, -1.0f, -1);
            }
        } else if (input == INPUT_KEY_VIRTUAL + VK_DOWN && first < itemCount - s_statusVisibleItems) {
            ++first;
            scroller->SetStep(first);
            QueuePlayOrResume2D(&g_menuHighlightSound, S2D_Generic_IFMouseOver, -1, -1, -1, -1.0f, -1);
        }
    } while (!done);

    if (scroller) {
        g_pPauseMenu->m_widgets->RemoveWidget(scroller);
        scroller->GetParent()->DetachChild(scroller);
    }
}
