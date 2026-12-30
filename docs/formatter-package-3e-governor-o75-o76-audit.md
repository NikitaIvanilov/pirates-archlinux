# Governor O75/O76 active delivery-notice implementation audit

**Audit type:** read-only; no implementation or gameplay changes  
**Repository:** `knightofflamingsword-beep/pirates-archlinux`  
**Baseline commit:** `41448b947a73401f153f416a69742d715a08d491`  
**Baseline branch:** upstream `main` at the specified commit  
**Primary source:** `src/town/Governor.cpp`, blob `4cca284118cac01aa81a2a18135643be7972de59`  
**Scope:** `SpeakToLeader()`, active `town.escortOrAttackMission` branch (O75/O76)

## 1. Executive findings

O75 and O76 are two mutually exclusive notices selected by the active mission's `detailedType`:

- **O75** (`MT_DeliverUltimatum`): “I trust you will tend to the … which is delivering an ultimatum to …”
- **O76** (`MT_DeliverPeaceProposal`): “I trust you will tend to the … which is delivering a peace treaty to …”

The intended normal producer is the Governor's own delivery-mission offer near the end of `SpeakToLeader()`. It creates either a `ST_MailRunner` or `ST_RoyalSloop`, stores the mission index in the city's `escortOrAttackMission`, and assigns one of the two detailed types before the visit can return.

**Important invariant qualification:** `escortOrAttackMission` is not a Governor-only field. `TownLeaders.cpp` writes it for six other mission types. The top of `SpeakToLeader()` routes pirate havens, settlements, Jesuit missions and Indian cities to other leader functions, which keeps those normal producers out of this Governor branch. However, the active branch itself checks only `escortOrAttackMission > 0`; it does not validate `detailedType` before wrapping, showing a dialog and opening the route map. Thus the two-type invariant is a property of normal city/leader dispatch, not an invariant enforced by the consumer. A positive mission of another type reaching this branch leaves the buffer without a new O75/O76 format operation but still triggers the dialog and route-map side effects.

**Localization finding:** the Russian catalogue has the required typed token domains, and contains many Russian translations of other ultimatum/peace-delivery notices. It does **not** contain a hash row for the exact O75 or O76 source template for either ship class the Governor creates. A successful Modern Russian typed-format operation therefore produces valid UTF-8 but retains the English sentence wording, while resolving the ship type and names through their Russian token/name data. This is a catalogue miss, not a formatting failure; it must not trigger legacy fallback.

## 2. Production call sites and branch conditions

Primary source: `src/town/Governor.cpp`.

1. `SpeakToLeader(int cityIndex)` starts at line 2357. It first routes away from the Governor path:
   - `CT_PirateHaven` → `SpeakToPirateCaptain(cityIndex)`, then return.
   - `CT_Settlement` → `SpeakToMayor(cityIndex)`, then return.
   - `NAT_Jesuit` → `SpeakToAbbot(cityIndex)`, then return.
   - `NAT_Indian` → `SpeakToIndianChief(cityIndex)`, then return.
   - nations above `NAT_Dutch` return without entering the Governor scene.
2. The Governor scene and dialogue run. At the `governorBusiness:` label (line 3063), `PlayTownSceneAnimation(GOVERNOR_ANIM_MAP)` is called.
3. The active mission condition is exactly `town.escortOrAttackMission > 0` (line 3065).
4. The mission's ship index is read from `g_missions[town.escortOrAttackMission].ship`, and `GetShipName(shipIndex)` is called once (lines 3066–3067).
5. O75 is selected by an independent `if` comparing `detailedType == MT_DeliverUltimatum` (line 3068). It calls `g_textFormatter.SetText` with the O75 literal and three arguments: ship type, `g_sTmpShipName`, and the destination city's `NameRecord` (lines 3069–3072).
6. O76 is selected by a second independent `if` comparing `detailedType == MT_DeliverPeaceProposal` (line 3074). It calls `SetText` with the O76 literal and the same argument provenance (lines 3075–3078).
7. The branch then unconditionally performs `WordWrap(48, 0)`, `ShowGovernorBox(g_hudWidth / 8, g_hudHeight / 12, MESSAGE_BOX_NO_TIMEOUT)`, `StopTownDialogSounds()`, and `ShowShipRouteOnMap("", shipIndex, SRK_ShipName)` (lines 3080–3083).

