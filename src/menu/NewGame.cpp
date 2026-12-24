#include "menu/NewGame.h"

#include <ctype.h>
#include <new>
#include <string>
#include <string_view>
#include <utility>

#include "audio/AudioControl.h"
#include "audio/AudioScripts.h"
#include "audio/GameAudio.h"
#include "core/TextFormat.h"
#include "core/TextWrap.h"
#if defined(PIRATES_MODERN) && (defined(PIRATES_LINUX) || defined(PIRATES_MACOS))
#include "core/Cp1251.h"
#include "core/Utf8Text.h"
#include "game/Utf8NamesStore.h"
#endif
#include "game/GameGlobals.h"
#ifdef PIRATES_MODERN
#include "game/Utf8Names.h"
#endif
#include "game/GameState.h"
#include "input/Input.h"
#include "menu/IntroScene.h"
#include "menu/PauseMenu.h"
#include "render/FAnimation.h"
#include "render/FrameRender.h"
#include "render/HudDraw.h"
#include "render/HudPanel.h"
#include "render/InterfaceTexture.h"
#include "render/Widescreen.h"
#include "ui/FFont.h"
#include "ui/FxWidgets.h"
#ifdef PIRATES_MODERN
#include "platform/Gamepad.h"
#include "ui/NamePicker.h"
#include "ui/PadGlyphs.h"
#include "ui/PadLegend.h"
#if defined(PIRATES_LINUX) || defined(PIRATES_MACOS)
#include "platform/SdlHost.h"
#endif
#endif

int g_signupCursor = -1;
bool g_signupChoicesEnabled = true;
const char* g_signupBoxOffTexture = "box_off.dds";
const char* g_signupBoxOnTexture = "box_on.dds";
const char* g_signupPortraits[SIGNUP_CHOICE_COUNT][SIGNUP_CHOICE_COUNT] = {
    {
        "signup_pc_difficulty_01_skill_sword.dds",
        "signup_pc_difficulty_01_skill_gunnery.dds",
        "signup_pc_difficulty_01_skill_navigation.dds",
        "signup_pc_difficulty_01_skill_Medicine.dds",
        "signup_pc_difficulty_01_skill_wittandcharm.dds",
    },
    {
        "signup_pc_difficulty_02_skill_sword.dds",
        "signup_pc_difficulty_02_skill_gunnery.dds",
        "signup_pc_difficulty_02_skill_navigation.dds",
        "signup_pc_difficulty_02_skill_Medicine.dds",
        "signup_pc_difficulty_02_skill_wittandcharm.dds",
    },
    {
        "signup_pc_difficulty_03_skill_sword.dds",
        "signup_pc_difficulty_03_skill_gunnery.dds",
        "signup_pc_difficulty_03_skill_navigation.dds",
        "signup_pc_difficulty_03_skill_Medicine.dds",
        "signup_pc_difficulty_03_skill_wittandcharm.dds",
    },
    {
        "signup_pc_difficulty_04_skill_sword.dds",
        "signup_pc_difficulty_04_skill_gunnery.dds",
        "signup_pc_difficulty_04_skill_navigation.dds",
        "signup_pc_difficulty_04_skill_Medicine.dds",
        "signup_pc_difficulty_04_skill_wittandcharm.dds",
    },
    {
        "signup_pc_difficulty_05_skill_sword.dds",
        "signup_pc_difficulty_05_skill_gunnery.dds",
        "signup_pc_difficulty_05_skill_navigation.dds",
        "signup_pc_difficulty_05_skill_Medicine.dds",
        "signup_pc_difficulty_05_skill_wittandcharm.dds",
    },
};
FxButton* g_pSignupContinueButton;
FFont* g_pSignupFont;
NiTexturePtr g_spSignUpBackground;

// ARGB.
static const unsigned int s_signupTextColour = 0xff3e2816;
static const unsigned int s_signupHighlightColour = 0xffbf8507;
// The text colour at half opacity: a choice that cannot be picked now.
static const unsigned int s_signupDisabledColour = 0x803e2816;
static const unsigned int s_signupNameColour = 0xffc00000;
static const unsigned int s_signupWhite = 0xffffffff;

// The background is drawn under everything else.
static const int s_signupBackgroundFlags = 0x200;

// Sizes in percent.
static const int s_signupHeadingSize = 75;
static const int s_signupChoiceSize = 40;
static const int s_signupNameSize = 120;
static const int s_signupHintSize = 75;
static const int s_signupContinueSize = 67;
// The widest the player's name may be drawn; a longer name is drawn smaller.
static const int s_signupNameMaxWidth = 331;
static const int s_signupHintLineLength = 26;

// The menu font the player's name is drawn in.
static const int s_signupNameFont = 2;

// Typing a name: the longest name, the cursor's blink.
static const int s_nameMaxLength = 25;
static const int s_nameCursorBlinkMs = 250;
static const char* const s_nameCursor = "_";
// The typed name on the sheet: where it starts, and the widest it may be drawn before it is drawn smaller.
static const int s_signupNameX = 237;
static const int s_signupNameY = 68;
static const int s_signupTypedNameMaxWidth = 300;

// The ship's name: its dialog under the prompt, in screen units.
static const int s_shipNameTop = 138;
static const int s_shipNameTextY = 150;
static const int s_shipNameMargin = 8;
static const int s_shipNameFrameHeight = 24;
static const unsigned int s_shipNamePromptColour = 0xffffff80;
static const int s_shipNameKeyWaitMs = 250;
static const int s_shipNameKeyPollMs = 10;

#ifdef PIRATES_MODERN
// The pad's name picker (ui/NamePicker.h): on the sheet under the name's line, centred under the heading; on the
// ship's screen under the name's dialog. The typed fields are for an on-screen keyboard to keep clear of.
static const int s_signupPickerCentreX = 398;
static const int s_signupPickerTop = 104;
static const int s_signupNameFieldWidth = 370;
static const int s_signupNameFieldHeight = 40;
static const int s_shipNamePickerTop = 200;
static const int s_shipNameFieldHeight = 48;
// The sheet's hint names the picker while it is shown (EnterPlayerName's).
static bool s_bSignupPickerShown;
#endif

static const int s_signupScreenId =
    SCREEN_DRAW_WORLD_TEXT | SCREEN_DRAW_SCREEN_POLYS | SCREEN_DRAW_INTERFACE | SCREEN_DRAW_WIDGETS;
static const int s_signupContinueX = 543;
static const int s_signupContinueY = 408;
static const int s_signupContinueZ = -10;

