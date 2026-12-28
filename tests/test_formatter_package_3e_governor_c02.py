#!/usr/bin/env python3
"""Static ownership/order contract for Governor diplomatic summary C02 (O07-O18)."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "src/town/Governor.cpp").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def function_body(signature: str) -> str:
    start = SOURCE.index(signature)
    opening = SOURCE.index("{", start)
    depth = 0
    quote = None
    escaped = False
    line_comment = False
    block_comment = False
    i = opening
    while i < len(SOURCE):
        char = SOURCE[i]
        nxt = SOURCE[i + 1] if i + 1 < len(SOURCE) else ""
        if line_comment:
            if char == "\n":
                line_comment = False
            i += 1
            continue
        if block_comment:
            if char == "*" and nxt == "/":
                block_comment = False
                i += 2
            else:
                i += 1
            continue
        if quote is not None:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = None
            i += 1
            continue
        if char == "/" and nxt == "/":
            line_comment = True
            i += 2
            continue
        if char == "/" and nxt == "*":
            block_comment = True
            i += 2
            continue
        if char in ("'", '"'):
            quote = char
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return SOURCE[opening : i + 1]
        i += 1
    raise AssertionError(f"unterminated function: {signature}")


BUILD = function_body("static void BuildGovernorDiplomacySummaryUtf8(")
LEGACY = function_body("static void BuildGovernorDiplomacySummaryLegacy(")
OWNER = function_body("static void ShowGovernorDiplomacySummary(")

require("const bool runOn = GovernorListsRunOn();" in BUILD,
        "C02 must snapshot the original run-on/multiline layout choice")
require("const int rank = RankWith(stats.nation);" in BUILD,
        "C02 must retain the rank-dependent O07/O13/O14 selection")
require("atWarMask |= 1 << other;" in BUILD and "warCount++;" in BUILD,
        "the first war pass must preserve both the original mask and count")
require(BUILD.index("atWarMask |= 1 << other;") < BUILD.index("enemies = 0;"),
        "atWarMask must be computed before the second war-list pass")
require("if (enemies == warCount - 1)" in BUILD,
        "the original final-conjunction condition must remain exact")
require("text.SetLiteral(source" in BUILD and "text.AppendTokens(source" in BUILD,
        "O07/O13/O14 and NATIONALITY output must be staged through typed formatter APIs")
require("TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(other))" in BUILD,
        "O18 must use a typed NATIONALITY list index")
require("text.Wrap(48, 0);" in OWNER and "text.Publish();" in OWNER,
        "the complete C02 chain must wrap and publish once")
require(OWNER.index("text.Wrap(48, 0);") < OWNER.index("text.Publish();"),
        "C02 must wrap before publication")
require("g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay" in OWNER,
        "C02 must preserve the Russian/Pirate-Day legacy gate")
require("BuildGovernorDiplomacySummaryLegacy(stats, atWarMask, enemies);" in OWNER and
        "WordWrap(48, 0);" in OWNER,
        "the original non-UTF-8 route must keep the full legacy chain and exact wrap")
require("g_textFormatter.AppendText(\"the @NATIONALITY\", other);" in LEGACY,
        "legacy O18 must retain the original argument index")
require("strcat(g_strBuffer, \"\\n- \");" in LEGACY and
        "strcat(g_strBuffer, \", \");" in LEGACY and
        "strcat(g_strBuffer, \"\\n\");" in LEGACY,
        "legacy raw bullet, comma and final newline writes must remain")
for forbidden in ("PlayTownSceneAnimation", "ShowGovernorBox", "StopTownDialogSounds",
                  "g_pendingScreenFlash", "GiveMapPiece", "SpawnDeliveryMission"):
    require(forbidden not in BUILD, f"scene/gameplay action {forbidden} entered C02 formatter builder")

call = SOURCE.index("ShowGovernorDiplomacySummary(stats, atWarMask, enemies);")
box = SOURCE.index("ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);", call)
animation = SOURCE.index("PlayTownSceneAnimation(GOVERNOR_ANIM_WAR);", call)
require(call < animation < box,
        "the original war animation and box must remain after the completed text publication")

print("Governor C02 source contract passed")
