#!/usr/bin/env python3
"""Source and CTest contract for Governor O77-O82 diplomatic mission chains."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "src/town/Governor.cpp").read_text(encoding="utf-8")
HARNESS = (ROOT / "linux/tests/formatter_package_3e_governor.cpp").read_text(encoding="utf-8")
CMAKE = (ROOT / "linux/tests/CMakeLists.txt").read_text(encoding="utf-8")

CASES = (
    "g3e_o77_o82_c12_russian",
    "g3e_o77_o82_c13_russian",
    "g3e_o77_o82_c12_non_russian_legacy",
    "g3e_o77_o82_c13_non_russian_legacy",
    "g3e_o77_o82_c12_pirate_day_legacy",
    "g3e_o77_o82_c13_pirate_day_legacy",
    "g3e_o77_o82_c12_first_fallback",
    "g3e_o77_o82_c12_middle_fallback",
    "g3e_o77_o82_c12_arrival_fallback",
    "g3e_o77_o82_c12_choices_fallback",
    "g3e_o77_o82_c13_first_fallback",
    "g3e_o77_o82_c13_middle_fallback",
    "g3e_o77_o82_c13_arrival_fallback",
    "g3e_o77_o82_c13_choices_fallback",
)


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def function_body(source, signature):
    start = source.index(signature)
    opening = source.index("{", start)
    depth = 0
    quote = None
    escaped = False
    line_comment = False
    block_comment = False
    i = opening
    while i < len(source):
        char = source[i]
        nxt = source[i + 1] if i + 1 < len(source) else ""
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
                return source[opening : i + 1]
        i += 1
    raise AssertionError(f"unterminated function: {signature}")


HELPER = function_body(SOURCE, "static void BuildGovernorDiplomaticMissionText(")
TEST_HOOK = function_body(SOURCE, "int GovernorTestBuildDiplomaticMissionText(")
SPEAK_START = SOURCE.index("void SpeakToLeader(int cityIndex)")
MISSION_START = SOURCE.index("int recipient;", SPEAK_START)
MISSION_END = SOURCE.index("\n        }\n    }\n\nsayFarewell:", MISSION_START)
MISSION_OWNER = SOURCE[MISSION_START:MISSION_END]


def test_original_c12_c13_sources_and_typed_argument_order():
    require(
        '"The King has ordered me to dispatch an offer of peace to the @NATIONALITY city of @CITYNAME."' in HELPER,
        "O77 source literal must remain exact",
    )
    require(
        '"The King has ordered me to dispatch an ultimatum to the @NATIONALITY city of @CITYNAME which will surely lead to war with @NATION."' in HELPER,
        "O79 source literal must remain exact",
    )
    require(
        '" The offer will be carried by the @SHIPTYPE \'@SHIPNAME\'."' in HELPER
        and '" The ultimatum will be carried by the @SHIPTYPE \'@SHIPNAME\'."' in HELPER,
        "O78/O80 source literals must remain distinct",
    )
    require(
        "text.SetTokens(prefixSource, {nationalityArgument, cityArgument}" in HELPER,
        "C12 O77 must pass NATIONALITY then CITYNAME",
    )
    require(
        "text.SetTokens(prefixSource, {nationalityArgument, cityArgument, nationArgument}" in HELPER,
        "C13 O79 must pass NATIONALITY, CITYNAME, then NATION",
    )
    require(
        "text.AppendTokens(shipSource, {shipTypeArgument, shipNameArgument}" in HELPER,
        "O78/O80 must pass SHIPTYPE then SHIPNAME",
    )
    require(
        HELPER.count('text.AppendLiteral(arrivalSource,') == 1
        and HELPER.count('text.AppendLiteral(choicesSource,') == 1,
        "common O81/O82 fragments must each be appended exactly once",
    )
    require(
        HELPER.count("text.Wrap(58, 0);") == 1 and HELPER.count("text.Publish();") == 1,
        "the complete chain must wrap and publish once",
    )


def test_snapshots_and_mission_type_order():
    for snapshot in (
        "const int recipientSnapshot = recipient;",
        "const int shipTypeSnapshot = static_cast<int>(g_ships[shipIndex].type);",
        "const NameRecord shipNameSnapshot = g_sTmpShipName;",
        "const NameRecord cityNameSnapshot = g_cityNames[target];",
    ):
        require(snapshot in HELPER, f"missing immutable formatter snapshot: {snapshot}")
    snapshot_end = HELPER.index("const NameRecord cityNameSnapshot")
    require(snapshot_end < HELPER.index("text.SetTokens"),
            "all C12/C13 arguments must be snapshotted before formatter operations")
    mission_type = "mission.detailedType = peaceProposal ? MT_DeliverPeaceProposal : MT_DeliverUltimatum;"
    require(HELPER.count(mission_type) == 2,
            "mission detailedType must be assigned once in the typed and once in the direct-legacy path")
    require(
        HELPER.index("text.AppendTokens(shipSource") < HELPER.index(mission_type)
        < HELPER.index("text.AppendLiteral(arrivalSource"),
        "mission type assignment must stay between O78/O80 and common O81",
    )
    require(
        "const NameRecord shipNameSnapshot = g_sTmpShipName" in HELPER
        and "GetShipName(" not in HELPER,
        "the formatter helper must consume the SpawnDeliveryMission name snapshot without rerolling",
    )
    require(
        TEST_HOOK.count("SpawnDeliveryMission(") == 1
        and "GovernorTestDiplomaticMissionSpawnCalls" in SOURCE
        and "GovernorTestDiplomaticMissionSpawnCalls() == 1" in HARNESS,
        "the production-linked test seam must execute exactly one real delivery spawn before formatting",
    )


def test_fallback_is_atomic_and_text_only():
    for forbidden in (
        "rand(",
        "SpawnDeliveryMission(",
        "GetClosestCity(",
        "GetShipName(",
        "PlayTownSceneAnimation(",
        "ShowGovernorBox(",
        "StopTownDialogSounds(",
        "ShowShipRouteOnMap(",
        "g_pendingScreenFlash",
        "SF_FollowingPlayer",
        "g_gameFlags",
    ):
        require(forbidden not in HELPER, f"formatter helper/fallback must not own gameplay side effect {forbidden}")
    require(
        "g_textFormatter.SetText(" in HELPER and HELPER.count("g_textFormatter.AppendText(") >= 4,
        "the direct legacy path must retain original SetText/AppendText operations",
    )
    require(
        'g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay' in HELPER,
        "typed UTF-8 must be restricted to Russian Modern outside Pirate Day",
    )
    require(
        "s_governorDiplomaticMissionTestFailure == 1" in HELPER
        and "s_governorDiplomaticMissionTestFailure == 2" in HELPER
        and "s_governorDiplomaticMissionTestFailure == 3" in HELPER
        and "s_governorDiplomaticMissionTestFailure == 4" in HELPER,
        "failure injection must cover prefix, ship fragment, arrival and choices independently",
    )
    require(
        "++s_governorDiplomaticMissionTestLegacyReplayCalls;" in HELPER,
        "test instrumentation must count each text-only fallback replay",
    )


def test_mission_selection_and_creation_remain_in_original_owner():
    for required in (
        "do {",
        "recipient = NAT_Spanish;",
        "recipient = rand() % (NAT_Dutch + 1);",
        "hunter = rand() % (NAT_Pirate + 1);",
        "RelationOf(hunter, stats.nation) != WP_War",
        "GetClosestCity(stats.xPosLo, stats.yPosLo, 1 << recipient, ANY_DISTANCE,",
        "SpawnDeliveryMission(cityIndex, target, rand() % 2 != 0 ? ST_MailRunner : ST_RoyalSloop,",
        "town.escortOrAttackMission = mission;",
        "BuildGovernorDiplomaticMissionText(g_missions[mission], recipient, target, shipIndex, peaceProposal);",
    ):
        require(required in MISSION_OWNER, f"production mission generation lost operation: {required}")
    require(
        MISSION_OWNER.count("SpawnDeliveryMission(") == 1
        and MISSION_OWNER.count("BuildGovernorDiplomaticMissionText(") == 1,
        "one spawned mission must feed one C12/C13 formatter chain",
    )
    require(
        "GetShipName(shipIndex);" not in MISSION_OWNER,
        "Governor must not repeat the GetShipName already performed by SpawnDeliveryMission",
    )
    require(
        "GetShipName(shipIndex);" in (ROOT / "src/quest/DeliveryMissions.cpp").read_text(encoding="utf-8"),
        "SpawnDeliveryMission must remain the single production GetShipName owner",
    )
    require(
        MISSION_OWNER.index("recipient;") < MISSION_OWNER.index("hunter;")
        < MISSION_OWNER.index("GetClosestCity(") < MISSION_OWNER.index("SpawnDeliveryMission(")
        < MISSION_OWNER.index("BuildGovernorDiplomaticMissionText("),
        "recipient/hunter RNG, target selection and spawn must precede text formatting",
    )
    require(
        "if (RelationOf(stats.nation, g_cityStats[target].nation) == WP_War)" not in MISSION_OWNER,
        "the peace/ultimatum branch must be resolved once and delegated to the selected text chain",
    )


def test_production_linked_scenarios_and_ctest_placement():
    for case in CASES:
        require(case in HARNESS, f"missing production-linked harness scenario {case}")
        require(case in CMAKE, f"missing CTest registration {case}")
    target_start = CMAKE.index("add_executable(formatter_package_3e_governor_check")
    target_end = CMAKE.index("target_include_directories(formatter_package_3e_governor_check", target_start)
    target = CMAKE[target_start:target_end]
    require("${ROOT}/src/quest/DeliveryMissions.cpp" in target
            and "${ROOT}/src/quest/Missions.cpp" in target,
            "the focused Governor harness must link the real delivery spawn and mission allocator")
    require("int SpawnDeliveryMission(" not in HARNESS,
            "the focused Governor harness must not replace the production spawn with a stub")
    require(
        "GovernorTestBuildDiplomaticMissionText" in HARNESS
        and "ExpectedGovernorDiplomaticMissionUtf8" in HARNESS
        and "ExpectedGovernorDiplomaticMissionLegacy" in HARNESS,
        "harness must exercise the production formatter helper and independent UTF-8/legacy oracles",
    )
    marker = "# G3E Task 3: production-linked O77-O82 diplomatic mission text chains."
    start = CMAKE.index(marker)
    previous = CMAKE.index("g3e15_source_contract")
    following = CMAKE.index("# G3E-Opening:", start)
    require(previous < start < following,
            "Task 3 CTest registrations must follow G3E-15 and precede G3E-Opening")
    block = CMAKE[start:following]
    registered = tuple(re.findall(r"(?m)^\s+(g3e_o77_o82_[a-z0-9_]+)\s*$", block))
    require(registered == CASES, f"O77-O82 CTest scenario list mismatch: {registered!r}")
    require(
        "add_test(NAME game.formatter_package_3e.governor.g3e_o77_o82_source_contract" in block
        and "tests/test_formatter_package_3e_governor_o77_o82.py" in block,
        "the O77-O82 source contract must have its own CTest registration",
    )


if __name__ == "__main__":
    for test in (
        test_original_c12_c13_sources_and_typed_argument_order,
        test_snapshots_and_mission_type_order,
        test_fallback_is_atomic_and_text_only,
        test_mission_selection_and_creation_remain_in_original_owner,
        test_production_linked_scenarios_and_ctest_placement,
    ):
        test()
    print("Governor O77-O82 typed UTF-8 source and CTest contract: OK")
