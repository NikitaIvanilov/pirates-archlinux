from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
GOVERNOR = (ROOT / "src/town/Governor.cpp").read_text(encoding="utf-8")
HARNESS = (ROOT / "linux/tests/formatter_package_3e_governor.cpp").read_text(encoding="utf-8")
CMAKE = (ROOT / "linux/tests/CMakeLists.txt").read_text(encoding="utf-8")
LEDGER = (ROOT / "docs/formatter-package-3-inventory.md").read_text(encoding="utf-8")
IMPLEMENTATION = (ROOT / "docs/formatter-package-3e-governor-blockade-trader.md").read_text(encoding="utf-8")


def extract_braced(source: str, opening: int) -> str:
    depth = 0
    for offset in range(opening, len(source)):
        if source[offset] == "{":
            depth += 1
        elif source[offset] == "}":
            depth -= 1
            if depth == 0:
                return source[opening + 1 : offset]
    raise AssertionError("unclosed C++ block")


def extract_function(source: str, declaration: str) -> str:
    start = source.index(declaration)
    return extract_braced(source, source.index("{", start))


class GovernorG3E15SourceContract(unittest.TestCase):
    def test_only_audited_branch_is_extracted(self):
        helper = extract_function(GOVERNOR, "static bool ShowGovernorBlockadeTraderOffer(")
        self.assertIn("SpawnShip(cityIndex, ST_Brig)", helper)
        self.assertIn("SpawnTradeShip(cityIndex)", helper)
        self.assertIn("rand() % s_governorShipTiers * s_governorShipClasses + ST_CoastalBarque", helper)
        speak_start = GOVERNOR.index("void SpeakToLeader(")
        speak_end = GOVERNOR.index("fencingMaster:", speak_start)
        speak = GOVERNOR[speak_start:speak_end]
        for condition in (
            "g_player.allegiance == stats.nation",
            "GetRoughDistanceBetweenCities(enemyCity, cityIndex) > s_governorBlockadeMinDistance",
            "(stats.flags & CF_HasPort)",
            "ShowGovernorBlockadeTraderOffer(cityIndex, enemyCity, stats);",
        ):
            self.assertIn(condition, speak)

    def test_snapshots_and_typed_argument_order(self):
        helper = extract_function(GOVERNOR, "static bool ShowGovernorBlockadeTraderOffer(")
        ship_snapshot = helper.index("const NameRecord shipNameSnapshot = g_sTmpShipName")
        self.assertLess(helper.index("GetShipName(shipIndex)"), ship_snapshot)
        self.assertLess(ship_snapshot, helper.index("brigNotice.SetTokens"))
        self.assertLess(helper.index("const NameRecord cityNameSnapshot"), helper.index("brigNotice.SetTokens"))
        self.assertLess(helper.index("const int nationalitySnapshot = (int)enemy.nation"), helper.index("brigNotice.SetTokens"))
        trader_snapshot = helper.index("const int nationalitySnapshot = (int)trader.nation")
        self.assertLess(helper.index("trader.stock.normal.gold += (short)(gold + s_governorTraderGold)"), trader_snapshot)
        self.assertLess(trader_snapshot, helper.index("traderSighting.SetTokens"))
        self.assertRegex(helper, r"brigNotice\.SetTokens\(source,\s*\{\s*shipNameArgument,\s*TownUtf8Chain::Argument::Name\(cityNameSnapshot\),\s*TownUtf8Chain::Argument::ListIndex\(static_cast<std::size_t>\(nationalitySnapshot\)\)\s*\}")
        self.assertRegex(helper, r"traderSighting\.SetTokens\(source,\s*\{\s*nationalityArgument,\s*TownUtf8Chain::Argument::ListIndex\(static_cast<std::size_t>\(shipTypeSnapshot\)\)\s*\}")

    def test_fallbacks_are_independent_and_text_only(self):
        helper = extract_function(GOVERNOR, "static bool ShowGovernorBlockadeTraderOffer(")
        callbacks = []
        for match in re.finditer(r"\[[^\]]+\]\s*\{", helper):
            callbacks.append(extract_braced(helper, helper.index("{", match.start())))
        self.assertEqual(len(callbacks), 2)
        for callback in callbacks:
            self.assertEqual(callback.count("g_textFormatter.SetText("), 1)
            self.assertNotRegex(callback, r"\b(rand|SpawnShip|SpawnTradeShip|GetShipName|GetCityNearShip|MoveShip|SetMessagePicture)\s*\(")
            self.assertNotRegex(callback, r"\b(g_gameFlags|g_cityLastShipTicks|SF_TippedOff|GF_PassingTime)\b")
        self.assertEqual(helper.count("TownUtf8Chain brigNotice;"), 1)
        self.assertEqual(helper.count("TownUtf8Chain traderSighting;"), 1)
        self.assertEqual(helper.count("g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay"), 2)
        self.assertIn("brigNotice.Wrap(40, 0);", helper)
        self.assertIn("brigNotice.Publish();", helper)
        self.assertIn("traderSighting.Wrap(40, 0);", helper)
        self.assertIn("traderSighting.Publish();", helper)
        self.assertIn("WordWrap(40, 0);", helper)

    def test_gameplay_and_presentation_remain_outside_callbacks(self):
        helper = extract_function(GOVERNOR, "static bool ShowGovernorBlockadeTraderOffer(")
        for operation in (
            "GetCityNearShip(shipIndex)", "SetMessagePicture(",
            "g_cityLastShipTicks[cityIndex] = g_elapsedGameTicks",
            "g_gameFlags |= GF_PassingTime", "MoveShip(shipIndex)",
            "g_gameFlags &= ~GF_PassingTime",
            "PlayTownSceneAnimation(GOVERNOR_ANIM_PLUCK_PRIZES)",
            "ShowGovernorBox(g_hudWidth / 4, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT)",
            "StopTownDialogSounds()", "g_tavernHighlightMask = s_governorHighlightProps",
        ):
            self.assertIn(operation, helper)
        self.assertLess(helper.index("traderSighting.SetTokens"), helper.index("g_cityLastShipTicks[cityIndex]"))
        self.assertLess(helper.index("g_cityLastShipTicks[cityIndex]"), helper.index("MoveShip(shipIndex)"))
        self.assertLess(helper.index("MoveShip(shipIndex)"), helper.index("traderSighting.Publish()"))

    def test_production_linkage_scenarios_and_ledger(self):
        self.assertIn("$" + "{ROOT}/src/game/ShipSpawn.cpp", CMAKE)
        self.assertIn("$" + "{ROOT}/src/game/CityEconomy.cpp", CMAKE)
        self.assertIn("$" + "{ROOT}/src/sailing/ShipNavigation.cpp", CMAKE)
        for scenario in (
            "g3e15_russian_text", "g3e15_difficulty_boundaries",
            "g3e15_trader_class_coverage", "g3e15_spawn_failure",
            "g3e15_non_russian_legacy", "g3e15_pirate_day_legacy",
            "g3e15_o40_fallback_parity", "g3e15_o41_fallback_parity",
        ):
            self.assertIn(scenario, CMAKE)
            self.assertIn(scenario, HARNESS)
        self.assertIn("G3E-15", LEDGER)
        self.assertIn("37", IMPLEMENTATION)
        self.assertIn("46", IMPLEMENTATION)


if __name__ == "__main__":
    unittest.main()