The two message conditions are mutually exclusive for valid enum values, but they are not an `if/else if` chain. No message is formatted for any other detailed type, yet the common wrap/dialog/route sequence still runs.

## 3. Producers and valid states of `escortOrAttackMission`

The field is declared on `City` in `src/game/GameTypes.h:1079` as an index for an escort mission or a pirate/Indian attack mission.

### Initialization and clearing

- `src/game/GameState.cpp:98–108` zeroes the `g_cities` array, then sets `escortOrAttackMission = -1` for entries in `MAJOR_CITY_COUNT`.
- Consequently, the ordinary “no mission” sentinel differs by city class: major-city slots start at `-1`; non-major slots remain `0`.
- `HandleMissionOutcome()` in `src/quest/Missions.cpp:943–955` clears the source city's matching field to `0`, then scans major cities and sets any matching field to `-1`. This preserves the class-dependent sentinels.
- Producers store the positive mission index returned by `SpawnDeliveryMission()`. `SpawnDeliveryMission()` can return `-1` when `CreateEmptyShip()` fails; callers in this area generally assume success. The Governor producer dereferences `g_missions[mission]` immediately without checking for `-1`. This is an existing producer precondition, not something a formatter fallback may attempt to repair.

### All assignments found in the audited production sources

| Producer | Assignment site | Detailed type |
|---|---:|---|
| Pirate captain / pirate-haven raid | `src/town/TownLeaders.cpp:246` | `MT_PiratesAttackTown` |
| Mayor / new governor delivery | `TownLeaders.cpp:368` | `MT_DeliverNewGovernor` |
| Mayor / seedlings delivery | `TownLeaders.cpp:410–411` | `MT_DeliverSeedlings` |
| Jesuit mission / refugee delivery | `TownLeaders.cpp:568–571` | `MT_DeliverImmigrants` |
| Abbot / amnesty proposal | `TownLeaders.cpp:638–639` | `MT_DeliverAmnestyProposal` |
| Indian chief / war-canoe raid | `TownLeaders.cpp:753–754` | `MT_IndiansAttackTown` |
| Governor / royal diplomatic delivery | `src/town/Governor.cpp:3102–3122` | `MT_DeliverPeaceProposal` or `MT_DeliverUltimatum` |

The Governor's producer calls `SpawnDeliveryMission(cityIndex, target, rand() % 2 != 0 ? ST_MailRunner : ST_RoyalSloop, (eNation)hunter, MT_Any)`. It then stores the mission index and, based on the relation test, assigns either `MT_DeliverPeaceProposal` or `MT_DeliverUltimatum` before presenting the offer to the player. The assignment is synchronous; the consumer is reached on a later Governor visit, not in the middle of this construction.

## 4. Detailed-type invariants and reachability

The enum in `src/game/GameTypes.h:344–360` defines O75/O76 as detailed types 1 and 2. Other types include immigrants (3), new governor (5), pirate attack (6), seedlings (8), Indian attack (9), and amnesty proposal (11).

For normal game flow, the six non-Governor producers are paired with the leader paths excluded at the start of `SpeakToLeader()`: pirate-haven, settlement, Jesuit and Indian-city handling occurs before the Governor scene. The only producer associated with the ordinary colonial Governor visit is the assignment at the end of `SpeakToLeader()`, and it explicitly writes one of the two target types.

This does **not** establish a hard consumer invariant:

- `escortOrAttackMission` is shared storage and can hold the other mission types.
- The consumer tests only whether the field is positive.
- If a positive non-O75/O76 mission is present in a city that reaches `governorBusiness`, neither text condition runs, but the common `WordWrap`, message box, sound stop and route-map calls still run. The displayed buffer can therefore be stale or unrelated.
- No local `detailedType` guard currently prevents this.

