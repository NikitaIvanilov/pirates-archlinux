#!/usr/bin/env python3
"""Supplementary source contract for Governor C03/C04 event summaries O19-O28."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GOVERNOR = (ROOT / "src/town/Governor.cpp").read_text(encoding="utf-8")
ADAPTER = (ROOT / "src/town/TavernUtf8Chain.h").read_text(encoding="utf-8")
EVENT_LOG = (ROOT / "src/game/EventLog.cpp").read_text(encoding="utf-8")
TOWN_CHAIN = (ROOT / "src/town/TownUtf8Chain.h").read_text(encoding="utf-8")
RUNTIME = (ROOT / "linux/tests/formatter_package_3e_governor.cpp").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def section(source: str, start: str, end: str) -> str:
    first = source.index(start)
    last = source.index(end, first)
    return source[first:last]


C03_C04 = section(
    GOVERNOR,
    "// What the player did lately that pleased the nation, and what offended it.",
    "// A letter of marque, or a promotion and an estate.",
)
SELECTORS = section(
    GOVERNOR,
    "static int SelectGovernorPleasedEventIndexes(int nation, int* selectedIndexes, int maxAccepted)\n{",
    "static void SetGovernorEventSummaryLeadIn(TavernUtf8Chain* text, const char* format, int failurePoint)\n{",
)

require("event > g_logEventCount - s_governorPleasedEvents" in SELECTORS,
        "C03 must keep the original 15-entry strict lower boundary")
require("event > g_logEventCount - s_governorOffendedEvents" in SELECTORS,
        "C04 must keep the original 16-entry/15-candidate strict lower boundary")
require("static const int s_governorMaxEventsTold = 2;" in GOVERNOR,
        "the production C03/C04 event limit must remain exactly two")
require(SELECTORS.count("event <= 0 || accepted >= maxAccepted") == 2,
        "both selectors must stop before index zero and after the accepted-event limit")
require("(g_eventLog[event].pleased & (1 << nation))" in SELECTORS,
        "C03 must filter by the Governor nation pleased bit")
require("(told == -1 || g_eventLog[event].type != g_eventLog[told].type ||" in SELECTORS and
        "g_eventLog[event].arg1 != g_eventLog[told].arg1)" in SELECTORS,
        "C03 duplicate suppression must compare only type/arg1 with the last accepted event")
require("told = event;" in SELECTORS and "arg2" not in SELECTORS,
        "C03 told is updated only on acceptance and arg2 is ignored")
C04_SELECTOR = SELECTORS[SELECTORS.index("static int SelectGovernorOffendedEventIndexes"):]
require("g_eventLog[event].offended & (1 << nation)" in C04_SELECTOR and
        "told" not in C04_SELECTOR,
        "C04 must use the offended bit without duplicate suppression")

require("DescribeLogEvent(eventIndex, text);" in GOVERNOR,
        "Governor must call the existing EventLog chain-aware overload")
require("void DescribeLogEvent(int eventIndex, TavernUtf8Chain* textChain)" in EVENT_LOG,
        "EventLog must remain the production description owner")
require("switch (g_eventLog[eventIndex].type)" not in GOVERNOR,
        "Governor must not duplicate the EventLog event-type switch")
require("DescribeGovernorEventSummaryEvent(" in C03_C04 and
        "pleasedEventIndexes[selected]" in C03_C04 and
        "offendedEventIndexes[selected]" in C03_C04,
        "each cached selected index must be formatted once")

# These callbacks replay only their original formatting operation.
require("m_chain.SetLiteral(source, [legacySource] { g_textFormatter.SetText(legacySource); });" in ADAPTER,
        "literal SetText fallback must replay only the formatter operation")
require("m_chain.AppendLiteral(source, [legacySource] { g_textFormatter.AppendText(legacySource); });" in ADAPTER,
        "literal AppendText fallback must replay only the formatter operation")
for forbidden in (
    "SelectGovernorPleasedEventIndexes", "SelectGovernorOffendedEventIndexes",
    "DescribeLogEvent", "PlayTownSceneAnimation", "ShowGovernorBox",
    "StopTownDialogSounds", "favorWithNations",
):
    require(forbidden not in ADAPTER,
            f"the adapter callbacks must remain text-only: {forbidden}")

require("pleasedChain->PublishAndReset();" in C03_C04,
        "O19/O20 must publish their overwrite when no pleased event qualifies")
require("offendedChain->PublishAndReset();" in C03_C04,
        "O26 must publish its overwrite when no offense qualifies")
require('AppendGovernorEventSummaryRaw(pleasedChain, ". ");' in C03_C04 and
        'AppendGovernorEventSummaryRaw(offendedChain, ". ");' in C03_C04,
        "the original run-on punctuation must remain a raw buffer operation")
require('AppendGovernorEventSummaryRaw(pleasedChain, "\\n");' in C03_C04,
        "the original O22 newline must remain at its source position")
require("standing <= 0" in C03_C04,
        "C04 must retain the existing non-positive standing guard")
require("pleasedChain->Wrap(52, 0)" in C03_C04 and
        "offendedChain->Wrap(52, 0)" in C03_C04,
        "both chains must retain WordWrap(52, 0)")
require("g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay" in C03_C04,
        "UTF-8 staging must remain Russian/non-Pirate-Day only")
require("g_player.favorWithNations[stats.nation] - required * g_promotionDifficulty" in C03_C04,
        "production standing calculation must remain in SpeakToLeader, outside fallback")

require("GovernorTestRunSpeakToLeaderEventSummaries(0, failOperation)" in RUNTIME,
        "production-linked scenarios must invoke the actual SpeakToLeader entry point")
require("TestGovernorEventSummarySelection" in RUNTIME and
        "TestGovernorC03RunOnAndWindow" in RUNTIME and
        "TestGovernorC03StandingRankBoundaries" in RUNTIME and
        "TestGovernorC03RussianEventLogFixedDescriptions" in RUNTIME and
        "TestGovernorC04DuplicateAndWarning" in RUNTIME and
        "TestGovernorSummaryFallback" in RUNTIME,
        "runtime suite must cover selectors, exact standing boundaries, Russian EventLog fixtures and fallback parity")
require("Isolated selector-algorithm test only" in RUNTIME and
        "not a production-path scenario" in RUNTIME,
        "the maxAccepted=3 A-B-A probe must be identified as selector-only, not production path")
require("CollapseWrappedWhitespace(run.boxes[i].text).find(normalizedDescription)" in RUNTIME,
        "Russian translated phrase checks must tolerate WordWrap line breaks")
require("LookupUtf8(keyHash, &translated)" in RUNTIME and
        "0xBD9DDCE1u" in RUNTIME and "0x16EC4580u" in RUNTIME and
        "0xFF0D462Au" in RUNTIME,
        "Russian EventLog fixtures must use the verified catalogue keys, not test-side descriptions")
require("RawTextForTesting" in ADAPTER and "RawTextForTesting" in TOWN_CHAIN and
        "CaptureGovernorEventSummaryRawBufferForTesting(pleasedChain)" in C03_C04 and
        "GovernorTestEventSummaryRawBuffer" in RUNTIME,
        "test-only instrumentation must capture the UTF-8 chain before WordWrap without changing the production path")

print("Governor C03/C04 O19-O28 source contract passed")