void DrawSignupHint(int item, bool enteringName)
{
    if (enteringName) {
#ifdef PIRATES_MODERN
        if (s_bSignupPickerShown) {
            g_textFormatter.SetText("Choose the letters of your name, then Done to continue.");
        } else {
            g_textFormatter.SetText("Type your name and press ENTER to continue.");
        }
#else
        g_textFormatter.SetText("Type your name and press ENTER to continue.");
#endif
    } else {
        switch (item) {
            case SI_Difficulty + DIF_Apprentice:
                g_textFormatter.SetText("The best choice for the new player. Includes numerous play suggestions and milder "
                                  "opponents.");
                break;
            case SI_Difficulty + DIF_Journeyman:
                g_textFormatter.SetText("Try Journeyman once you've gotten your sea legs. Opponents are tougher and "
                                  "swordfights more decisive.");
                break;
            case SI_Difficulty + DIF_Adventurer:
                g_textFormatter.SetText("Adventurer is for the experienced pirate. Sea battles are more dangerous and "
                                  "villains more treacherous.");
                break;
            case SI_Difficulty + DIF_Rogue:
                g_textFormatter.SetText("Only the bold will attempt the Rogue level. Skilled opponents will constantly "
                                  "challenge your command of the seas.");
                break;
            case SI_Difficulty + DIF_Swashbuckler:
                g_textFormatter.SetText("For the consumate sea-dog, Swashbuckler will test every aspect of your pirating "
                                  "skills!");
                break;
            case SI_Skill + PS_Fencing:
                g_textFormatter.SetText("Improves your quickness and reflexes during swordfighting.");
                break;
            case SI_Skill + PS_Gunnery:
                g_textFormatter.SetText("Improves your aim and accuracy during ship battles.");
                break;
            case SI_Skill + PS_Navigation:
                g_textFormatter.SetText("Improves your seamanship and helps in sailing against the wind.");
                break;
            case SI_Skill + PS_Medicine:
                g_textFormatter.SetText("Improves your health and extends your career as a pirate.");
                break;
            case SI_Skill + PS_Romance:
                g_textFormatter.SetText("Very useful when romancing the lovely local governors' daughters.");
                break;
            case SI_Era + 0:
                g_textFormatter.SetText("After the 1590s the Spanish Empire begins a slow slide into decay and chaos, both "
                                  "militarily and economically. ");
                g_textFormatter.AppendText("Conversely, England and France are growing, vital nations. ");
                g_textFormatter.AppendText("The reputed riches, pleasant climate, and emptiness of the Americas all beckon, "
                                     "and a miscellaneous assortment of Frenchmen and Englishmen start new colonial "
                                     "ventures.");
                break;
            case SI_Era + 1:
                g_textFormatter.SetText("The new colonial ports are a godsend to privateers, who now have legal employ "
                                  "thanks to renewed warfare in Europe. ");
                g_textFormatter.AppendText("Pinnaces and barques with piratical intent are everywhere in the Caribbean. "
                                     "Spanish strength continues to wane, especially at sea. ");
                g_textFormatter.AppendText("A well outfitted force can even attempt to capture the treasure fleet on the "
                                     "high seas.");
                break;
            case SI_Era + 2:
                g_textFormatter.SetText("Opportunities abound and success awaits. ");
                g_textFormatter.AppendText("Spain is almost always at war with somebody, and not uncommonly with everybody! ");
                g_textFormatter.AppendText("Since Spanish military power is a joke, the opportunities for plunder are "
                                     "legion. ");
                g_textFormatter.AppendText("After a rich cruise against the hapless Spanish, no voyage is complete without "
                                     "a wild party at Tortuga, Barbados, or Curacao!");
                break;
            case SI_Era + 3:
                g_textFormatter.SetText("This era is sometimes called the \"Golden Age of Buccaneering.\" ");
                g_textFormatter.AppendText("There's plenty of warfare to legalize your actions, and a plethora of rich "
                                     "Spanish and non-Spanish ports to either raid or use as bases, as you prefer. ");
                g_textFormatter.AppendText("Because of her military weakness, Spain's ships and towns are the popular "
                                     "target for buccaneers and pirates of all nationalities.");
                break;
            case SI_Era + 4:
                g_textFormatter.SetText("Prospects in this era appear as good as the 1660s and 1670s. ");
                g_textFormatter.AppendText("However pirate-hunting warships appear more frequently, while the non-Spanish "
                                     "ports are larger and better fortified. ");
                g_textFormatter.AppendText("Take advantage of pirate amnesties when offered, so you are prepared for a "
                                     "sudden outbreak of peace.");
                break;
            default:
                g_strBuffer[0] = '\0';
                return;
        }
    }
    if (g_strBuffer[0] != '\0') {
        g_hudTextSize = s_signupHintSize;
        WordWrap(s_signupHintLineLength, 0);
#ifdef PIRATES_MODERN
        // Widescreen: the interface's size in pixels (GetHudTextHeight); vanilla's window width and height disagree
        // on any shape but 4:3.
        int scale = GetInterfacePixelWidth() * g_hudTextSize / DESIGN_WIDTH;
        g_pCurrentFont = g_pDefaultFont;
        float textHeight = (float)MeasureTextHeight(g_strBuffer, g_pDefaultFont);
        int frameHeight =
            24 - (int)((textHeight * g_interfaceHeight / GetInterfacePixelHeight() + 2.0f) * scale * -0.01f);
#else
        int scale = g_windowWidth * g_hudTextSize / DESIGN_WIDTH;
        g_pCurrentFont = g_pDefaultFont;
        float textHeight = (float)MeasureTextHeight(g_strBuffer, g_pDefaultFont);
        int frameHeight = 24 - (int)((textHeight * g_interfaceHeight / g_windowHeight + 2.0f) * scale * -0.01f);
#endif
        int top = g_hudHeight - frameHeight - 16;
        DrawDialogFrame(176, frameHeight, 8, top);
        DrawHudText(NULL, g_strBuffer, 16, top + 12, g_hudTextSize, s_signupWhite, HUD_ALIGN_LEFT, -1, 0);
    }
}