A migration should preserve the normal dispatch and explicitly document or enforce the intended detailed-type precondition. A regression test should exercise all six non-target producer types through their proper leader dispatches. A synthetic positive non-target mission placed directly in an eligible Governor city is a separate adversarial case; the current code does not suppress its dialog/route behavior.

## 5. Ship and destination argument provenance/lifetime

The active branch obtains its data in this order:

- **Mission index:** `town.escortOrAttackMission`, only after the positive-index condition.
- **Ship index:** `g_missions[missionIndex].ship`.
- **Ship type:** `g_ships[shipIndex].type`, cast to `int` for the legacy formatter. For Governor-created missions the producer selects `ST_MailRunner` (18) or `ST_RoyalSloop` (19).
- **Ship name:** `GetShipName(shipIndex)` populates the global `g_sTmpShipName`. `ShipSpawn.cpp:97–133` shows that the temporary record is copied from the player's ship-name table or the nation's ship-name table. If a non-player ship has `nameIndex == -1`, `GetShipName` chooses a non-empty entry and writes the chosen index back to the ship. This is a gameplay-state mutation and may consume RNG; it must happen exactly once and outside formatter fallback.
- **Destination city:** `g_ships[shipIndex].destinationCity`; the current call passes `g_cityNames[destinationCity]` directly as the `@CITYNAME` argument. `SpawnDeliveryMission()` sets `carrier.destinationCity = targetTown` (DeliveryMissions.cpp, mission creation path).

For a typed UTF-8 chain, snapshot `shipType`, `g_sTmpShipName`, `destinationCity`, and `g_cityNames[destinationCity]` after the one `GetShipName` call. Capture those immutable values in the legacy replay callback. Do not let a fallback callback call `GetShipName` again or reread mutable global temporary-name state. The formatter arguments should be typed as `ListIndex(shipType)`, `Name(shipNameSnapshot)`, and `Name(cityNameSnapshot)`.

**Preconditions not checked at this consumer:** the mission index must be within `g_missions`; its ship index must identify a live ship; the ship type must be a valid `SHIPTYPE` list index; and its destination city must be a valid `g_cityNames` index. The current producer assumes these conditions. The audit did not find validation at the O75/O76 consumer.

## 6. Russian catalogue keys and translations

Relevant definitions in `localization/ru/text.ini`:

- `[SHIPTYPE]`, `Type = __VAR`: 27 values. The two producer-selected values are index 18, “Почтовый корабль” (`ST_MailRunner`), and index 19, “Королевский шлюп” (`ST_RoyalSloop`).
- `[SHIPNAME]`, `Type = __PER`.
- `[CITYNAME]`, `Type = __PER`.

The exact O75 source template is:

```text
I trust you will tend to the @SHIPTYPE '@SHIPNAME' which is delivering an ultimatum to @CITYNAME.\n
```

The exact O76 source template is:

```text
I trust you will tend to the @SHIPTYPE '@SHIPNAME' which is delivering a peace treaty to @CITYNAME.\n
```

The legacy formatter hashes the expanded source bytes using `hash = hash * 33 + signed-byte-value` before looking up the string-table entry (`TextFormat.cpp:1006–1014`). For these templates, the `SHIPTYPE` list value is expanded, while the two `__PER` name arguments become gendered name placeholders. The following are the exact candidate hash keys for the only two ship types the Governor producer creates. They were checked against `localization/ru/strings.tsv`; **none of these keys is present**.

