# Governor event summaries — C03/C04 (O19–O28)

**Implementation scope:** C03 pleased-event/standing summary, O19–O25; C04 offended-event summary, O26–O28.  
**Production owner:** `SpeakToLeader(int cityIndex)` in `src/town/Governor.cpp`.  
**Audit authority:** `docs/formatter-package-3e-governor-audit.md`, §§5.2–5.3.  
**Shared event-description owner:** `DescribeLogEvent(int eventIndex, TavernUtf8Chain* textChain)` in `src/game/EventLog.cpp`, declared by `src/game/EventLog.h`.

## Operation ledger

| Operations | Source role | Publication/consumer |
|---|---|---|
| O19/O20 | Run-on and multiline C03 lead-in selected by `GovernorListsRunOn()` | Overwrites `g_strBuffer` before scanning, including an empty pleased list |
| O21 | Run-on-only conjunction before the second accepted pleased event | Text chain; never added in multiline mode |
| O22 | Positive-reputation suffix after at least one accepted pleased event | Appended only for a non-empty C03 result |
| O23/O24/O25 | Next-rank hint selected by the original standing thresholds | O23 when standing < -5; O24 when standing < -2; otherwise O25 for negative standing |
| O26 | Four-way C04 lead-in | Selected by run-on/multiline and whether C03 accepted events; overwrites the buffer before scanning |
| O27 | Run-on-only conjunction before the second accepted offense | Text chain; never added in multiline mode |
| O28 | Offense warning suffix | Appended only after at least one accepted offense |

## Event selection semantics

### C03 — pleased events (15-value lower-bound window; at most two accepted)

The production selector scans newest-first using the original strict condition:

`event > g_logEventCount - s_governorPleasedEvents`

`s_governorPleasedEvents` is 15. Because the loop uses a strict `> count - 15` comparison, the candidate indexes are `count - 1` through `count - 14` (14 possible indexes); `count - 15` is excluded. Index zero is also never inspected. The scan stops immediately after two accepted events. A candidate is eligible only when its `pleased` bit includes the current Governor nation.

The `told` value begins at `-1`. It changes only after an event is accepted. Duplicate suppression compares exactly `(type, arg1)` with the last accepted event. `arg2` is intentionally ignored. This is adjacent-to-the-last-accepted suppression, not global deduplication: an earlier key may be accepted again after a different event is accepted. An ineligible or duplicate candidate does not update `told`.

O21 is inserted immediately before the second accepted event only in run-on languages. The direct run-on period separator remains after all event descriptions. O22 and the O23/O24/O25 rank hint are appended only when at least one event was accepted. The original rank and standing calculations retain their source order and remain outside all formatter fallback callbacks.

### C04 — offended events (16 boundary; at most 15 candidate indexes and two accepted)

The production selector scans newest-first using:

`event > g_logEventCount - s_governorOffendedEvents`

`s_governorOffendedEvents` is 16. The strict lower boundary means that at most 15 candidate indexes are inspected (from `count - 1` through `count - 15`). Index zero is excluded, and the selector stops after two accepted offenses. Eligibility is solely the current Governor nation's `offended` bit. There is deliberately no `told`, duplicate comparison, or deduplication.

O26 preserves all four original lead-in variants. O27 is inserted before the second accepted offense only in run-on mode. O28 and its wrap/presentation boundary exist only when at least one offense was accepted. The enclosing `standing <= 0` guard is unchanged. With no accepted offense, the lead-in still overwrites the buffer, but no message box, flash, or sound-cleanup call is introduced.

## Description helper and fallback boundary

C03 and C04 cache their selected event indexes once, in newest-first order. Each selected index is passed once to the existing chain-aware EventLog overload:

`DescribeLogEvent(eventIndex, &textChain)`

That helper remains the sole owner of event-type descriptions, token arguments, dashed-line punctuation, and language-specific separators. Governor does not contain a second event-type switch.

The `TavernUtf8Chain` adapter records formatter text operations and direct raw-buffer literals. Its legacy callbacks replay only the matching original `SetText`/`AppendText` or `strcat` operation. Fallback does not re-run either selector, call `DescribeLogEvent` again, or repeat gameplay/presentation behavior. In particular, the rank/standing calculations, animation, flash, message-box calls, and `StopTownDialogSounds()` remain outside callbacks.

The adapter's literal SetText and AppendText overloads keep distinct legacy semantics: O19/O20/O26 use the original SetText callback; O28 uses the original AppendText callback. Raw punctuation is staged through the raw-literal adapter so its fallback is still the original `strcat`, not a formatter call.

## Buffer and publication behavior

- O19/O20 overwrite `g_strBuffer` even if C03 selects no events. The UTF-8 chain is explicitly published/reset for this empty-list case without wrapping or showing a box.
- C03's raw run-on `. ` separator and final `\\n` retain their original positions. The `\\n` remains immediately before animation and `WordWrap(52, 0)`.
- O26 overwrites `g_strBuffer` whenever `standing <= 0`, even if C04 selects no offenses. That empty chain is published/reset without a box or wrap.
- C04's run-on `. ` remains a raw buffer append; O28 remains a formatter AppendText operation. The original `WordWrap(52, 0)`, flash, message-box consumer, and sound cleanup occur only when an offense was accepted.
- No caller buffer is cleared to conceal an empty list. The original overwrite/carry-forward behavior remains the owner contract.

