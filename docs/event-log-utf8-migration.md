# EventLog logbook entries: UTF-8 migration

## Scope

This change migrates the formatter sequence inside `FormatLogbookEntry()` in
`src/game/EventLog.cpp` to the typed UTF-8 formatter path. It covers the
single date-prefix `SetText` and all 74 event-fragment `AppendText` calls
(75 formatter operations total).

The event switch, branch conditions, original format strings and arguments,
importance updates, and gameplay-side calculations are kept in place. In
particular, the top-pirate `GetClosestCity()` query is evaluated once while
building its event fragment; a text fallback does not re-run the function.

No other EventLog functions, log-entry storage, save data, localization
catalogue, migration ledger, or CMake test registration are changed.

## UTF-8 gate

The staged path is selected only in a `PIRATES_MODERN` build when all of the
following are true:

- the active language is Russian;
- Pirate Day mode is off;
- `g_textFormatter.m_stringTable` is non-null; and
- the loaded table reports `IsUtf8Catalogue()`.

All other configurations keep the original direct `g_textFormatter`
operations in their existing source order.

## Formatting and publication

The gated path collects the date prefix and selected event fragment through
`TavernUtf8Chain`. Typed arguments are derived from the token in each original
format string: numeric values, validated list indices, characters, and
validated `NameRecord` values use the existing typed argument bridge.
Authoritative UTF-8 city names are read through the existing UTF-8 name store;
other legacy name records must pass the existing CP1251-to-UTF-8 conversion.

Tokenized fragments use `TextFormatter::FormatUtf8()`; token-free fragments
use `FormatUtf8Literal()`. Russian catalogue lookup continues through the
production UTF-8 `StringTable::LookupUtf8()` path.

The record is published once, after the event switch, through
`PublishAndReset()`. Staging and publication use the existing bounded
`TownUtf8Chain` buffer helpers, which validate the resulting UTF-8 and reserve
space for a terminating NUL.

## Failure behavior

The chain retains the exact legacy format string and captured arguments for
each formatter operation. If any typed conversion, catalogue lookup, UTF-8
validation, or bounded-buffer operation fails, the chain replays the complete
legacy `SetText` / `AppendText` sequence in its original order. It does not
publish a partial UTF-8 record and does not repeat the event switch or its
gameplay-side calculations.

The legacy gate also covers a missing string table, a non-UTF-8 catalogue,
non-Russian languages, and Pirate Day mode.

## Regression coverage

`tests/test_event_log_utf8_migration.py` extracts and compiles the production
`FormatLogbookEntry()` definition together with the production
`TextFormatter::FormatUtf8()`, `FormatUtf8Literal()`,
`StringTable::LookupUtf8()`, UTF-8 primitives, name conversion helper, and
the existing `TavernUtf8Chain` / `TownUtf8Chain` headers. Test doubles are
limited to surrounding engine state and the legacy formatter sink.

The harness exercises event categories and variants, translated date and
event text, UTF-8 city-name insertion, the literal-only path, each gate
condition, first- and later-fragment failures, atomic legacy replay, preserved
importance values, and single evaluation of `GetClosestCity()`. A source
contract also asserts that exactly one `SetText` and 74 `AppendText`
operations are covered.

Run the dedicated harness with:

```sh
python tests/test_event_log_utf8_migration.py
```

The repository CI additionally runs full Python test discovery, the Linux
build, and native CTest. This document does not claim interactive in-game
visual verification.