| Operation | Ship type | Ship-name gender / city-name gender → hash keys |
|---|---|---|
| O75 | 18 / MailRunner | M/M `CB26FBD5`; M/F `F810FA00`; M/N `B7076258`; F/M `1AFED9C0`; F/F `9D57FEAB`; F/N `26B5EC03`; N/M `F02C4E18`; N/F `73B3E903`; N/N `3F58FE5B` |
| O75 | 19 / RoyalSloop | M/M `4AD1AB0F`; M/F `0D245FBA`; M/N `0695AE12`; F/M `30123F7A`; F/F `44DBBAE5`; F/N `93060E3D`; N/M `3FBA99D2`; N/F `E0040B3D`; N/N `756F8695` |
| O76 | 18 / MailRunner | M/M `34C4FEBC`; M/F `413B52A7`; M/N `04F303FF`; F/M `DA0C0367`; F/F `54562E12`; F/N `1A6AA46A`; N/M `B067EDBF`; N/F `31560E6A`; N/N `E81BACC2` |
| O76 | 19 / RoyalSloop | M/M `49D86476`; M/F `E8BF0EE1`; M/N `71432639`; F/M `818FBFA1`; F/F `EBB9E0CC`; F/N `DB4C3D24`; N/M `1CB80FF9`; N/F `F237A724`; N/N `FDF52B7C` |

Gender abbreviations: M = male, F = female, N = neuter. The exact hash check uses the legacy CP1251 bytes of the `SHIPTYPE` list values and the expanded name placeholders, with the signed-byte contribution used by the legacy C++ hash (and mirrored by the catalogue importer), matching the formatter's lookup contract. A successful Modern Russian formatter call is therefore expected to be a **catalogue miss** for these exact sentence templates, not a failed formatter operation.

The catalogue does contain related but different delivery-message entries, for example:

- `01BC1F20`: “Я доверяю вам управление большим флейтом '@SHIPNAME__FEMALE0', который доставит ультиматум в @CITYNAME__FEMALE1.”
- `03640D41`: “Я надеюсь, что вы присмотрите за барком «@SHIPNAME__FEMALE0», который должен доставить ультиматум в город @CITYNAME__FEMALE1.”
- `05A1324D`: “Я доверяю вам управление быстрым галеоном «@SHIPNAME__FEMALE0», который должен доставить мирный договор в @CITYNAME__MALE1.”
- `126A8386`: “Я доверяю вам управление королевским шлюпом '@SHIPNAME__MALE0', который должен доставить мирный договор в город @CITYNAME__MALE1.”

These are existing translations for other expanded source strings; they are not the O75/O76 lookup keys above. Do not substitute them or add translations as part of this audit.

## 7. UTF-8 lookup and publication boundaries

The existing Modern path in `TownUtf8Chain` stages typed text and stores the original legacy formatter operation as a callback. `SetTokens()` calls `TextFormatter::FormatUtf8()`; that formatter validates the source and arguments, resolves list/name tokens, converts list values to UTF-8, and performs the string-table lookup using the equivalent legacy-codepage key. A lookup miss returns the expanded source text; it is not a formatting failure.

The complete staged message must be wrapped and published before the UI consumes `g_strBuffer`:

1. Create a chain only for `g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay`.
2. `SetTokens()` with the three typed arguments and a legacy callback that replays the exact original `SetText(source, shipType, shipNameSnapshot, cityNameSnapshot)`.
3. `Wrap(48, 0)`, which is part of the text chain. On failure, the legacy callback sequence must be `SetText` then `WordWrap(48, 0)`.
4. `Publish()` copies the complete staged UTF-8 value into `g_strBuffer`; on failure it replays the entire legacy formatter chain.

Do not rely on the current `TownUtf8Chain` constructor alone to implement the Pirate-Day guard: its UTF-8 enablement checks Russian language, not `g_bTalkLikeAPirateDay`. The call site must explicitly preserve the existing Russian-and-not-Pirate-Day policy. Non-Russian and Pirate-Day paths must remain direct legacy formatting.

## 8. Original wrapping, dialog, route map and side-effect boundary

The existing observable sequence is:

1. `PlayTownSceneAnimation(GOVERNOR_ANIM_MAP)` before the active-mission branch.
2. Read mission and ship data; call `GetShipName(shipIndex)` once.
3. Format exactly one of O75/O76.
4. `WordWrap(48, 0)`.
5. `ShowGovernorBox(g_hudWidth / 8, g_hudHeight / 12, MESSAGE_BOX_NO_TIMEOUT)` once.
6. `StopTownDialogSounds()` once.
7. `ShowShipRouteOnMap("", shipIndex, SRK_ShipName)` once.

