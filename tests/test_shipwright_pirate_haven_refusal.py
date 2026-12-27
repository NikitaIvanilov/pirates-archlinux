from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
source = (root / "src/town/Shipwright.cpp").read_text(encoding="utf-8")

helper_match = re.search(r"bool ShowPirateHavenRefusal\(.*?\n\}", source, re.DOTALL)
assert helper_match, "the production refusal helper must remain in Shipwright.cpp"
helper = helper_match.group(0)

assert "g_bPirateHavenRelations" in helper
assert "g_cityStats[cityIndex].nation != NAT_Pirate" in helper
assert helper.index("g_player.favorWithNations[NAT_Pirate] < HAVEN_HOSTILE_FAVOR_BELOW") < helper.index(
    "HasHavenCaptainGrudge(cityIndex)"
), "PirateHunter must retain priority over the resident-captain grudge"
assert "else if (HasHavenCaptainGrudge(cityIndex))" in helper
assert "PublishShipwrightRefusalText(refusal, bufferCapacity)" in helper
assert "WordWrap(48, 0)" in helper
assert re.search(
    r'ShowMessageBox\(g_hudWidth / 16, g_hudHeight / 16, "", 0, MESSAGE_BOX_NO_TIMEOUT, '
    r'drawScene, NULL,\s*-1, false, false\)',
    helper,
), "MessageBox arguments must remain unchanged"

publish_match = re.search(r"bool PublishShipwrightRefusalText\(.*?\n\}", source, re.DOTALL)
assert publish_match, "the refusal formatter/publication helper must exist"
publish = publish_match.group(0)
assert "g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay" in publish
assert "TryFormatUtf8LiteralToBuffer(" in publish
assert "g_textFormatter.SetText(refusal)" in publish, "fallback must replay the selected refusal unchanged"

run_start = source.index("void Shipwright::Run()")
next_method = source.find("\nvoid Shipwright::", run_start + len("void Shipwright::Run()"))
assert next_method != -1, "the Shipwright::Run() body must end before the next Shipwright method"
run_body = source[run_start:next_method]
guard = "if constexpr (!FormatterPackage3A::Headless)"
call = "ShowPirateHavenRefusal(m_cityIndex, DrawShipwrightScene)"
assert guard in run_body and call in run_body, "Run must call the helper in its non-Headless branch"
guard_pos = run_body.index(guard)
call_pos = run_body.index(call)
return_pos = run_body.index("return;", call_pos)
legend_pos = run_body.index("Package3APadLegendScope legend", call_pos)
loop_pos = run_body.index("for (;;)", call_pos)
assert guard_pos < call_pos < return_pos < legend_pos < loop_pos, (
    "a shown refusal must return before the pad legend and interactive shipyard loop"
)

print("Shipwright pirate-haven refusal source contract: non-Headless guard, priority, fallback and early return verified.")
