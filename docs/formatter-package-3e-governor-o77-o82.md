# Governor O77–O82 diplomatic mission generation

**Task:** Package 3E Task 3 — C12/C13 new diplomatic mission generation  
**Repository:** `knightofflamingsword-beep/pirates-archlinux`  
**Baseline:** upstream `main` at `c9568ddae79097c4c97fe8b5b3691ac368877ffb`  
**Implementation branch:** `feat/governor-o77-o82-mission-utf8`  
**Scope:** Governor diplomatic mission creation text only; no localization or resource changes.

## 1. Operation mapping and production decision

The production owner remains the Governor mission-generation block in `SpeakToLeader()`.

The original eligibility condition is unchanged:

```cpp
rewarded == 0 && town.escortOrAttackMission <= 0 &&
g_player.favorWithNations[stats.nation] + town.playerFavor >= 0 &&
(stats.flags & CF_HasPort) &&
(RankWith(stats.nation) > R_LetterOfMarque || enemies == 0) &&
town.romanceProgress != RP_Kidnapped
```

Recipient selection, hunter selection, target lookup, ship-class RNG, and `SpawnDeliveryMission()` remain in their original order. The peace/ultimatum choice remains based on:

```cpp
RelationOf(stats.nation, g_cityStats[target].nation) == WP_War
```

- **C12 / peace proposal:** O77 → O78 → O81 → O82.
- **C13 / ultimatum:** O79 → O80 → O81 → O82.

The C12 and C13 prefixes remain distinct. O79 retains the original three arguments in order: NATIONALITY, CITYNAME, NATION; the recipient is passed twice, as the original legacy call did. O77 retains NATIONALITY, CITYNAME. O78/O80 retain SHIPTYPE, SHIPNAME. O81 and O82 are common fragments appended once after the selected prefix and ship fragment.

## 2. Implementation

Added `BuildGovernorDiplomaticMissionText()` in `src/town/Governor.cpp`. The production selection and spawn logic still belongs to `SpeakToLeader()`; the helper owns only the text transaction.

For Russian Modern outside Pirate Day, the helper stages a single `TownUtf8Chain`:

1. O77 or O79 through `SetTokens()`.
2. O78 or O80 through `AppendTokens()`.
3. The original `mission.detailedType` assignment at the same logical point: after the selected ship fragment and before O81.
4. O81 and O82 through two `AppendLiteral()` operations.
5. `Wrap(58, 0)`, then `Publish()`.

All formatter inputs are snapshotted before staging: recipient, ship type, ship name, and destination city name. Ship and city names are passed as typed `NameRecord` arguments, which use `Utf8FormatName::TryCreate` through `TownUtf8Chain::Argument::Name()`. Recipient and ship type use typed list indexes.

For non-Russian languages and Pirate Day, the helper preserves the direct legacy `SetText` / `AppendText` sequence and `WordWrap(58, 0)`. No translations or catalogue entries were added.

## 3. Ship-name and mission side effects

`SpawnDeliveryMission()` already calls `GetShipName(shipIndex)` while initializing the spawned carrier. The redundant second call in the Governor caller was removed. The formatter helper snapshots the resulting `g_sTmpShipName`; it does not call `GetShipName()` itself.

The mission creation, recipient/hunter selection, target lookup, ship selection, ship spawning, mission-field assignment, detailed-type mutation, screen flash, choice box, escort flag update, and sound cleanup remain outside formatter callbacks. Fallback callbacks contain only the original text formatter calls. They do not repeat RNG, mission creation, ship creation, name selection, flag mutation, flash, UI, or audio effects.

The detailed-type assignment remains outside fallback callbacks and is performed once per selected branch. O81/O82 are appended once after that assignment.

## 4. Failure injection and tests

The existing `formatter_package_3e_governor_check` target was extended with O77–O82 scenarios. Failure injection is task-prefixed and exercises four locations in each alternative:

| Failure point | C12 | C13 |
|---|---|---|
| Prefix / first fragment | O77 | O79 |
| Ship fragment / middle | O78 | O80 |
| Common arrival fragment | O81 | O81 |
| Common choice fragment / last | O82 | O82 |

Each failure path is expected to replay the complete original legacy chain: prefix SetText, ship AppendText, O81 AppendText, O82 AppendText, followed by the original wrap. The test seam observes exactly one real `GetShipName()` call before formatting and verifies fallback does not repeat it.

Registered scenarios cover:

- C12 and C13 Russian Modern success independently.
- C12 and C13 non-Russian legacy independently.
- C12 and C13 Pirate-Day legacy independently.
- Four independent failure points for C12 and the same four for C13.
- Expected typed output built independently from the real formatter and Russian catalogue.
- Exact legacy output and wrapping for legacy/fallback paths.
- Correct detailedType for both alternatives.
- One GetShipName call, zero replay calls on success, and four text-only replay callbacks on fallback.

A separate Python source-contract is registered in CTest after G3E-15 and before G3E-Opening. It protects original mission-selection ordering, the spawn/helper call order, the absence of a second Governor-side GetShipName call, typed argument order, detailedType placement, common-fragment ownership, and CTest registration.

**Coverage limitation:** the native scenarios call the production text helper and real `GetShipName()`, while the Python source-contract checks the production `SpeakToLeader()` recipient/hunter/target/spawn owner. The existing focused Governor harness does not currently link the real `SpawnDeliveryMission()` implementation, so these scenarios do not execute the complete mission-spawn pipeline end-to-end. That remains a gap against the strongest interpretation of the requested “real mission creation” production-linked coverage and should be closed before treating the test suite as full end-to-end coverage.

## 5. Validation status

- The fork `main` was fast-forwarded to the specified baseline before the task branch was created.
- Source-level contract checks were inspected against the branch contents; the production owner retains one SpawnDeliveryMission call and one formatter-helper call.
- Fourteen native CTest scenarios and one Python source-contract test are registered.
- No source-contract or native CTest executable was run in this environment.
- No full Linux/Arch build, full CTest suite, localization suite, or package build was run.
- No merge was performed.

## 6. Baseline evidence

The following are blob SHAs at the requested baseline:

| File | Baseline blob SHA |
|---|---|
| `src/town/Governor.cpp` | `0b703433f16d1ffd5af7516c47818c9a32221998` |
| `src/quest/DeliveryMissions.cpp` | `703e9e97c8f57027c7c616ec0ed725a8edfef23f` |
| `src/town/TownUtf8Chain.h` | `d641afd2484044cb03e929a0b06b6ab9208e309d` |
| `linux/tests/formatter_package_3e_governor.cpp` | `bce51b4fde10d146797f756c0df74875dd4e6755` |
| `linux/tests/CMakeLists.txt` | `060ab421aaf7a3cfb62c33f11e10e25bec47b48c` |

The implementation changes are limited to `src/town/Governor.cpp`, `linux/tests/formatter_package_3e_governor.cpp`, `linux/tests/CMakeLists.txt`, this report, and the new `tests/test_formatter_package_3e_governor_o77_o82.py`.