Only steps 3–4 belong to the formatter chain/fallback. The following must remain outside fallback and must never be repeated by it:

- Governor map animation.
- Mission/ship lookup and all game-state reads.
- The one `GetShipName` call, including possible random name selection and `nameIndex` mutation.
- Message-box display and its wait/scene behavior.
- Stopping town-dialog sounds.
- Opening the route map for the same ship with `SRK_ShipName`.

The message box and route map consume the published global buffer/ship identity. A formatter failure must not replay or suppress any of these effects. The route map is not a formatter fallback operation.

## 9. Independent fallback injection

**O75 and O76 need independent failure-injection points.** They have separate source templates and are separate conditional consumers. Use one failure selector for O75 and another for O76; never share a single undifferentiated “active notice failed” flag.

For each failure case, force only that operation's typed formatting or buffer-copy stage to fail. Verify that its own exact legacy `SetText` plus `WordWrap(48, 0)` sequence is replayed once, that the other operation's failure point is untouched, and that the dialog and route-map effects still occur exactly once. A successful Russian catalogue miss must report zero fallback diagnostics.

## 10. Concrete production-linked test plan

The existing `formatter_package_3e_governor_check` target is the appropriate base. `linux/tests/CMakeLists.txt:523–559` links the real `src/town/Governor.cpp`, real formatter/StringTable/UTF-8/name bridge and real `TextWrap.cpp`, with `PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING` and the Russian catalogue paths. The harness already has a `SpeakToLeader` production seam, message-box capture, scenario dispatch and precedent for independent fallback cases (O74 and O36). The current harness has no O75/O76-specific mission fixture, failure selectors or exact route/GetShipName counters; these would be test-only additions for a later implementation PR.

Use a deterministic fixture with a valid major colonial city, `stats.type` not settlement/pirate-haven, a valid colonial nation, `town.escortOrAttackMission > 0`, a matching mission and live ship, a valid destination city, and deterministic `NameRecord` values. Arrange the ordinary Governor visit to reach `governorBusiness`. Exercise the real `SpeakToLeader()` path rather than reimplementing the formatting in the test.

| Case | Fixture / injection | Required assertions |
|---|---|---|
| O75 Russian Modern success | `detailedType = MT_DeliverUltimatum`, Russian, Pirate Day off | Valid UTF-8, exact source/list/name output after `WordWrap(48, 0)`, zero fallback diagnostics, one box and one route call |
| O76 Russian Modern success | `detailedType = MT_DeliverPeaceProposal`, Russian, Pirate Day off | Same checks, independently; no assumption that O75 ran |
| O75 non-Russian legacy | O75 fixture, e.g. `LANGUAGE_ENGLISH_US` | Exact legacy `SetText` + wrap output, zero UTF-8 fallback diagnostics |
| O76 non-Russian legacy | O76 fixture, same language | Exact O76 legacy output, zero fallback diagnostics |
| O75 Pirate-Day legacy | O75 fixture, Russian, `g_bTalkLikeAPirateDay = true` | Original Pirate-Day legacy output and wrap; zero fallback diagnostics |
| O76 Pirate-Day legacy | O76 fixture, same mode | Original O76 Pirate-Day legacy output and wrap; zero fallback diagnostics |
| O75-only failure | O75 fixture; inject O75 failure | Exact O75 legacy replay, one fallback diagnostic; O76 injection remains unset; no partial UTF-8 |
| O76-only failure | O76 fixture; inject O76 failure | Exact O76 legacy replay, one fallback diagnostic; O75 injection remains unset; no partial UTF-8 |
| Non-target mission types | Exercise `MT_DeliverNewGovernor`, `MT_DeliverSeedlings`, `MT_DeliverImmigrants`, `MT_DeliverAmnestyProposal`, `MT_PiratesAttackTown`, and `MT_IndiansAttackTown` through their proper city/leader dispatch | None is interpreted as O75/O76; corresponding non-Governor leader handling remains in control. Also add a direct synthetic wrong-type-in-Governor-city case to expose the current missing consumer guard rather than silently asserting an invariant the code does not enforce. |
| Exactly-once effects | Run success and each failure fixture with call counters | `GetShipName` exactly once; `ShowGovernorBox` exactly once; `ShowShipRouteOnMap("", shipIndex, SRK_ShipName)` exactly once; `WordWrap(48, 0)` exactly once; same ship index and box arguments in success/fallback |

