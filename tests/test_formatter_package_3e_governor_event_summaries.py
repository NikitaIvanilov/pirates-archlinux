#!/usr/bin/env python3
"""Supplementary source contract for Governor C03/C04 event summaries O19-O28."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GOVERNOR = (ROOT / "src/town/Governor.cpp").read_text(encoding="utf-8")
ADAPTER = (ROOT / "src/town/TavernUtf8Chain.h").read_text(encoding="utf-8")
EVENT_LOG = (ROOT / "src/game/EventLog.cpp").read_text(encoding="utf-8")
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
    "static int SelectGovernorPleasedEventIndexes",
    "void SpeakToLeader(int cityIndex)",
)

# The accepted selection boundaries and order are explicit and shared by production/tests.
require("event > g_logEventCount - s_governorPleasedEvents" in SELECTORS,
        "C03 must keep the original 15-entry strict lower boundary")
require("event > g_logEventCount - s_governorOffendedEvents" in SELECTORS,
        "C04 must keep the original 16-entry/15-candidate strict lower boundary")
require("event <= 0 || accepted >= maxAccepted" in SELECTORS,
        "both selectors must stop before index zero and after the accepted-event limit")
require("(g_eventLog[event].pleased & (1 << nation))" in SELECTORS,
        "C03 must filter by the Governor nation pleased bit")
require("(told == -1 || g_eventLog[event].type != g_eventLog[told].type ||" in SELECTORS and
        "g_eventLog[event].arg1 != g_eventLog[told].arg1)" in SELECTORS,
        "C03 duplicate suppression must compare only type/arg1 with the last accepted event")
require("told = event;" in SELECTORS and "arg2" not in SELECTORS,
        "C03 told is updated only on acceptance and arg2 is ignored")
require("g_eventLog[event].offended & (1 << nation)" in SELECTORS and
        "told" not in SELECTORS[SELECTORS.index("static int SelectGovernorOffendedEventIndexes"):],
        "C04 must use the offended bit without duplicate suppression")

# Exactly one production event-description owner; no duplicated event switch in Governor.cpp.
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

# Fallback callbacks are text-only; selection, description dispatch, and game actions stay outside.
require("m_chain.SetLiteral(source, [legacySource] { g_textFormatter.SetText(legacySource); });" in ADAPTER,
        "literal SetText fallback must replay only the formatter operation")
require("m_chain.AppendLiteral(source, [legacySource] { g_textFormatter.AppendText(legacySource); });" in ADAPTER,
        "literal AppendText fallback must replay only the formatter operation")
for forbidden in (
    "SelectGovernorPleasedEventIndexes(", "SelectGovernorOffendedEventIndexes(",
    "DescribeLogEvent(", "PlayTownSceneAnimation(", "ShowGovernorBox(",
    "StopTownDialogSounds(", "g_player.favorWithNations",
):
    # The only helper invocations in the owner are the one-time selected path, never callbacks.
    require(forbidden not in section(C03_C04, "SetGovernorEventSummaryLeadIn", "unsigned char rank"),
            f"the formatter setup helpers must not contain a side effect or scan: {forbidden}")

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

# Runtime coverage must go through SpeakToLeader and the real Governor box seam.
require("GovernorTestRunSpeakToLeaderEventSummaries(0, failOperation)" in RUNTIME,
        "production-linked scenarios must invoke the actual SpeakToLeader entry point")
require("TestGovernorEventSummarySelection" in RUNTIME and
        "TestGovernorC03RunOnAndWindow" in RUNTIME and
        "TestGovernorC04DuplicateAndWarning" in RUNTIME and
        "TestGovernorSummaryFallback" in RUNTIME,
        "runtime suite must cover selectors, real C03/C04 output and fallback parity")

print("Governor C03/C04 O19-O28 source contract passed")
