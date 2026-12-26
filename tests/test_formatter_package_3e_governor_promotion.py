from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "src/town/Governor.cpp").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(message)


def body_after(signature: str) -> str:
    start = SOURCE.index(signature)
    opening = SOURCE.index("{", start)
    depth = 0
    for position in range(opening, len(SOURCE)):
        if SOURCE[position] == "{":
            depth += 1
        elif SOURCE[position] == "}":
            depth -= 1
            if depth == 0:
                return SOURCE[opening + 1:position]
    raise SystemExit(f"unclosed C++ function body: {signature}")


lead = body_after("static void SetGovernorPromotionAnnouncement(")
suffix = body_after("static void AppendGovernorPromotionRankBonus(")
require("text.SetTokens(s_governorPromotionAnnouncement, {nationality, rank}" in lead,
        "O32 must be one typed SetTokens fragment in NATIONALITY, RANK order")
require("[nationalityIndex, rankIndex]" in lead and
        "g_textFormatter.SetText(s_governorPromotionAnnouncement,\n                                               nationalityIndex, rankIndex)" in lead,
        "O32 fallback must use value snapshots and only replay the legacy text operation")
require("text.AppendTokens(s_governorPromotionRankBonus, {rankBonus, nationality}" in suffix,
        "O33 must be one typed AppendTokens fragment in RANKBONUS, NATIONALITY order")
require("[rankBonusIndex, nationalityIndex]" in suffix and
        "g_textFormatter.AppendText(s_governorPromotionRankBonus,\n                                                     rankBonusIndex, nationalityIndex)" in suffix,
        "O33 fallback must use value snapshots and only replay the legacy append")
for forbidden in (
    "g_player.promotions", "promotionCities", "playerFavor", "RedressTownScenePlayer",
    "QueuePlaySound2D", "promotionsEarned", "allegiance", "CF_PromotedThisVisit",
    "AddLogEvent", "g_player.morale", "PlayTownSceneAnimation", "StopTownDialogSounds"
):
    require(forbidden not in lead and forbidden not in suffix,
            f"gameplay side effect leaked into a C06 formatter callback: {forbidden}")

require("if (index < 0 || index >= 8)" in SOURCE,
        "NATIONALITY must validate its eight-entry token domain before unsigned conversion")
require(SOURCE.count("if (index < R_None || index > R_Duke)") == 2,
        "RANK and RANKBONUS must both validate the ten-entry rank domain")
require(SOURCE.count("TownUtf8Chain promotionText;") == 1,
        "only C06 may create a Governor UTF-8 chain")
require("if (useUtf8Promotion) {\n        promotionText.Wrap(48, 0);\n        promotionText.Publish();" in SOURCE,
        "C06 must wrap and publish the complete chain before the original consumer")
require("const bool useUtf8Promotion = g_textFormatter.m_language == LANGUAGE_RUSSIAN;" in SOURCE,
        "only Russian may use the Governor promotion UTF-8 staging path")

promotion = body_after("static bool CompleteGovernorPromotion(")
side_effects = {
    "promotion increment": "g_player.promotions[stats.nation]++;",
    "promotion city": "g_player.promotionCities[stats.nation] =",
    "town favor": "town.playerFavor++;",
    "town redress": "RedressTownScenePlayer(cityIndex, -1);",
    "fame sound": "QueuePlaySound2D(S2D_Generic_FameSting",
    "top-pirate promotion counter": "g_topPirates[0].promotionsEarned++;",
    "allegiance": "g_player.allegiance = stats.nation;",
    "promoted-this-visit flag": "CF_PromotedThisVisit",
    "promotion animation": "PlayTownSceneAnimation(",
    "message box": "ShowGovernorBox(",
    "dialog sound stop": "StopTownDialogSounds();",
    "promotion event": "AddLogEvent(LE_PlayerGotPromoted",
    "morale": "g_player.morale++;",
}
for label, text in side_effects.items():
    require(promotion.count(text) == 1, f"{label} must remain exactly once in the production C06 path")

require(promotion.index("g_player.promotions[stats.nation]++;") <
        promotion.index("SetGovernorPromotionAnnouncement("),
        "rank must be snapshotted after the original promotion increment")
require(promotion.index("SetGovernorPromotionAnnouncement(") <
        promotion.index("g_player.promotionCities[stats.nation] =") <
        promotion.index("AppendGovernorPromotionRankBonus("),
        "O32, city assignment and O33 must retain their original source order")

require(SOURCE.count("CompleteGovernorPromotion(stats, town, cityIndex)") == 2,
        "the live SpeakToLeader path must call the extracted C06 production owner in both build variants")
raw_seam = body_after("bool GovernorTestFormatPromotionText(")
require("SetGovernorPromotionAnnouncement(text, true, nationalityIndex, rankIndex)" in raw_seam and
        "AppendGovernorPromotionRankBonus(text, true, rankBonusIndex, nationalityIndex)" in raw_seam,
        "raw-chain test seam must reuse the production O32/O33 formatter helpers")
require("text.Publish()" in raw_seam and "text.Wrap(" not in raw_seam,
        "raw-chain test seam must publish unwrapped bytes to assert O32's exact trailing space")

test_seam = body_after("bool GovernorTestRunPromotion(int cityIndex, int failOperation)")
require(test_seam.count("CompleteGovernorPromotion(g_cityStats[cityIndex], g_cities[cityIndex], cityIndex)") == 1,
        "the production-linked test seam must invoke the same C06 gameplay owner")
require("g_player.promotions" not in lead and "g_player.promotions" not in suffix,
        "the formatter callbacks must not own or replay the promotion increment")

print("Governor C06 source contract: O32/O33 only; full production owner retains one-shot gameplay actions.")
