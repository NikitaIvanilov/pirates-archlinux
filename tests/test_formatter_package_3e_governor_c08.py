#!/usr/bin/env python3
"""Static ownership/order contract for Governor jewelry chain C08 (O53-O58)."""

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


BUILD = function_body("static void BuildGovernorJewelryRequestText(")
OWNER = function_body("static void ShowGovernorJewelryRequest(")

# O53 through O58 remain distinct staged operations in source order.
ordered = [
    "text.SetTokens(source,",
    "text.AppendLiteral(source, [] {",
    "if (g_player.specialItems[IT_Jewelry] == 0)",
    "if (g_player.specialItems[IT_Jewelry] == 1)",
]
positions = []
cursor = 0
for fragment in ordered:
    position = BUILD.find(fragment, cursor)
    require(position >= 0, f"missing/out-of-order C08 fragment: {fragment}")
    positions.append(position)
    cursor = position + len(fragment)

token_call = "text.AppendTokens(source, {TownUtf8Chain::Argument::ListIndex(IT_Jewelry)}, [] {"
o56 = BUILD.find(token_call)
o57 = BUILD.find(token_call, o56 + len(token_call))
o58 = BUILD.find("text.AppendLiteral(source, [] {", o57 + len(token_call))
require(o56 >= 0 and o57 > o56 and o58 > o57,
        "APROP1, APROP2 and O58 must remain in their original order")
require(BUILD.count("text.AppendLiteral(source, [] {") == 3,
        "O54, O55 and O58 must remain three distinct AppendText-equivalent fragments")
require(BUILD.count(token_call) == 2,
        "O56/APROP1 and O57/APROP2 must remain separate typed ListIndex operations")
require("GovernorPackage3ERecordJewelryOperation(55)" in BUILD and
        "GovernorPackage3ERecordJewelryOperation(56)" in BUILD and
        "GovernorPackage3ERecordJewelryOperation(57)" in BUILD,
        "the test-only trace must observe the actual O55/O56/O57 production branches")
require("GovernorRankArgument(rankIndex), TownUtf8Chain::Argument::Name(g_playerName)" in BUILD,
        "O53 must use typed RANK then validated PCNAME arguments")
require("g_textFormatter.SetText(s_governorJewelryOpening, rankIndex, g_playerName);" in BUILD,
        "O53 fallback must retain original legacy argument order")

for source, call in (
    ("s_governorJewelryContinuation", "AppendText(s_governorJewelryContinuation)"),
    ("s_governorJewelryEmptyAnswer", "AppendText(s_governorJewelryEmptyAnswer)"),
    ("s_governorJewelryOneAnswer", "AppendText(s_governorJewelryOneAnswer, IT_Jewelry)"),
    ("s_governorJewelryTwoAnswer", "AppendText(s_governorJewelryTwoAnswer, IT_Jewelry)"),
    ("s_governorJewelryUmmmAnswer", "AppendText(s_governorJewelryUmmmAnswer)"),
):
    require(source in BUILD and call in BUILD,
            f"complete legacy C08 replay is missing original fragment {source}")

# Builder/callbacks may inspect the inventory, but never run an animation,
# screen action, choice, gameplay mutation or message box.
for forbidden in (
    "PlayTownSceneAnimation", "g_pendingScreenFlash", "romanceProgress",
    "playerFavor", "totalDanceScore", "g_sceneEndsBoxWait", "ShowGovernorBox",
):
    require(forbidden not in BUILD, f"gameplay/scene action {forbidden} entered a formatter callback")

# Keep the exact Russian/Pirate-Day gate and publication boundary.
require("g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay" in OWNER,
        "C08 must remain Russian-only and preserve !g_bTalkLikeAPirateDay")
require(OWNER.index("jewelryText.Wrap(56, 0);") <
        OWNER.index("jewelryText.Publish();") <
        OWNER.index("g_pendingScreenFlash = s_governorBoxAnchor;"),
        "C08 must WordWrap(56, 0) and publish before the original gameplay/choice actions")
require("WordWrap(56, 0);" in OWNER,
        "non-Russian/Pirate-Day path must retain the original WordWrap(56, 0)")
for count in (0, 1, 2):
    require(f"if (g_player.specialItems[IT_Jewelry] == {count})" in OWNER,
            f"the original inventory {count} condition must remain in the legacy route")

owner_order = [
    "g_pendingScreenFlash = s_governorBoxAnchor;",
    "PlayTownSceneAnimation(DAUGHTER_ANIM_RING_REQUEST);",
    "GovernorPackage3ECaptureJewelryBox(",
    "StopTownDialogSounds();",
    "if (choice == JEWELRY_CHOICE_GIVE && g_player.specialItems[IT_Jewelry] != 0)",
    "char jewelry = g_player.specialItems[IT_Jewelry];",
    "town.romanceProgress++;",
    "town.playerFavor++;",
    "town.totalDanceScore += jewelry * s_daughterJewelryDanceScore;",
    "g_player.specialItems[IT_Jewelry] = jewelry - 1;",
    "PlayTownSceneAnimation(DAUGHTER_ANIM_JEWELRY_GIVEN);",
]
positions = [OWNER.index(fragment) for fragment in owner_order]
require(positions == sorted(positions),
        "C08 choice, inventory, romance, favor, score and gift animation order changed")
require("town.totalDanceScore -= town.totalDanceScore / 10;" in OWNER,
        "the original non-GIVE score penalty must remain exactly once")

branch = SOURCE.index("if (romance == RP_DancedWell)")
branch_end = SOURCE.index("} else if (romance == RP_GaveJewelry)", branch)
branch_text = SOURCE[branch:branch_end]
require("ShowGovernorJewelryRequest(stats, town);" in branch_text,
        "RP_DancedWell must call the production C08 owner")
require("RP_GaveJewelry" not in branch_text,
        "C08 must not absorb or refactor neighboring C09")

print("Governor C08 source contract passed")
