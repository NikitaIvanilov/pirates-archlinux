# Governor C06 promotion dialogue — implementation record

**Baseline:** `ff830672b1e2988d59877897e33fae28cdc47935`  
**Production file:** `src/town/Governor.cpp`  
**Scope:** C06 only; O32 and O33 only.

## Implementation

- O32 uses `TownUtf8Chain::SetTokens` with typed arguments in the exact order `NATIONALITY`, `RANK`.
- O33 uses `TownUtf8Chain::AppendTokens` with typed arguments in the exact order `RANKBONUS`, `NATIONALITY`.
- Signed token indexes are checked before conversion to `std::size_t`: `NATIONALITY` is [0, 7], and `RANK` / `RANKBONUS` are [0, 9].
- The rank and nationality values are snapshotted at their original call sites. Fallback lambdas capture only those integer snapshots and issue only the original formatter operation.
- UTF-8 staging is enabled only for Russian. Other languages execute the original legacy formatter calls directly at the corresponding source positions; they do not defer hooks to `Publish`.
- The original C06 block is isolated in `CompleteGovernorPromotion`; `SpeakToLeader` calls this production owner. The test seam calls the same function rather than a separate formatter imitation.
- Promotion increments, city assignment, town favor, scene redress, fame sound, top-pirate counter, allegiance, city flags, animation, message box, dialog-sound release, event log and morale remain in that one production owner, outside formatting callbacks.
- The chain retains the original `WordWrap(48, 0)` boundary. On UTF-8 failure the chain replays O32, O33 and wrapping in their original order before the message-box consumer.

No localization resources, other Governor chains, save formats, formatter-core semantics or `TownUtf8Chain` implementation were changed.

## Production-linked test coverage

The native `formatter_package_3e_governor_check` target compiles the real `Governor.cpp`, `TownUtf8Chain`, `TextFormatter`, real Russian `text.ini` / `strings.tsv`, production `WordWrap` and production `EventLog.cpp`. Narrow stubs are used only for scene, sound and message-box boundaries.

- Exact unwrapped Russian O32/O33 output, including O32's trailing space and O33's parentheses/newline; a separate raw-chain scenario checks these bytes before whitespace normalization.
- The full wrapped message is captured at the actual `ShowMessageBox` call after production wrapping.
- Spanish/Captain-to-Major and Dutch/Count-to-Marquis promotion cases, including independent RANKBONUS selection and O33 argument order.
- Failure is injected independently at O32 and O33. Both cases require full legacy replay and the same wrapped message at the box boundary.
- Each successful and fallback case asserts exactly one promotion increment, promotion-city assignment, town-favor increment, redress, fame sound, top-pirate promotion increment, allegiance update, promotion flag, animation, message box, three speech-handle releases from one `StopTownDialogSounds`, production promotion event, and morale increment.
- The runtime test links production `EventLog.cpp`; a source-contract test also ensures the action statements occur once in the production owner and never inside either formatter fallback callback.

## Exact operation accounting

| Inventory range | Disposition | Count |
|---|---|---:|
| O01–O31 | Legacy retained; not in this subtask | 31 |
| O32 | Migrated to typed UTF-8 SetText chain with whole-chain legacy fallback | 1 |
| O33 | Migrated to typed UTF-8 AppendText chain with whole-chain legacy fallback | 1 |
| O34–O83 | Legacy retained; not in this subtask | 50 |
| **Total** | **2 migrated; 81 legacy-retained** | **83** |

The 81 operations outside C06 are intentionally untouched. This record accounts for the G3E-B increment only; it is not a claim that the full Governor Package 3E inventory is complete.