## Locale behavior

The typed UTF-8 event-summary chains are selected only for Russian when Pirate Day is inactive. Other locales and Pirate Day continue to use the original synchronous legacy formatter path. No localization/catalogue rows or resource files are changed by this migration.

## Production-linked test coverage

The existing `formatter_package_3e_governor_check` target calls the real `SpeakToLeader` entry point. A narrow test-only stop seam captures the post-summary buffer and the count of calls that reached the existing Governor message-box consumer; it does not duplicate the event-selection conditions.

The CTest scenarios cover:

- C03 newest-first ordering, pleased-bit filtering, strict `count - 15` boundary (runtime proves `count - 14` is eligible and `count - 15` is excluded with the two-event limit), index-zero exclusion, two-event cap, ignored `arg2`, skipped candidates, last-accepted-only suppression, and repeated keys after an intervening accepted event.
- O19/O20 run-on and multiline forms; O21 placement; exact punctuation; O22 presence; O23/O24/O25 standing branches; `WordWrap(52, 0)`.
- C04 all four O26 lead-ins, the 16-boundary/15-candidate window, index-zero exclusion, two-event cap, duplicate offenses, O27 placement, O28 only with offenses, and the positive-standing guard.
- Empty-list buffer overwrites with no new summary message box; successful Russian/non-Pirate-Day typed C03 and C04 publication with exact translated lead-ins; no summary wrap, box, animation, flash, or sound-cleanup effects.
- First/middle/last failure points in both chains, complete fallback text parity against the legacy formatter and wrap path, and unchanged gameplay/presentation snapshots.

### Task 3 oracle closure

- Added fixed Russian `LE_PlayerCapturedVillain` (type 39) fixtures for `arg1=40/41/42` with `arg2=0`, `arg3=0`. Expected text is read from the active validated Russian `StringTable` by the verified keys `BD9DDCE1`, `16EC4580`, and `FF0D462A`; the test does not copy EventLog descriptions or duplicate the EventLog switch.
- Added exact C03 standing/rank boundary cases: standing `-5` selects O24, `-2` selects O25, `0` omits all three rank suffixes, and `R_Duke` with negative standing also omits O23/O24/O25. The earlier representative `-6/-3/-1` branch coverage remains.
- The A-B-A `maxAccepted=3` case is explicitly an isolated selector-algorithm probe. It does not model production `SpeakToLeader`, whose fixed accepted-event limit remains two.

The two new exact CTest names are:

- `game.formatter_package_3e.governor.g3e_c03_standing_rank_boundaries`
- `game.formatter_package_3e.governor.g3e_c03_russian_eventlog_fixed_descriptions`

The second scenario invokes the real `SpeakToLeader` path, which selects the event and calls the production `DescribeLogEvent(int, TavernUtf8Chain*)` overload. It asserts the raw staged Russian text and the actual UTF-8 message-box consumer output for all three fixed payloads.

### Raw and wrapped buffer evidence

The harness can capture raw text without changing production behavior. A read-only accessor and snapshot copy are compiled only under `PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING`; the copy is taken from the successful staged UTF-8 chain immediately before `Wrap(52, 0)`. The consumer text is captured independently at the existing Governor message-box seam and is asserted equal to `WordWrap(52, 0)` applied to the raw snapshot. These accessors and the extra copy are absent from ordinary production builds.

This raw snapshot applies to successfully staged Russian chains that reach the wrap boundary. Empty-list `PublishAndReset`, non-Russian/Pirate-Day legacy paths, and failed-chain fallback do not expose a successful staged pre-wrap value; their existing published-buffer/legacy-parity assertions remain the oracle.

The Python source contract is supplementary. It does not replace the production-linked C++ scenarios.

## Validation and limitations

The focused C03/C04 tests use the headless production-linked harness and the actual Governor message-box consumer seam. The checks exercise text, buffer, formatter fallback, wrap, box parameters, animations, flash, and sound-cleanup ordering exposed by that harness.

The exact command for the two added runtime cases is:

`ctest --test-dir build/linux -R 'game.formatter_package_3e.governor.g3e_c03_(standing_rank_boundaries|russian_eventlog_fixed_descriptions)$' --output-on-failure --timeout 30`

The focused source contract is run by:

`python3 tests/test_formatter_package_3e_governor_event_summaries.py`

No complete interactive in-game visual parity or visual sign-off is claimed. The fixed Russian fixtures cover the three requested `LE_PlayerCapturedVillain` branches, not every EventLog event type. Engine/UI/audio service boundaries remain headless stubs. No source scope beyond O19–O28, localization/resource changes, save/P64X changes, global String/WideString redesign, Windows work, or gameplay-rule changes is included.

Final PR-head CI evidence should be appended after the new head's workflow completes; skipped jobs or steps are not described as passed.