// Positions are in 1024 x 768 screen units.
void DrawSignupSheet(bool enteringName)
{
    g_clickRegionCount = 0;
    DrawHudQuad(g_spSignUpBackground, 0, 0, DESIGN_WIDTH, DESIGN_HEIGHT, 0, 0, g_hudWidth, g_hudHeight, s_signupWhite,
             s_signupBackgroundFlags);
#ifdef PIRATES_MODERN
    // Widescreen: the 4:3 sign-up sheet centred with black bars; vanilla's fills a 4:3 screen.
    PillarboxFrame();
#endif
    g_screenId |= SCREEN_DRAW_BACKDROP;
    int portraitWidth = 256;
    int portraitHeight = 512;
    NiTexture* portrait =
        LoadInterfaceTexture(g_signupPortraits[g_difficulty][g_playerSkill], 0, 0, &portraitWidth, &portraitHeight);
    DrawHudQuad(portrait, 0, 0, portraitWidth, portraitHeight, 21, 34, 160, 320, s_signupWhite, 0);
    g_textFormatter.SetText("Crew Signups");
    DrawHudText(g_pSignupFont, g_strBuffer, 398, 20, 100, s_signupTextColour, HUD_ALIGN_CENTRED, -1, 0);
    g_textFormatter.SetText("Name: ");
    DrawHudText(g_pSignupFont, g_strBuffer, 237, 61, s_signupHeadingSize, s_signupTextColour, HUD_ALIGN_LEFT, -1,
                0);
    if (!enteringName) {
        g_hudTextSize = s_signupHeadingSize;
        int nameX = (int)MeasureTextScaled(g_pSignupFont, g_strBuffer);
        int nameY = 68;
        g_hudTextSize = s_signupNameSize;
        while ((int)MeasureTextScaled(g_fonts[s_signupNameFont], g_playerName.text.m_chars) > s_signupNameMaxWidth) {
            g_hudTextSize = g_hudTextSize * 9 / 10;
            nameY = (nameY | 1) + 2;
        }
        DrawHudText(g_fonts[s_signupNameFont], g_playerName.text.m_chars, nameX + 237, nameY, g_hudTextSize,
                    s_signupNameColour, HUD_ALIGN_LEFT, -1, 0);
    }
    if (g_signupChoicesEnabled) {
        g_textFormatter.SetText("Experience");
        unsigned int headingColour = enteringName ? s_signupDisabledColour : s_signupTextColour;
        DrawHudText(g_pSignupFont, g_strBuffer, 237, 91, s_signupHeadingSize, headingColour, HUD_ALIGN_LEFT, -1, 0);
        int i = 0;
        for (int y = 126; y < 206; y += 16) {
            g_textFormatter.SetText("@DIFFICULTY", i);
            unsigned int colour = s_signupTextColour;
            if (g_signupCursor == SI_Difficulty + i) {
                colour = s_signupHighlightColour;
            }
            if (enteringName) {
                colour = s_signupDisabledColour;
            }
            DrawHudText(g_pSignupFont, g_strBuffer, 270, y - 3, s_signupChoiceSize, colour, HUD_ALIGN_LEFT, -1, 0);
            int boxWidth = 32;
            int boxHeight = 32;
            NiTexture* box = LoadInterfaceTexture(g_signupBoxOffTexture, 0, 0, &boxWidth, &boxHeight);
            DrawHudQuad(box, 0, 0, boxWidth, boxHeight, 250, y, 16, 16, colour, 0);
            if (g_difficulty == i) {
                boxWidth = 32;
                boxHeight = 32;
                box = LoadInterfaceTexture(g_signupBoxOnTexture, 0, 0, &boxWidth, &boxHeight);
                DrawHudQuad(box, 0, 0, boxWidth, boxHeight, 250, y, 16, 16,
                         colour != s_signupDisabledColour ? s_signupWhite : s_signupDisabledColour, 0);
            }
            if (colour != s_signupDisabledColour) {
                AddClickRegion(SI_Difficulty + i, 250, y, 370, y + 16);
            }
            ++i;
        }
        g_textFormatter.SetText("Skill");
        DrawHudText(g_pSignupFont, g_strBuffer, 237, 213, s_signupHeadingSize, headingColour, HUD_ALIGN_LEFT, -1,
                    0);
        i = 0;
        for (int y = 248; y < 328; y += 16) {
            g_textFormatter.SetText("@SPECIALSKILL", i);
            unsigned int colour = s_signupTextColour;
            if (g_signupCursor == SI_Skill + i) {
                colour = s_signupHighlightColour;
            }
            if (enteringName) {
                colour = s_signupDisabledColour;
            }
            DrawHudText(g_pSignupFont, g_strBuffer, 270, y - 3, s_signupChoiceSize, colour, HUD_ALIGN_LEFT, -1, 0);
            int boxWidth = 32;
            int boxHeight = 32;
            NiTexture* box = LoadInterfaceTexture(g_signupBoxOffTexture, 0, 0, &boxWidth, &boxHeight);
            DrawHudQuad(box, 0, 0, boxWidth, boxHeight, 250, y, 16, 16, colour, 0);
            if (g_playerSkill == i) {
                boxWidth = 32;
                boxHeight = 32;
                box = LoadInterfaceTexture(g_signupBoxOnTexture, 0, 0, &boxWidth, &boxHeight);
                DrawHudQuad(box, 0, 0, boxWidth, boxHeight, 250, y, 16, 16,
                         colour != s_signupDisabledColour ? s_signupWhite : s_signupDisabledColour, 0);
            }
            if (colour != s_signupDisabledColour) {
                AddClickRegion(SI_Skill + i, 250, y, 400, y + 16);
            }
            ++i;
        }
        g_textFormatter.SetText("Start Date");
        DrawHudText(g_pSignupFont, g_strBuffer, 237, 334, s_signupHeadingSize, headingColour, HUD_ALIGN_LEFT, -1,
                    0);
        i = 0;
        for (int y = 369; y < 449; y += 16) {
            g_textFormatter.SetText("@ERAS", i);
            unsigned int colour = s_signupTextColour;
            if (g_signupCursor == SI_Era + i) {
                colour = s_signupHighlightColour;
            }
            if (enteringName || g_difficulty == DIF_Apprentice) {
                colour = s_signupDisabledColour;
            }
            DrawHudText(g_pSignupFont, g_strBuffer, 270, y - 3, s_signupChoiceSize, colour, HUD_ALIGN_LEFT, -1, 0);
            if (colour != s_signupDisabledColour) {
                AddClickRegion(SI_Era + i, 250, y, 510, y + 16);
            }
            bool ticked = g_eraStartYear == i;
            if (g_difficulty == DIF_Apprentice) {
                ticked = i == SIGNUP_APPRENTICE_ERA;
            }
            int boxWidth = 32;
            int boxHeight = 32;
            NiTexture* box = LoadInterfaceTexture(g_signupBoxOffTexture, 0, 0, &boxWidth, &boxHeight);
            DrawHudQuad(box, 0, 0, boxWidth, boxHeight, 250, y, 16, 16, colour, 0);
            if (ticked) {
                boxWidth = 32;
                boxHeight = 32;
                box = LoadInterfaceTexture(g_signupBoxOnTexture, 0, 0, &boxWidth, &boxHeight);
                DrawHudQuad(box, 0, 0, boxWidth, boxHeight, 250, y, 16, 16,
                         colour != s_signupDisabledColour ? s_signupWhite : s_signupDisabledColour, 0);
            }
            ++i;
        }
    }
    DrawSignupHint(g_signupCursor, enteringName);
    AddClickRegion(SI_Continue, 522, 388, 564, 428);
#ifdef PIRATES_MODERN
    // The pad's cursor on Continue names it as the mouse over it does (ChooseSignupOptions).
    bool continueFocused = UsePadPrompts() ? !enteringName && g_signupCursor == SI_Continue
                                           : HitTestClickRegions(g_cursorX, g_cursorY) == SI_Continue;
    if (continueFocused) {
#else
    if (HitTestClickRegions(g_cursorX, g_cursorY) == SI_Continue) {
#endif
        g_textFormatter.SetText("Continue");
        g_hudTextSize = s_signupContinueSize;
        DrawHudText(NULL, g_strBuffer, 523, 388, s_signupContinueSize, s_signupTextColour, HUD_ALIGN_CENTRED, -1,
                    0);
    }
}

bool ChooseSignupOptions()
{
    FlushInput();
    int lastCursorX = -1;
    int lastCursorY = -1;
    int key;
#ifdef PIRATES_MODERN
    // The pad: the cursor starts on the experience ticked; A ticks the choice under it, and below the last choice is
    // Continue (the button lit as under the mouse), where A goes on.
    PadLegendScope legend(NULL);
    bool continueLit = false;
    if (IsLastInputGamepad()) {
        g_signupCursor = SI_Difficulty + g_difficulty;
    }
#endif
    do {
        DrawSignupSheet(false);
#ifdef PIRATES_MODERN
        if (UsePadPrompts()) {
            // The mouse's resting place does not take the cursor from the pad.
            lastCursorX = g_cursorX;
            lastCursorY = g_cursorY;
            bool lit = g_signupCursor == SI_Continue;
            if (lit != continueLit) {
                g_pSignupContinueButton->m_animation->Play(lit ? FXB_Highlight : FXB_Normal, 1.0f, 0, 0, 1.0f);
                continueLit = lit;
            }
        }
        legend.Set(g_signupCursor == SI_Continue ? "<A> Continue   <B> Back" : "<A> Select   <B> Back");
#endif
        if (lastCursorX == -1 || lastCursorX != g_cursorX || lastCursorY != g_cursorY) {
            lastCursorX = g_cursorX;
            lastCursorY = g_cursorY;
            int hovered = HitTestClickRegions(lastCursorX, lastCursorY);
            if (hovered != g_signupCursor) {
                g_signupCursor = hovered;
                if (hovered != -1) {
                    QueuePlayOrResume2D(&g_menuHighlightSound, S2D_Generic_IFMouseOver, -1, -1, -1, -1.0f, -1);
                }
            }
        }
        RenderFrame(false, 0.0f, NULL);
        key = GetInput("Menu");
        if (key == INPUT_KEY_REGION + SI_Continue) {
            key = MI_Enter;
            g_pSignupContinueButton->m_animation->Play(3, 1.0f, 1, 0, 1.0f);
            g_pSignupContinueButton->m_animation->Queue(0, 1.0f, 1, 0.0f, 1.0f);
        } else if (g_clickButton == 1) {
            key = MI_Space;
        }
#ifdef PIRATES_MODERN
        // The pad's A ticks the choice under the cursor (the keyboard's Space); on Continue it goes on (Enter).
        if (key == MI_Enter && IsLastInputGamepad()) {
            if (g_signupCursor == SI_Continue) {
                g_pSignupContinueButton->m_animation->Play(FXB_Clicked, 1.0f, 1, 0, 1.0f);
                g_pSignupContinueButton->m_animation->Queue(FXB_Normal, 1.0f, 1, 0.0f, 1.0f);
            } else {
                key = MI_Space;
            }
        }
        // Down past the last choice is Continue, up from it the last choice.
        if (IsLastInputGamepad()) {
            int lastChoice = g_difficulty == DIF_Apprentice ? SI_Era - 1 : SI_EraEnd - 1;
            if (key == INPUT_KEY_VIRTUAL + VK_DOWN && g_signupCursor == lastChoice) {
                g_signupCursor = SI_Continue;
                PlayMenuSound(MNS_MouseOver);
                continue;
            }
            if (key == INPUT_KEY_VIRTUAL + VK_UP && g_signupCursor == SI_Continue) {
                g_signupCursor = lastChoice;
                PlayMenuSound(MNS_MouseOver);
                continue;
            }
            if (key == INPUT_KEY_VIRTUAL + VK_DOWN && g_signupCursor == SI_Continue) {
                continue;
            }
        }
#endif
        if (key == MI_Space) {
            if (g_signupCursor >= SI_Difficulty && g_signupCursor < SI_Skill) {
                g_difficulty = g_signupCursor - SI_Difficulty;
            } else if (g_signupCursor >= SI_Skill && g_signupCursor < SI_Era) {
                g_playerSkill = (ePlayerSkill)(g_signupCursor - SI_Skill);
            } else if (g_signupCursor >= SI_Era && g_signupCursor < SI_EraEnd && g_difficulty != DIF_Apprentice) {
                g_eraStartYear = g_signupCursor - SI_Era;
            } else {
                continue;
            }
            QueuePlayOrResume2D(&g_menuSelectSound, S2D_Generic_IFButtonClick, -1, -1, -1, -1.0f, -1);
        } else if (key == INPUT_KEY_VIRTUAL + VK_UP) {
            if (g_signupCursor == -1) {
                if (g_difficulty == DIF_Apprentice) {
                    g_signupCursor = SI_Era - 1;
                    QueuePlayOrResume2D(&g_menuHighlightSound, S2D_Generic_IFMouseOver, -1, -1, -1, -1.0f, -1);
                } else {
                    g_signupCursor = SI_EraEnd - 1;
                    QueuePlayOrResume2D(&g_menuHighlightSound, S2D_Generic_IFMouseOver, -1, -1, -1, -1.0f, -1);
                }
            } else if (g_signupCursor > 0) {
                g_signupCursor--;
                PlayUiSound(UIS_MouseOver);
            }
        } else if (key == INPUT_KEY_VIRTUAL + VK_DOWN) {
            int last = g_difficulty == DIF_Apprentice ? SI_Era - 1 : SI_EraEnd - 1;
            if (g_signupCursor < last) {
                g_signupCursor++;
                PlayMenuSound(MNS_MouseOver);
            }
        } else if (key == MI_Escape || key == MI_Enter) {
            break;
        }
    } while (!g_bQuitting);
    return key != MI_Escape;
}

bool TrimNameToFit(String* name)
{
    int maxWidth = g_hudWidth / 4;
    bool fitted = true;
    g_hudTextSize = 100;
    while (name->Length() != 0) {
        if (name->Length() <= s_nameMaxLength && (int)MeasureTextScaled(NULL, name->m_chars) <= maxWidth) {
            break;
        }
        name->Delete(name->Length() - 1, 1);
        fitted = false;
    }
    return fitted;
}


#if defined(PIRATES_MODERN) && (defined(PIRATES_LINUX) || defined(PIRATES_MACOS))
static bool NameKeyDown(int virtualKey)
{
#if defined(PIRATES_LINUX) || defined(PIRATES_MACOS)
    return SdlKeyState(virtualKey) != 0;
#else
    return GetAsyncKeyState(virtualKey) != 0;
#endif
}

static bool GetNameClipboard(std::string& text)
{
#if defined(PIRATES_LINUX) || defined(PIRATES_MACOS)
    return SdlGetClipboardText(text);
#else
    (void)text;
    return false;
#endif
}

static bool SetNameClipboard(std::string_view text)
{
#if defined(PIRATES_LINUX) || defined(PIRATES_MACOS)
    return SdlSetClipboardText(text);
#else
    (void)text;
    return false;
#endif
}

static std::string GetNameComposition()
{
#if defined(PIRATES_LINUX) || defined(PIRATES_MACOS)
    std::string composition;
    SdlGetTextComposition(composition);
    return composition;
#else
    return {};
#endif
}

static bool TryEncodeLegacyNameCodePoint(char32_t codePoint, unsigned char& encoded)
{
#if PIRATES_LEGACY_CODEPAGE == 1251
    return Cp1251::EncodeCodePoint(codePoint, &encoded);
#else
    if (codePoint < 0x80 || (codePoint >= 0xA0 && codePoint <= 0xFF)) {
        encoded = static_cast<unsigned char>(codePoint);
        return true;
    }
    static constexpr struct {
        char32_t codePoint;
        unsigned char byte;
    } cp1252Extra[] = {
        {0x20AC, 0x80}, {0x201A, 0x82}, {0x0192, 0x83}, {0x201E, 0x84},
        {0x2026, 0x85}, {0x2020, 0x86}, {0x2021, 0x87}, {0x02C6, 0x88},
        {0x2030, 0x89}, {0x0160, 0x8A}, {0x2039, 0x8B}, {0x0152, 0x8C},
        {0x017D, 0x8E}, {0x2018, 0x91}, {0x2019, 0x92}, {0x201C, 0x93},
        {0x201D, 0x94}, {0x2022, 0x95}, {0x2013, 0x96}, {0x2014, 0x97},
        {0x02DC, 0x98}, {0x2122, 0x99}, {0x0161, 0x9A}, {0x203A, 0x9B},
        {0x0153, 0x9C}, {0x017E, 0x9E}, {0x0178, 0x9F}
    };
    for (const auto& entry : cp1252Extra) {
        if (entry.codePoint == codePoint) {
            encoded = entry.byte;
            return true;
        }
    }
    return false;
#endif
}

static std::string Utf8NameToLegacyBytes(std::string_view utf8)
{
    Utf8Text validated;
    if (!Utf8Text::TryCreate(utf8, validated)) {
        return {};
    }
    std::string bytes;
    bytes.reserve(validated.CodePointCount());
    for (char32_t codePoint : validated) {
        unsigned char encoded = '?';
        if (!TryEncodeLegacyNameCodePoint(codePoint, encoded)) {
            encoded = '?';
        }
        bytes.push_back(static_cast<char>(encoded));
    }
    return bytes;
}

static bool NameFits(const Utf8TextEditor& name, FFont* font, int maximumWidth)
{
    if (maximumWidth <= 0) {
        return true;
    }
    const std::string text = Utf8NameToLegacyBytes(name.Text().Bytes());
    const int previousTextSize = g_hudTextSize;
    g_hudTextSize = 100;
    const bool fits = (int)MeasureTextScaled(font, text.c_str()) <= maximumWidth;
    g_hudTextSize = previousTextSize;
    return fits;
}

static bool InsertNameCodePoint(Utf8TextEditor& name, char32_t codePoint, FFont* font, int maximumWidth,
                                bool playerName)
{
    if (playerName && !Utf8PlayerNameRules::IsAllowedInputCodePoint(codePoint)) {
        return false;
    }

    unsigned char legacyByte = 0;
    if (!TryEncodeLegacyNameCodePoint(codePoint, legacyByte)) {
        return false;
    }
    Utf8TextEditor replacement = name;
    if (!replacement.InsertCodePoint(codePoint) || !NameFits(replacement, font, maximumWidth)) {
        return false;
    }
    name = std::move(replacement);
    return true;
}

static bool InsertNameText(Utf8TextEditor& name, std::string_view text, FFont* font, int maximumWidth,
                            bool playerName)
{
    // Preserve the editor's strict UTF-8/user-text validation. The player-name
    // clipboard path removes only the legacy description delimiter.
    if (!Utf8Text::IsValid(text)) {
        return false;
    }
    std::string filteredText;
    if (playerName) {
        if (!Utf8PlayerNameRules::FilterPasteText(text, filteredText)) {
            return false;
        }
        text = filteredText;
    }

    // The core editor's InsertText enforces only a code-point limit. The UI must
    // additionally reject characters outside the active legacy code page and check
    // the actual loaded font width before committing each code point.
    bool inserted = false;
    std::size_t offset = 0;
    while (offset < text.size()) {
        char32_t codePoint = 0;
        std::size_t nextOffset = offset;
        if (Utf8::DecodeNext(text, offset, codePoint, nextOffset) != Utf8::DecodeStatus::Success) {
            return false;
        }
        offset = nextOffset;

        unsigned char legacyByte = 0;
        if (Utf8::IsTextControl(codePoint) ||
            !TryEncodeLegacyNameCodePoint(codePoint, legacyByte)) {
            continue;
        }
        if (!InsertNameCodePoint(name, codePoint, font, maximumWidth, playerName)) {
            break;
        }
        inserted = true;
    }
    return inserted;
}

static bool HandleNameEditorKey(Utf8TextEditor& name, int key, FFont* font, int maximumWidth, bool playerName)
{
    const bool shift = NameKeyDown(VK_SHIFT);
    if (key == 1) { // Ctrl+A
        name.SelectAll();
        return true;
    }
    if (key == 3) { // Ctrl+C
        const std::string selected = name.SelectedText();
        return !selected.empty() && SetNameClipboard(selected);
    }
    if (key == 22) { // Ctrl+V
        std::string clipboard;
        return GetNameClipboard(clipboard) && InsertNameText(name, clipboard, font, maximumWidth, playerName);
    }
    if (key == 24) { // Ctrl+X
        const std::string selected = name.SelectedText();
        return !selected.empty() && SetNameClipboard(selected) && name.Backspace();
    }
    if (key == MI_Backspace) {
        return name.Backspace();
    }
    if (key == INPUT_KEY_VIRTUAL + VK_DELETE) {
        return name.DeleteForward();
    }
    if (key == INPUT_KEY_VIRTUAL + VK_LEFT) {
        name.MoveLeft(shift);
        return true;
    }
    if (key == INPUT_KEY_VIRTUAL + VK_RIGHT) {
        name.MoveRight(shift);
        return true;
    }
    if (key == INPUT_KEY_VIRTUAL + VK_HOME) {
        name.MoveHome(shift);
        return true;
    }
    if (key == INPUT_KEY_VIRTUAL + VK_END) {
        name.MoveEnd(shift);
        return true;
    }
    return IsTextInputKey(key) && InsertNameCodePoint(name, TextInputCodePoint(key), font, maximumWidth, playerName);
}

static void DrawNameEditor(FFont* font, const Utf8TextEditor& name, int x, int y, int textSize,
                           unsigned int colour, bool cursorShown, std::string_view composition = {})
{
    // Legacy .fnt fonts consume one byte per glyph. Conversion emits exactly one legacy
    // byte per Unicode code point, so editor code-point offsets are also display-byte offsets.
    const std::string display = Utf8NameToLegacyBytes(name.Text().Bytes());
    g_hudTextSize = textSize;
    if (name.HasSelection()) {
        const std::size_t start = name.SelectionStart();
        const std::size_t end = name.SelectionEnd();
        const std::string before = display.substr(0, start);
        const std::string selected = display.substr(start, end - start);
        const std::string after = display.substr(end);
        DrawHudText(font, before.c_str(), x, y, textSize, colour, HUD_ALIGN_LEFT, -1, 0);
        x += (int)MeasureTextScaled(font, before.c_str());
        DrawHudText(font, selected.c_str(), x, y, textSize, s_signupHighlightColour, HUD_ALIGN_LEFT, -1, 0);
        x += (int)MeasureTextScaled(font, selected.c_str());
        DrawHudText(font, after.c_str(), x, y, textSize, colour, HUD_ALIGN_LEFT, -1, 0);
        return;
    }

    if (!composition.empty() && name.Cursor() <= display.size()) {
        const std::string before = display.substr(0, name.Cursor());
        const std::string after = display.substr(name.Cursor());
        const std::string composing = Utf8NameToLegacyBytes(composition);
        DrawHudText(font, before.c_str(), x, y, textSize, colour, HUD_ALIGN_LEFT, -1, 0);
        x += (int)MeasureTextScaled(font, before.c_str());
        if (cursorShown) {
            DrawHudText(font, s_nameCursor, x, y, textSize, colour, HUD_ALIGN_LEFT, -1, 0);
            x += (int)MeasureTextScaled(font, s_nameCursor);
        }
        DrawHudText(font, composing.c_str(), x, y, textSize, s_signupHighlightColour, HUD_ALIGN_LEFT, -1, 0);
        x += (int)MeasureTextScaled(font, composing.c_str());
        DrawHudText(font, after.c_str(), x, y, textSize, colour, HUD_ALIGN_LEFT, -1, 0);
        return;
    }

    const std::string text = cursorShown
        ? display.substr(0, name.Cursor()) + s_nameCursor + display.substr(name.Cursor())
        : display;
    DrawHudText(font, text.c_str(), x, y, textSize, colour, HUD_ALIGN_LEFT, -1, 0);
}


static bool StoreUtf8PlayerName(const Utf8TextEditor& name)
{
    const std::string utf8(name.Text().Bytes());
    const std::string legacy = Utf8NameToLegacyBytes(utf8);
    const bool stored = Utf8PlayerNameRules::StoreIfValid(utf8, [&]() {
        return EnsureUtf8NamesInitialized() && SetUtf8PlayerName(utf8, legacy);
    });
    if (!stored) {
        OutputDebugStringA("Unable to store UTF-8 player name; the previous name was retained.\\n");
        return false;
    }
    return true;
}


static bool StoreUtf8ShipName(int shipIndex, const Utf8TextEditor& name)
{
    if (!EnsureUtf8NamesInitialized()) {
        return false;
    }
    const std::string utf8(name.Text().Bytes());
    const std::string legacy = Utf8NameToLegacyBytes(utf8);
    if (!SetUtf8PlayerShipName(shipIndex, utf8, legacy)) {
        OutputDebugStringA("Unable to store UTF-8 ship name; the previous name was retained.\n");
        return false;
    }
    return true;
}
#endif


void EnterPlayerName()
{
#if defined(PIRATES_MODERN) && (defined(PIRATES_LINUX) || defined(PIRATES_MACOS))
    if (!EnsureUtf8NamesInitialized()) {
        OutputDebugStringA("Unable to initialize UTF-8 names; player name entry was skipped.\n");
        return;
    }
    const std::string saved = GetUtf8Names().playerName;
    Utf8TextEditor name(saved, s_nameMaxLength);
    FlushInput();
    NamePicker picker;
    PadLegendScope legend(picker.GetLegend());
    TextEntryScope textEntry(s_signupNameX, s_signupNameY - 8, s_signupNameFieldWidth, s_signupNameFieldHeight);
    bool cursorShown = true;
    const int startMs = (int)GetElapsedTimeMs();
    int key = 0;
    do {
        s_bSignupPickerShown = picker.IsShown();
        DrawSignupSheet(true);
        s_bSignupPickerShown = false;
        picker.Draw(name.Text().c_str(), s_signupPickerCentreX, s_signupPickerTop);
        legend.Set(picker.GetLegend());

        g_hudTextSize = s_signupHeadingSize;
        g_textFormatter.SetText("Name: ");
        const int x = s_signupNameX + (int)MeasureTextScaled(g_pSignupFont, g_strBuffer);
        int y = s_signupNameY;
        g_hudTextSize = s_signupNameSize;
        const std::string legacyName = Utf8NameToLegacyBytes(name.Text().Bytes());
        while ((int)MeasureTextScaled(g_fonts[s_signupNameFont], legacyName.c_str()) > s_signupTypedNameMaxWidth) {
            g_hudTextSize = g_hudTextSize * 9 / 10;
            y = (y | 1) + 2;
        }
        const std::string composition = GetNameComposition();
        DrawNameEditor(g_fonts[s_signupNameFont], name, x, y, g_hudTextSize, s_signupNameColour, cursorShown, composition);
        cursorShown = ((int)(GetElapsedTimeMs() - startMs) / s_nameCursorBlinkMs & 1) != 0;
        RenderFrame(false, 0.0f, NULL);

        key = GetInput("Menu");
        key = picker.HandleKey(key, name.Text().c_str());
        if (key == INPUT_KEY_REGION + SI_Continue) {
            g_pSignupContinueButton->m_animation->Play(3, 1.0f, 1, 0, 1.0f);
            g_pSignupContinueButton->m_animation->Queue(0, 1.0f, 1, 0.0f, 1.0f);
            // Treat the button like Enter: an empty field restores the previous name
            // and stays on the page, exactly as keyboard/gamepad confirmation does.
            key = MI_Enter;
        }
        if (key == MI_Escape) {
            name.Clear();
            cursorShown = true;
            PlayMenuSound(MNS_ButtonClick);
        } else if (key == MI_Enter) {
            name.TrimAsciiSpaces();
            if (!name.Text().Empty()) {
                break;
            }
            PlayMenuSound(MNS_Back);
            name.SetText(saved);
            key = 0;
        } else if (HandleNameEditorKey(name, key, g_fonts[s_signupNameFont], g_hudWidth / 4, true)) {
            QueuePlaySound2D(S2D_Opening_Pencil, -1, -1, -1, NULL, -1.0f, -1);
            cursorShown = true;
            continue;
        } else if (key != 0) {
            PlayMenuSound(MNS_Back);
        }
    } while (!g_bQuitting);

    QueuePlaySound2D(S2D_Generic_IFSelect, -1, -1, -1, NULL, -1.0f, -1);
    name.TrimAsciiSpaces();
    if (!name.Text().Empty()) {
        StoreUtf8PlayerName(name);
    }
#else
    String saved(g_playerName.text.m_chars);
    FlushInput();
#ifdef PIRATES_MODERN
    // The name is typed on the keyboard, or picked from a grid with the pad (ui/NamePicker.h).
    NamePicker picker;
    PadLegendScope legend(picker.GetLegend());
    TextEntryScope textEntry(s_signupNameX, s_signupNameY - 8, s_signupNameFieldWidth, s_signupNameFieldHeight);
#endif
    bool cursorShown = true;
    String name(g_playerName.text.m_chars);
#ifdef PIRATES_MODERN
    int startMs = (int)GetElapsedTimeMs();  // whole ms: the cursor's blink
#else
    int startMs = GetElapsedTimeMs();
#endif
    int key;
    do {
#ifdef PIRATES_MODERN
        s_bSignupPickerShown = picker.IsShown();
        DrawSignupSheet(true);
        s_bSignupPickerShown = false;
        picker.Draw(name.m_chars, s_signupPickerCentreX, s_signupPickerTop);
        legend.Set(picker.GetLegend());
#else
        DrawSignupSheet(true);
#endif
        g_hudTextSize = s_signupHeadingSize;
        g_textFormatter.SetText("Name: ");
        int x = s_signupNameX + (int)MeasureTextScaled(g_pSignupFont, g_strBuffer);
        int y = s_signupNameY;
        g_hudTextSize = s_signupNameSize;
        while ((int)MeasureTextScaled(g_fonts[s_signupNameFont], name.m_chars) > s_signupTypedNameMaxWidth) {
            g_hudTextSize = g_hudTextSize * 9 / 10;
            y = (y | 1) + 2;
        }
        if (cursorShown) {
            name.Append(s_nameCursor, 1);
            DrawHudText(g_fonts[s_signupNameFont], name.m_chars, x, y, g_hudTextSize, s_signupNameColour,
                        HUD_ALIGN_LEFT, -1, 0);
            name.TrimEnd(s_nameCursor[0]);
        } else {
            DrawHudText(g_fonts[s_signupNameFont], name.m_chars, x, y, g_hudTextSize, s_signupNameColour,
                        HUD_ALIGN_LEFT, -1, 0);
        }
        cursorShown = ((int)(GetElapsedTimeMs() - startMs) / s_nameCursorBlinkMs & 1) != 0;
        RenderFrame(false, 0.0f, NULL);
        key = GetInput("Menu");
#ifdef PIRATES_MODERN
        key = picker.HandleKey(key, name.m_chars);
#endif
        if (key == INPUT_KEY_REGION + SI_Continue) {
            g_pSignupContinueButton->m_animation->Play(3, 1.0f, 1, 0, 1.0f);
            g_pSignupContinueButton->m_animation->Queue(0, 1.0f, 1, 0.0f, 1.0f);
            goto finish;
        }
        if (key > 0 && key < INPUT_KEY_VIRTUAL) {
            int sound;
            if (key == MI_Escape) {
                sound = MNS_ButtonClick;
                name.Clear();
                cursorShown = true;
            } else if (key == MI_Backspace) {
                sound = MNS_ButtonClick;
                name = name.Left(name.Length() - 1);
                cursorShown = true;
            } else if (key == MI_Enter) {
            finish:
                name.TrimStart();
                name.TrimEnd();
                if (name.Length() != 0) {
                    break;
                }
                sound = MNS_Back;
                name = saved;
                key = 0;
            } else {
                sound = MNS_Back;
                if ((key >= -128 && isalnum((unsigned char)key)) || key == ' ') {
                    name.AppendChar((char)key);
                    if (TrimNameToFit(&name)) {
                        QueuePlaySound2D(S2D_Opening_Pencil, -1, -1, -1, NULL, -1.0f, -1);
                        cursorShown = true;
                        continue;
                    }
                }
            }
            PlayMenuSound(sound);
        }
    } while (key != MI_Enter && !g_bQuitting);
    QueuePlaySound2D(S2D_Generic_IFSelect, -1, -1, -1, NULL, -1.0f, -1);
    name.TrimStart();
    name.TrimEnd();
    if (name.Length() != 0) {
        g_playerName.text = name.m_chars;
    }
#ifdef PIRATES_MODERN
    SyncUtf8PlayerNameFromLegacy();
#endif
#endif
}




void EnterShipName(int shipIndex)
{
#if defined(PIRATES_MODERN) && (defined(PIRATES_LINUX) || defined(PIRATES_MACOS))
    if (!EnsureUtf8NamesInitialized()) {
        OutputDebugStringA("Unable to initialize UTF-8 names; ship name entry was skipped.\n");
        return;
    }
    const std::string saved = GetUtf8PlayerShipName(shipIndex);
    Utf8TextEditor name(saved, s_nameMaxLength);
    int key = 0;
    FlushInput();
    int width = 0;
    int height = 0;
    NiTexturePtr background = LoadInterfaceTexture("pauseMenuBG.dds", 0, 0, &width, &height);
    bool cursorShown = true;
    Ship* pShip = &g_ships[shipIndex];
    NamePicker picker;
    PadLegendScope legend(picker.GetLegend());
    TextEntryScope textEntry(g_hudWidth / 4, s_shipNameTop, g_hudWidth / 2, s_shipNameFieldHeight);
    do {
        if (width == DESIGN_WIDTH) {
            height = DESIGN_HEIGHT;
        } else if (width == 512) {
            height = 384;
        }
        DrawHudQuad(background, 0, 0, width, height, 0, 0, g_hudWidth, g_hudHeight, s_signupWhite, 0);
        PillarboxFrame();
        g_textFormatter.SetText("Name your @SHIPTYPE:  ", (int)pShip->type);
        float promptWidth = (float)MeasureTextScaled(NULL, g_strBuffer);
        int frameWidth = g_hudWidth / 4 + (int)MeasureTextScaled(NULL, s_nameCursor) + (int)promptWidth;
        int halfWidth = frameWidth / 2;
        DrawDialogFrame(frameWidth + 2 * s_shipNameMargin,
                        s_shipNameFrameHeight + (int)GetHudTextHeight(NULL, NULL),
                        g_hudWidth / 2 - halfWidth - s_shipNameMargin, s_shipNameTop);
        DrawHudText(NULL, g_strBuffer, g_hudWidth / 2 - halfWidth, s_shipNameTextY, 100, s_shipNamePromptColour,
                    HUD_ALIGN_LEFT, -1, 0);
        const int nameX = g_hudWidth / 2 + (int)MeasureTextScaled(NULL, g_strBuffer) - halfWidth;
        const std::string composition = GetNameComposition();
        DrawNameEditor(NULL, name, nameX, s_shipNameTextY, 100, s_signupWhite, cursorShown, composition);
        cursorShown = !cursorShown;
        picker.Draw(name.Text().c_str(), g_hudWidth / 2, s_shipNamePickerTop);
        legend.Set(picker.GetLegend());
        RenderFrame(false, 0.0f, NULL);

        const int waitStartMs = (int)GetElapsedTimeMs();
        while (!g_bQuitting) {
            key = GetInput("Menu");
            if (key != 0) break;
            if ((int)(GetElapsedTimeMs() - waitStartMs) >= s_shipNameKeyWaitMs) break;
            Sleep(s_shipNameKeyPollMs);
        }
        key = picker.HandleKey(key, name.Text().c_str());
        if (key == MI_Escape) {
            name.Clear();
            cursorShown = true;
            PlayMenuSound(MNS_ButtonClick);
        } else if (key == MI_Backspace || key == INPUT_KEY_VIRTUAL + VK_DELETE) {
            if (HandleNameEditorKey(name, key, NULL, g_hudWidth / 4, false)) {
                cursorShown = true;
                PlayMenuSound(MNS_ButtonClick);
            }
        } else if (key == MI_Enter) {
            name.TrimAsciiSpaces();
            if (!name.Text().Empty()) {
                break;
            }
            PlayMenuSound(MNS_Back);
            name.SetText(saved);
            key = 0;
        } else if (HandleNameEditorKey(name, key, NULL, g_hudWidth / 4, false)) {
            cursorShown = true;
            PlayMenuSound(MNS_ButtonClick);
        } else if (key != 0) {
            PlayMenuSound(MNS_Back);
        }
    } while (!g_bQuitting);

    QueuePlaySound2D(S2D_Generic_IFSelect, -1, -1, -1, NULL, -1.0f, -1);
    name.TrimAsciiSpaces();
    StoreUtf8ShipName(shipIndex, name);
    background = NULL;
#else
    int key = 0;
    FlushInput();
    int width = 0;
    int height = 0;
    NiTexturePtr background = LoadInterfaceTexture("pauseMenuBG.dds", 0, 0, &width, &height);
    bool cursorShown = true;
    String name(g_playerShipNames[shipIndex].text.m_chars);
    String saved(name);
    Ship* pShip = &g_ships[shipIndex];
#ifdef PIRATES_MODERN
    // The name is typed on the keyboard, or picked from a grid with the pad (ui/NamePicker.h).
    NamePicker picker;
    PadLegendScope legend(picker.GetLegend());
    TextEntryScope textEntry(g_hudWidth / 4, s_shipNameTop, g_hudWidth / 2, s_shipNameFieldHeight);
#endif
    do {
        // The backdrop is the top left 1024 x 768 (or 512 x 384) of its texture.
        if (width == DESIGN_WIDTH) {
            height = DESIGN_HEIGHT;
        } else if (width == 512) {
            height = 384;
        }
        DrawHudQuad(background, 0, 0, width, height, 0, 0, g_hudWidth, g_hudHeight, s_signupWhite, 0);
#ifdef PIRATES_MODERN
        // Widescreen: the 4:3 backdrop centred with black bars; vanilla's fills a 4:3 screen.
        PillarboxFrame();
#endif
        g_textFormatter.SetText("Name your @SHIPTYPE:  ", (int)pShip->type);
        float promptWidth = (float)MeasureTextScaled(NULL, g_strBuffer);
        int frameWidth = g_hudWidth / 4 + (int)MeasureTextScaled(NULL, s_nameCursor) + (int)promptWidth;
        int halfWidth = frameWidth / 2;
        DrawDialogFrame(frameWidth + 2 * s_shipNameMargin,
                        s_shipNameFrameHeight + (int)GetHudTextHeight(NULL, NULL),
                        g_hudWidth / 2 - halfWidth - s_shipNameMargin, s_shipNameTop);
        DrawHudText(NULL, g_strBuffer, g_hudWidth / 2 - halfWidth, s_shipNameTextY, 100, s_shipNamePromptColour,
                    HUD_ALIGN_LEFT, -1, 0);
        if (cursorShown) {
            name.Append(s_nameCursor, 1);
            DrawHudText(NULL, name.m_chars,
                        g_hudWidth / 2 + (int)MeasureTextScaled(NULL, g_strBuffer) - halfWidth, s_shipNameTextY,
                        100, s_signupWhite, HUD_ALIGN_LEFT, -1, 0);
            name.TrimEnd(s_nameCursor[0]);
        } else {
            DrawHudText(NULL, name.m_chars,
                        g_hudWidth / 2 + (int)MeasureTextScaled(NULL, g_strBuffer) - halfWidth, s_shipNameTextY,
                        100, s_signupWhite, HUD_ALIGN_LEFT, -1, 0);
        }
        cursorShown = !cursorShown;
#ifdef PIRATES_MODERN
        picker.Draw(name.m_chars, g_hudWidth / 2, s_shipNamePickerTop);
        legend.Set(picker.GetLegend());
#endif
        RenderFrame(false, 0.0f, NULL);
#ifdef PIRATES_MODERN
        int waitStartMs = (int)GetElapsedTimeMs();  // whole ms: a wait for a key
#else
        int waitStartMs = GetElapsedTimeMs();
#endif
        while (!g_bQuitting) {
            key = GetInput("Menu");
            if (key != 0) {
                break;
            }
            if ((int)(GetElapsedTimeMs() - waitStartMs) >= s_shipNameKeyWaitMs) {
                break;
            }
            Sleep(s_shipNameKeyPollMs);
        }
#ifdef PIRATES_MODERN
        key = picker.HandleKey(key, name.m_chars);
#endif
        if (key > 0 && key < INPUT_KEY_VIRTUAL) {
            int sound;
            if (key == MI_Escape) {
                sound = MNS_ButtonClick;
                name.Clear();
                cursorShown = true;
            } else if (key == MI_Backspace) {
                sound = MNS_ButtonClick;
                name = name.Left(name.Length() - 1);
                cursorShown = true;
            } else if (key == MI_Enter) {
                name.TrimStart();
                name.TrimEnd();
                if (name.Length() != 0) {
                    break;
                }
                sound = MNS_Back;
                name = saved;
                key = 0;
            } else {
                sound = MNS_Back;
                if ((key >= -128 && isalnum((unsigned char)key)) || key == ' ') {
                    name.AppendChar((char)key);
                    if (TrimNameToFit(&name)) {
                        sound = MNS_ButtonClick;
                        cursorShown = true;
                    }
                }
            }
            PlayMenuSound(sound);
        }
    } while (key != MI_Enter && !g_bQuitting);
    QueuePlaySound2D(S2D_Generic_IFSelect, -1, -1, -1, NULL, -1.0f, -1);
    name.TrimStart();
    name.TrimEnd();
    g_playerShipNames[shipIndex].text = name.m_chars;
    g_playerShipNames[shipIndex].gender = 0;
    g_playerShipNames[shipIndex].plural = 0;
#ifdef PIRATES_MODERN
    SyncUtf8PlayerShipNameFromLegacy(shipIndex);
#endif
    background = NULL;
#endif
}



void BeginSignupSheet()
{
#ifdef PIRATES_MODERN
    ResetUtf8NamesFromLegacy();
#endif
    int width = 0;
    int height = 0;
    g_spSignUpBackground = LoadInterfaceTexture("signUp_BG.dds", 0, 0, &width, &height);
    g_pInterface = new FInterface;
    g_pInterface->m_widgets = g_pPauseMenu->m_widgets;
    g_pSignupContinueButton = AddPauseMenuButton(g_pPauseMenu, SIGNUP_CONTINUE_BUTTON, "Continue",
                                                 "button_continueExit.kfm", s_signupContinueX, s_signupContinueY,
                                                 s_signupContinueZ);
    PushScreenState(s_signupScreenId);
    for (int i = 0; i < MENU_FONT_COUNT; ++i) {
        LoadMenuFont(i);
    }
    g_pSignupFont = new FFont;
    g_pSignupFont->Load("signupfont_48pt.fnt");
    g_pSignupFont->CreateGeometryGroup();
    g_signupChoicesEnabled = AnySaveGameExists() != 0;
}

void EndSignupSheet()
{
    PopScreenState();
    RemovePauseMenuButton(g_pPauseMenu, SIGNUP_CONTINUE_BUTTON);
    if (g_pInterface != NULL) {
        delete g_pInterface;
        g_pInterface = NULL;
    }
    if (g_pSignupFont != NULL) {
        delete g_pSignupFont;
        g_pSignupFont = NULL;
    }
    FreeMenuFonts();
    g_spSignUpBackground = NULL;
}

void RunSignupSheet()
{
    BeginSignupSheet();
    g_difficulty = DIF_Apprentice;
    g_playerSkill = PS_Fencing;
    g_eraStartYear = SIGNUP_APPRENTICE_ERA;
    do {
        EnterPlayerName();
    } while (g_signupChoicesEnabled && !ChooseSignupOptions());
    int era = SIGNUP_APPRENTICE_ERA;
    if (g_difficulty != DIF_Apprentice) {
        era = g_eraStartYear;
    }
    g_eraStartYear = SIGNUP_FIRST_YEAR + era * SIGNUP_ERA_YEARS;
    EndSignupSheet();
}
