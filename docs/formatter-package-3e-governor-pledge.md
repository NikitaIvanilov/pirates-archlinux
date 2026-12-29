# Governor O36 — allegiance pledge, typed UTF-8

**Scope:** G3E-13 / O36 only, src/town/Governor.cpp.  
**Implementation baseline:** ebd8bb9767d6d44934faae91ae3205a4ab5ef91b.  
**Audit baseline:** e5c2cc66c9fa67a8c6df719efb137b207a1d45a5 (immutable).  
**Branch:** feat/governor-o36-allegiance-pledge-utf8.  
**Status:** implemented on this PR branch; not merged.

## Production boundary

The original modern-only branch remains at nearestEnemy:, after the existing promotion/estate sequence. The eligibility expression is unchanged and remains evaluated exactly once:

    IsFixEnabled(FIX_AllegiancePledge) && CanPledgeAllegiance(stats.nation)

The complete O36 message is staged through one TownUtf8Chain on Russian, non-Pirate-Day visits. Its snapshots and typed arguments retain the requested order:

1. RANK: GovernorRankArgument(rankSnapshot), a range-checked ListIndex.
2. PCNAME: a copied NameRecord, converted by Utf8FormatName::TryCreate.
3. NATIONALITY: GovernorNationalityArgument(nationalitySnapshot), a range-checked ListIndex.

The whole chain owns Wrap(48, 0) and one publication boundary. Its legacy callback contains only the original g_textFormatter.SetText with the snapshotted values; the wrap callback is the chain's original WordWrap(48, 0). Therefore a failed Russian UTF-8 conversion replays text formatting and wrapping only. It cannot re-run CanPledgeAllegiance, show another message box, change allegiance, redress the player, animate, or play/stop audio.

Non-Russian and Pirate-Day visits retain the direct synchronous SetText / WordWrap(48, 0) path. After formatting, the original sequence is unchanged: peace animation, pending screen flash, no-timeout box at (g_hudWidth / 12, g_hudHeight / 16), accepted-choice allegiance mutation and redress, then StopTownDialogSounds().

No changes are made to CanPledgeAllegiance, FIX_AllegiancePledge, rank/favor calculations, or adjacent Governor branches.

## Production-linked scenario coverage

The extended formatter_package_3e_governor_check target calls the real SpeakToLeader entry point. Its test-only seam controls only the pledge choice, injects a typed argument failure, records the O36 box/wrap boundary, and exits through the normal farewell/scene cleanup after the pledge. It does not replace the pledge condition or route around the production branch.

| Scenario | Expected coverage |
|---|---|
| Russian accept | Typed UTF-8 text, one wrap/box, one allegiance update and one redress |
| Russian decline | Typed UTF-8 text, one wrap/box, no allegiance update or redress |
| Non-Russian | Direct synchronous legacy formatter path |
| Russian Pirate Day | Direct synchronous legacy formatter path |
| Fix disabled | No O36 text, wrap, box or peace animation |
| Current allegiance already matches | Rejected by the production condition |
| No rank | Rejected by the production condition |
| Another crown has a higher rank | The pre-pledge promotion completes, then another crown's higher rank rejects O36 |
| Another crown has greater favor | The pre-pledge promotion completes, then greater favor on an equal-rank crown rejects O36 |
| Typed RANK failure | One complete legacy SetText + WordWrap replay; acceptance and all scene/game state match success |

The test harness also checks O36 geometry, timeout, flash, peace-animation placement, redress/cleanup order, and that fallback does not duplicate side effects. These are production-linked native tests, not in-game visual verification.

## Validation

Focused CTest selector:

    ctest --test-dir build/linux -R 'game\.formatter_package_3e\.governor\.g3e_o36_' --output-on-failure --timeout 60

Source contract:

    python3 tests/test_formatter_package_3e_governor_pledge.py

The independent Task 3 oracle report named in the task preconditions was not found in the accessible conversation files or repository during implementation. The scenario matrix above covers the scenario classes explicitly requested in the task and the production-path requirements recorded in the immutable G3E-13 audit; it should not be represented as a line-by-line reproduction of the unavailable report.

No visual parity or complete interactive gameplay parity is claimed.
