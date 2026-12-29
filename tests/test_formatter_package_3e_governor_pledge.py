#!/usr/bin/env python3
"""Source contract for Governor O36's typed UTF-8 migration."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
GOVERNOR = (ROOT / "src/town/Governor.cpp").read_text(encoding="utf-8")
TESTS = (ROOT / "linux/tests/formatter_package_3e_governor.cpp").read_text(encoding="utf-8")

label = "nearestEnemy:\n#ifdef PIRATES_MODERN"
start = GOVERNOR.index(label)
end = GOVERNOR.index("// A new privateer", start)
block = GOVERNOR[start:end]

gate = "if (IsFixEnabled(FIX_AllegiancePledge) && CanPledgeAllegiance(stats.nation))"
assert block.count(gate) == 1, "O36 must retain the original one-time eligibility gate"
assert block.count("CanPledgeAllegiance(stats.nation)") == 1, "fallback must not re-evaluate pledge eligibility"

for required in (
    "const int rankSnapshot = RankWith(stats.nation);",
    "const NameRecord playerNameSnapshot = g_playerName;",
    "const int nationalitySnapshot = (int)stats.nation;",
    "GovernorRankArgument(rankSnapshot)",
    "Utf8FormatName::TryCreate(playerNameSnapshot)",
    "GovernorNationalityArgument(nationalitySnapshot)",
    "pledgeText.SetTokens(s_governorAllegiancePledgeText",
    "pledgeText.Wrap(48, 0);",
    "pledgeText.Publish();",
):
    assert required in block, f"missing O36 typed-chain requirement: {required}"

ordered = [
    "pledgeText.SetTokens",
    "rankArgument, playerNameArgument, nationalityArgument",
    "pledgeText.Wrap(48, 0);",
    "pledgeText.Publish();",
    "PlayTownSceneAnimation(GOVERNOR_ANIM_AT_PEACE);",
    "g_pendingScreenFlash = s_governorBoxAnchor;",
    "ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT)",
    "g_player.allegiance = stats.nation;",
    "RedressTownScenePlayer(cityIndex, -1);",
    "StopTownDialogSounds();",
]
positions = [block.index(item) for item in ordered]
assert positions == sorted(positions), "O36 argument order, publication or side-effect order changed"
assert "g_textFormatter.SetText(s_governorAllegiancePledgeText," in block
assert "WordWrap(48, 0);" in block, "legacy O36 path must keep WordWrap(48, 0)"
legacy = block[block.index("} else {", block.index("pledgeText.Publish();")):]
assert "g_textFormatter.SetText(s_governorAllegiancePledgeText," in legacy
assert "WordWrap(48, 0);" in legacy

callback = re.search(
    r"pledgeText\.SetTokens\(s_governorAllegiancePledgeText,\s*\{.*?\},\s*"
    r"\[rankSnapshot, playerNameSnapshot, nationalitySnapshot\]\s*\{(.*?)\}\);",
    block,
    re.S,
)
assert callback, "O36 must have one explicit whole-message legacy callback"
callback_body = callback.group(1)
assert "g_textFormatter.SetText(s_governorAllegiancePledgeText" in callback_body
for forbidden in (
    "CanPledgeAllegiance",
    "ShowGovernorBox",
    "g_player.allegiance",
    "RedressTownScenePlayer",
    "PlayTownSceneAnimation",
    "StopTownDialogSounds",
):
    assert forbidden not in callback_body, f"O36 fallback callback must not replay side effects: {forbidden}"

for scenario in (
    "g3e_o36_russian_accept",
    "g3e_o36_russian_decline",
    "g3e_o36_non_russian_legacy",
    "g3e_o36_pirate_day_legacy",
    "g3e_o36_feature_disabled",
    "g3e_o36_current_allegiance_ineligible",
    "g3e_o36_no_rank_ineligible",
    "g3e_o36_higher_rank_ineligible",
    "g3e_o36_higher_favor_ineligible",
    "g3e_o36_whole_message_fallback",
):
    assert scenario in TESTS, f"missing production-linked O36 scenario: {scenario}"
assert "GovernorTestRunSpeakToLeaderPledge" in TESTS
print("Governor O36 typed UTF-8 source contract: OK")
