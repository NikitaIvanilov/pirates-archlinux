#!/usr/bin/env python3
"""Source contract for the narrowly scoped Governor C07 fencing-master migration."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "src/town/Governor.cpp").read_text(encoding="utf-8")
HARNESS = (ROOT / "linux/tests/formatter_package_3e_governor.cpp").read_text(encoding="utf-8")
CMAKE = (ROOT / "linux/tests/CMakeLists.txt").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(message)


def section(text: str, start: str, end: str) -> str:
    begin = text.index(start)
    finish = text.index(end, begin + len(start))
    return text[begin:finish]


invitation = (
    'static const char s_governorFencingMasterInvitation[] =\n'
    '    "I see by the scar on your cheek that you have been wounded in battle. Perhaps a brief "\n'
    '    "session with my fencing master will sharpen your skills.";'
)
choices = (
    'static const char s_governorFencingMasterChoices[] =\n'
    '    "\\n No, it is but a scratch.\\n Well, practice makes perfect.\\n";'
)
require(invitation in SOURCE, "C07 O42 invitation literal or source text changed")
require(choices in SOURCE, "C07 O43 choice literal or source text changed")

format_helpers_end = (
    "\n// Governor fiancé challenge, C09"
    if "\n// Governor fiancé challenge, C09" in SOURCE
    else "\n#endif\n\n// g_warPeace"
)
format_helpers = section(
    SOURCE,
    "static void SetGovernorFencingMasterInvitation(",
    format_helpers_end,
)
require("text.SetLiteral(source, [] {" in format_helpers,
        "C07 O42 must stage its literal as a separate SetLiteral operation")
require("g_textFormatter.SetText(s_governorFencingMasterInvitation);" in format_helpers,
        "C07 O42 fallback must replay the original SetText operation")
require("text.AppendLiteral(source, [] {" in format_helpers,
        "C07 O43 must stage its literal as a separate AppendLiteral operation")
require("g_textFormatter.AppendText(s_governorFencingMasterChoices);" in format_helpers,
        "C07 O43 fallback must replay the original AppendText operation")
require(format_helpers.count("text.SetLiteral(") == 1 and
        format_helpers.count("text.AppendLiteral(") == 1,
        "C07 must retain exactly two distinct formatter operations")
require("PlayTownSceneAnimation" not in format_helpers and
        "StopTownDialogSounds" not in format_helpers and
        "Duel(" not in format_helpers and "GF_Practice" not in format_helpers,
        "scene, sound, duel and gameplay actions must not enter formatting fallback callbacks")

predicate = section(
    SOURCE,
    "static bool IsGovernorFencingMasterOfferRequired()",
    "\nstatic void ShowGovernorFencingMasterOffer(",
)
require(
    re.search(
        r"return\s*\(g_gameFlags\s*&\s*GF_LostDuel\)\s*&&\s*"
        r"g_difficulty\s*<\s*DIF_Adventurer\s*;",
        predicate,
    ) is not None,
    "C07 eligibility must remain GF_LostDuel && difficulty < DIF_Adventurer",
)

owner = section(
    SOURCE,
    "static void ShowGovernorFencingMasterOffer(",
    "\n#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING\nbool GovernorTestRunFencingMasterOffer",
)
ordered = [
    "const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;",
    "SetGovernorFencingMasterInvitation(fencingMasterText, useUtf8);",
    "AppendGovernorFencingMasterChoices(fencingMasterText, useUtf8);",
    "PlayTownSceneAnimation(GOVERNOR_ANIM_PLUCK_PRIZES);",
    "g_pendingScreenFlash = s_governorBoxAnchor;",
    "fencingMasterText.Wrap(48, 0);",
    "fencingMasterText.Publish();",
    "ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);",
    "StopTownDialogSounds();",
    "if (choice == FENCING_CHOICE_PRACTICE)",
]
positions = [owner.find(token) for token in ordered]
require(all(position >= 0 for position in positions),
        "C07 owner is missing a required operation, wrap, modal parameter, or choice boundary")
require(positions == sorted(positions),
        "C07 must stage O42 then O43, then run side effects, wrap, publish and show the original box")
require("WordWrap(48, 0);" in owner,
        "the non-Russian legacy path must retain WordWrap(48, 0)")
require("Duel(" in owner and owner.count("Duel(") == 1,
        "the C07 practice choice must retain exactly one original Duel call")
require('g_textFormatter.SetText("Instructor");' in owner,
        "the separate O44 Instructor label must remain on the legacy path")
require(owner.count("g_gameFlags |= GF_Practice;") == 1 and
        owner.count("g_gameFlags &= ~GF_Practice;") == 1,
        "GF_Practice must be toggled exactly as in the original C07 owner")
require(owner.count("g_gameFlags &= ~GF_LostDuel;") == 2,
        "the original conditional and unconditional GF_LostDuel clears must both remain")
require(
    "RestoreTownCamera();" in owner and "StartGovernorSceneSounds(true);" in owner and
    "QueuePlayMusic(S2D_Carib_Town_GovMansion_Music" in owner,
    "the original post-duel camera, scene-sound and music actions must remain")
require(
    re.search(
        r"if\s*\(IsGovernorFencingMasterOfferRequired\(\)\)\s*\{\s*"
        r"ShowGovernorFencingMasterOffer\(stats\);\s*\}",
        SOURCE[SOURCE.index("fencingMaster:"):SOURCE.index("fencingMaster:") + 300],
    ) is not None,
    "the original fencingMaster branch must delegate only when the C07 predicate succeeds")

for scenario in (
    "c07_russian_output",
    "c07_non_russian_legacy",
    "c07_pirate_day_legacy",
    "c07_first_fragment_fallback",
    "c07_second_fragment_fallback",
    "c07_condition_and_choice",
):
    require(scenario in HARNESS, f"missing production-linked C07 scenario: {scenario}")
    require(f"    {scenario}" in CMAKE, f"missing CTest registration for C07 scenario: {scenario}")

require("game.formatter_package_3e.governor.c07_source_contract" in CMAKE,
        "C07 source-contract test is not registered")

print("Governor C07 source contract: PASS")