For the Russian success expectations, do not require a Russian sentence translation: the exact O75/O76 sentence hashes are absent from the current catalogue. Assert successful typed formatting, UTF-8 validity, Russian ship-type/name data, and unchanged English wording for the untranslated literal. Keep the expected legacy output separately generated by the real `g_textFormatter.SetText` path.

The exactly-once test should observe `GetShipName` without calling it a second time in expected-value construction. A narrow test-only call counter or linker wrapper is appropriate. The route-map stub should capture the full label, ship index and route-name kind. Existing `ShowGovernorBox` capture can assert coordinates, timeout and call count.

## 11. Unresolved assumptions and evidence gaps

1. **Shared-field reachability:** normal dispatch separates the other mission producers from Governor visits, but the active consumer does not enforce `detailedType` membership. No evidence establishes that city type/nation can never change while one of the other mission types remains active.
2. **Spawn success:** `SpawnDeliveryMission()` can return `-1` when no ship slot is available. The Governor producer assumes success and dereferences the returned mission immediately. The O75/O76 consumer audit assumes a valid positive mission and live ship.
3. **Saved/malformed state:** no save migration or corrupted-state audit was performed to prove that every positive mission index in a Governor city points to one of the two expected detailed types.
4. **Name metadata:** the typed path depends on valid `NameRecord` contents and supported gender metadata. The test fixture should cover male/female/neuter name metadata and ensure a typed-format rejection falls back atomically.
5. **Test observability:** the existing harness captures Governor message boxes and has production-linked formatter/wrap coverage, but does not yet expose O75/O76-specific call counts for `GetShipName` and `ShowShipRouteOnMap`.
6. **Catalogue scope:** the exact O75/O76 keys were checked for the two ship types created by this producer and all three `__PER` gender suffix possibilities. This does not claim that every other possible ship type has a translation or that a catalogue row should be added.
7. **Execution:** this was a source/catalogue audit only. No source, test, localization or CMake files were modified, and no build or runtime test was run.

## 12. Source evidence and blob SHAs

All source facts above were read at baseline commit `41448b947a73401f153f416a69742d715a08d491`.

| File | Blob SHA |
|---|---|
| `src/town/Governor.cpp` | `4cca284118cac01aa81a2a18135643be7972de59` |
| `src/town/TownLeaders.cpp` | `fbe8710461414cb15be4930fdb87ba68b1703952` |
| `src/quest/DeliveryMissions.cpp` | `703e9e97c8f57027c7c616ec0ed725a8edfef23f` |
| `src/quest/Missions.cpp` | `ae1a9eaf26a6562a03216d4a10b55215c674ac6a` |
| `src/game/GameState.cpp` | `2d727b7873081e62bc204c771045f1f0942d4aef` |
| `src/game/GameTypes.h` | `b3433fcdf5206b75fefb14fa14e285bd3be122a1` |
| `src/game/ShipSpawn.cpp` | `414a881790d590a4e08928f7cc285307e0f6c985` |
| `src/core/TextFormat.cpp` | `b645ace493752c935ac24b2be9ab3cfaffa81189` |
| `src/town/TownUtf8Chain.h` | `d641afd2484044cb03e929a0b06b6ab9208e309d` |
| `localization/ru/text.ini` | `7d5c482a0a7954c0fd935ef17c279ef1d6800ce8` |
| `localization/ru/strings.tsv` | `4e244cd41c1c9e1bf416dfed169af35a1ab6a932` |
| `linux/tests/CMakeLists.txt` | `4843320c409a8f181297a61dd641f12da638a2b3` |
| `linux/tests/formatter_package_3e_governor.cpp` | `56a0bed48e04a95afb756880da4a4f305f66dea1` |
