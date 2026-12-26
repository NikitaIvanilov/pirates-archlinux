# Governor C06 promotion dialogue — implementation record

**Baseline:** \`ff830672b1e2988d59877897e33fae28cdc47935\`  
**Production file:** \`src/town/Governor.cpp\`  
**Scope:** C06 only; O32 and O33 only.

## Implementation

- O32 uses \`TownUtf8Chain::SetTokens\` with typed arguments in the exact order \`NATIONALITY\`, \`RANK\`.
- O33 uses \`TownUtf8Chain::AppendTokens\` with typed arguments in the exact order \`RANKBONUS\`, \`NATIONALITY\`.
- Signed token indexes are checked before conversion to \`std::size_t\`: \`NATIONALITY\` is [0, 7], and \`RANK\` / \`RANKBONUS\` are [0, 9].
- The rank and nationality values are snapshotted at their original call sites. Fallback lambdas capture only those integer snapshots and issue only the original formatter operation.
- UTF-8 staging is enabled only for Russian. Other languages execute the original legacy formatter calls directly at the corresponding source positions; they do not defer hooks to \`Publish\`.
- Promotion increments, city assignment, town favor, scene redress, fame sound, top-pirate counter, allegiance, city flags, animation, event log and morale remain outside formatting callbacks.
- The chain retains the original \`WordWrap(48, 0)\` boundary. The fallback replays SetText, AppendText and wrapping as one complete sequence.

No localization resources, other Governor chains, save formats, formatter-core semantics or \`TownUtf8Chain\` implementation were changed.

## Production-linked test coverage

The native \`formatter_package_3e_governor_check\` target compiles the real \`Governor.cpp\`, \`TownUtf8Chain\`, \`TextFormatter\`, real Russian \`text.ini\` / \`strings.tsv\`, and production \`WordWrap\`.

- Exact Russian O32/O33 output, including O32's trailing space and O33's parentheses/newline.
- Spanish/Captain and Dutch/Marquis substitutions, including independent RANKBONUS selection and O33 argument order.
- Failure injected at the first fragment and at the second fragment; both require full legacy replay and production wrapping.
- Fallback checks snapshot player rank, promotion city, favor, allegiance, morale, gold, city flags, top-pirate promotion count and event-log count to detect accidental gameplay-state changes.
- A Python source contract verifies the promotion side-effect statements remain single-owned in the C06 production path and absent from both formatting callbacks.

## Exact operation accounting

| Inventory range | Disposition | Count |
|---|---|---:|
| O01–O31 | Legacy retained; not in this subtask | 31 |
| O32 | Migrated to typed UTF-8 SetText chain with whole-chain legacy fallback | 1 |
| O33 | Migrated to typed UTF-8 AppendText chain with whole-chain legacy fallback | 1 |
| O34–O83 | Legacy retained; not in this subtask | 50 |
| **Total** | **2 migrated; 81 legacy-retained** | **83** |

The 81 operations outside C06 are intentionally untouched. This record accounts for the G3E-B increment only; it is not a claim that the full Governor Package 3E inventory is complete.
