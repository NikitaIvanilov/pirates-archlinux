# `name-lifecycle-audit.md`

**Analyst 1 — UTF-8 Name Lifecycle and Persistence Audit**
Read-only analysis. No source, tests, documentation, CI, branches or PRs were modified.

---

## 1. Baseline

| Item | Value |
|---|---|
| Repository | `knightofflamingsword-beep/pirates-archlinux` |
| **main commit SHA** | `f5ee0c5a000a922c2d6a4d9f387b8c30fa2cca3d` |
| main subject | `fix: complete Russian UTF-8 name-table import` (squash-merge of PR #111) |
| PR #111 head at merge | `bebc768fdafc…` (merged 2026-12-24T15:09:42Z) |
| **resources submodule gitlink SHA** | `9670b872380232611887a65837e1841314b07fe7` |
| resources URL (`.gitmodules`) | `https://github.com/knightofflamingsword-beep/pirates-archlinux-resources.git` |
| Ledger audit baseline (docs) | `127238952d69…` (#107); §20 engineering baseline `25b632e275ea…` |

Notes:
- PRs #104, #107, #109, #111 are all merged into the baseline above. #112 and #106 were closed **without** merge; #111 is the surviving Package C implementation.
- **Post-baseline update (2026-12-25):** PR #114 fixed the newly-entered Modern player-name pipe case. `Utf8PlayerNameRules::IsAllowedInputCodePoint` rejects `|` only for player-name input, the shared clipboard iterator applies the same field-specific rule, and `IsValidForStorage` rechecks it at the store boundary. `tests/test_player_name_pipe.py` exercises those production helpers plus `Utf8NamesStore.cpp`, `Utf8NamesCodec.cpp` and `P64XSaveExtension.cpp` under CP1251 and CP1252. The report's R5 finding below describes the pre-#114 baseline. The complete `SaveGame.cpp` description/load chain for pre-existing saves containing `|` remains outside this regression and is a compatibility edge, not an open task to re-add the input filter.
- The `resources` gitlink is unchanged from the ledger's recorded resources baseline (`9670b87…`). Submodule **contents were not fetched** (separate repo; font/atlas coverage is Analyst 4's scope). Name tables relevant to this audit live in `localization/ru/`, not in `resources/`.
- **Historical-baseline note:** Sections 1–9 preserve the original read-only audit evidence from baseline `f5ee0c5a...`. The production-linked harness and later source changes are recorded separately in §10; use §10 and `docs/name-lifecycle-production-test-report.md` for current test coverage.

---

## 2. Files and functions inspected (current main)

| File | Functions / regions |
|---|---|
| `src/game/Utf8Names.h` / `.cpp` (184 ln) | `ResetUtf8NamesFromLegacy`, `EnsureUtf8NamesInitialized`, `GetUtf8Names`, `SetUtf8Names`, `SetUtf8PlayerName`, `SyncUtf8PlayerNameFromLegacy`, `SyncUtf8PlayerShipNameFromLegacy`, `GetUtf8PlayerShipName`, `SetUtf8PlayerShipName` (2- and 3-arg), `MoveUtf8PlayerShipName`, `ReconcileUtf8NamesWithLegacy`, `CaptureLegacySnapshots`; static snapshots `s_playerLegacySnapshot`, `s_cityLegacySnapshots`, `s_shipLegacySnapshots` |
| `src/game/Utf8NamesStore.h` / `.cpp` (199 ln) | `ResetFromLegacy`, `Replace`, `SyncPlayerName`, `SyncCityName`, `SyncPlayerShipName`, `MovePlayerShipName`, `ReconcileFromLegacy` (126–191), `LegacyToUtf8`, `ValidateNames` |
| `src/core/Utf8NamesCodec.h` / `.cpp` | `Names` (1+128+8=137 strings, **no metadata**), `Encode`/`Decode`, `MAX_NAME_BYTES=1024`, `MAX_PAYLOAD_BYTES=256KiB`, schema v1, CRC-32/ISO-HDLC |
| `src/game/P64XSaveExtension.cpp` (208 ln) | `Write` (78–121, encode-before-MAGIC at 95–102), `Read` (123–207, publish-at-END 165–173, duplicate→`Utf8NamesRejected`) |
| `src/game/SaveGame.cpp` (630 ln) | `PrepareUtf8NamesForSave` (167–179), `LoadOrSaveExtension` (182–239), `LoadOrSaveGameCore` (`ok &= LoadOrSaveExtension()` 434), `SaveGame` (466–525, guard 482–488 before `FM_Write` 490; description 491–511), `LoadSavedGame` (529–586, pipe tokenize 563, `return true` 582), `LoadOrSaveChampions`/`LoadChampions`/`SaveChampions` (589–630) |
| `src/game/GameState.cpp` (733 ln) | `AssignShipName` (56–60), `InitializeGameData` (62–, name loads 100–103, `NamePlayerShipsRevenge` 104), `CaptureShip` (308–330), `RemoveShipFromFleet` (332–361), `MakeFlagship` (364–406) |
| `src/game/NameTables.cpp` (458 ln) | `LoadValidatedRussianNameTable`, `ReadUtf8NameTable`, `ReadCp1251NameTable`, `PublishCityNames`/`PublishShipNames`/`PublishLocationNames`/`PublishPirateNames`, `LoadCityNames`/`LoadShipNames`/`LoadLocationNames`/`LoadPirateNames`, `NamePlayerShipsRevenge` (368–378, `SyncUtf8PlayerShipNameFromLegacy` 375) |
| `src/game/ShipSpawn.cpp` | `GetShipName` (110–133: player slot → current `g_playerShipNames[i]`; NPC → resource pool) |
| `src/menu/NewGame.cpp` (1233 ln) | `TryEncodeLegacyNameCodePoint` (583–), `Utf8NameToLegacyBytes` (614–), `InsertNameText` filter (660–681), `StoreUtf8PlayerName` (771–783), `StoreUtf8ShipName` (785–797), `EnterPlayerName` (801–, commit 872), `EnterShipName` (979–1175, legacy branch zeroes gender/plural 1168–1169), `BeginSignupSheet` (`ResetUtf8NamesFromLegacy` 1182), `RunSignupSheet` (1218–1233) |
| `src/menu/MainMenu.cpp` (309 ln) | `MMA_QuickStart` (217–226), `MMA_LoadGame` (227–240) |
| `src/sailing/SailingLoop.cpp` (1580 ln) | `PlayCareer` init guard (388–391), `MakeFlagship(g_hudClickShip)` (640), `MakeFlagship(1)` Tab (762–766), quick-load (862), command-line load (470) |
| `src/menu/LoadSaveMenu.cpp` (803 ln) | header-only load (134), full load (640), save (793) |
| `src/ui/HallOfFame.cpp` (829 ln) | `s_championsFile="champ.ion"` (40), `AddChampion` (134–167), `ClearChampions` |
| `src/ui/RetirementScreen.cpp` | `AddChampion(&record, &g_playerName)` (643) |
| `src/game/GameGlobals.h` | `g_hudClickAction`/`g_hudClickShip` (731–734, comment: **"Nothing in the game writes either"**) |
| `src/duel/DuelSetup.cpp` | `LoadPirateNames();` bool ignored (65) |
| `src/core/Utf8.h` | `IsTextControl` (C0 `<0x20`, C1 `0x7F–0x9F`) |
| Tests | `tests/test_p64x_save_integration.py` (834 ln), `tests/test_name_table_p64x_roundtrip.py` (177 ln) |

---

## 3. Lifecycle diagram

```
                       NEW CAREER (signup)                         QUICK START
   BeginSignupSheet ── ResetUtf8NamesFromLegacy()          (no prior reset)
        │  (store ← decode of CURRENT legacy globals;                 │
        │   cities still PRE-load / previous career)                  │
   EnterPlayerName ── StoreUtf8PlayerName ── SetUtf8PlayerName(utf8,legacy)
        │  (store.player + g_playerName + player snapshot updated)    │
        ▼                                                             ▼
   InitializeWorld(false) ── LoadLocationNames        InitializeWorld(false)
        ▼                                                             ▼
   PlayCareer ── InitializeGameData ── LoadShipNames/LoadCityNames/LoadPirateNames
        │            PublishCityNames → g_cityNames ONLY (legacy)
        │            (UTF-8 city slots NOT touched here)
        ▼
   NamePlayerShipsRevenge ── g_playerShipNames[i].text="Revenge"(legacy)
        │                    SyncUtf8PlayerShipNameFromLegacy(i)
        │                    (Ensure → lazy Reset if uninitialized)
        ▼
   ┌──────────────────────── RUNTIME ────────────────────────┐
   │ CaptureShip(i):  AssignShipName(legacy) + SyncUtf8PlayerShipNameFromLegacy │
   │ RemoveShipFromFleet: AssignShipName shift + MoveUtf8PlayerShipName(i+1,i)  │
   │ MakeFlagship(k): Get/SetUtf8PlayerShipName(0/k/last)                       │
   │ EnterShipName: 3-arg SetUtf8PlayerShipName (zeroes gender/plural)          │
   │   ┌─────────────┐  wrappers   ┌──────────────────┐                        │
   │   │ legacy      │◄───────────►│ Utf8Names.cpp     │                        │
   │   │ NameRecord  │  sync/move  │  + CP1251         │                        │
   │   │ globals     │             │  SNAPSHOTS        │                        │
   │   └─────────────┘             └────────┬─────────┘                        │
   │                                        │ Get/Set/Replace/Reconcile        │
   │                               ┌────────▼─────────┐                        │
   │                               │ Utf8NamesStore    │ 137 UTF-8 strings      │
   │                               │ (no metadata)     │ (gender/plural live    │
   │                               └────────┬─────────┘  ONLY in legacy)        │
   └────────────────────────────────────────┼──────────────────────────────────┘
                                            │
   SAVE: SaveGame ─ PrepareUtf8NamesForSave │  (#109: BEFORE FM_Write)
        │   Ensure → ReconcileFromLegacy(current legacy vs snapshots)
        │   (changed slots ← LegacyToUtf8; unchanged slots keep UTF-8;
        │    moved slots matched by LEGACY BYTE PROJECTION)
        ▼
   P64XSaveExtension::Write ─ Encode(137) ── then MAGIC ── tag4 ── END
        ▼
   .pirates_savegame  [header: description "@PCNAME|…" | core | P64X tag4]
        │
   LOAD: LoadSavedGame ─ description.Tokenize('|') → g_playerName (legacy)
        │   LoadOrSaveGameCore → legacy fields restored
        │   LoadOrSaveExtension:
        │       ResetUtf8NamesFromLegacy()   (decode restored legacy; rc ignored)
        │       Read → pending tag4 → at END: SetUtf8Names(names)
        │       (store ← tag4; snapshots ← restored legacy projections)
        ▼
   store authoritative for UTF-8; legacy mirror = projection; reconcile on next save
```

---

## 4. Status of previously reported risks (ledger §21.4)

| ID | Risk | **Status on `f5ee0c5`** | Evidence |
|---|---|---|---|
| **R1** | Windows legacy-editor reseeding overwrites UTF-8 via lossy mirror | **Out of scope** (Windows-only; project is Linux/Arch) | Ledger §21.4; #110 |
| **R2** | Ensure/Reconcile failure silently omits tag-4 payload | **Fixed by merged PR #109** — verified in production call chain | `SaveGame.cpp:482–488` guard before `FM_Write:490`; `LoadOrSaveExtension:184`; `P64XSaveExtension::Write:95–102` encode-before-MAGIC; visible popup `:484`. Dynamic store tests + static order assertions exist (see §5) |
| **R3** | New-career reset precedes city-name publication; UTF-8 city slots update only at save | **Reproduced by production-linked test; latent in gameplay; no runtime fix justified** | `BeginSignupSheet` calls `ResetUtf8NamesFromLegacy` before the career's `LoadCityNames`. The `signup_reconciliation` scenario now reads the production `GetUtf8Names()` accessor immediately after real `LoadCityNames`/`PublishCityNames`, before `SaveGame`; all 128 slots retain the pre-load reset values while `g_cityNames` contains the newly published table (47 fixture entries plus cleared slots). This is an observable API-level mismatch, but the audited production call path has no intervening city-store reader: gameplay city-name consumers use `g_cityNames`; UTF-8 city names are consumed for persistence, after `PrepareUtf8NamesForSave` runs `ReconcileUtf8NamesWithLegacy`. Thus it is a latent synchronization interval, not a demonstrated player-visible failure. Validated Russian tables are CP1251-representable, making save-time repair lossless. `quick_start` remains a control: lazy initialization occurs after city loading and its UTF-8 city slots match. **The UTF-8 city store does have a gameplay consumer:** `TavernUtf8Chain::TryAuthoritativeName` (`src/town/TavernUtf8Chain.h:266–271`) resolves a `g_cityNames[i]` record to `GetUtf8Names().cityNames[i]`; tavern/event/mission text paths pass city records through this chain. The stale interval is therefore potentially observable by gameplay, not unreachable by design. The current signup-to-town path protects it by ordering `EnterPort`'s arrival `SaveGame` (whose `PrepareUtf8NamesForSave` reconciles before opening/writing the save) before `VisitTown` and tavern entry. This is an ordering dependency, not an absence of consumers. No runtime fix is justified while that production ordering is maintained; moving or bypassing the arrival save requires synchronization after successful city-table publication. |
| **R4** | Reconcile matches moved ship slots by legacy projection; distinct UTF-8 names with equal projection can swap | **Historical source-audit status; current wrapper paths regression-tested by PR #129** | `Utf8NamesStore.cpp:165–182` still uses byte equality for reconciliation. PR #129 creates two distinct UTF-8 names with the same CP1251 projection and executes real `RemoveShipFromFleet(0)` and `MakeFlagship(2)` paths; the production wrappers preserve identities and metadata before reconciliation. The residual requirement is that all future fleet mutations must use the corresponding UTF-8 wrapper. |
| **R5** | `|` in player name truncates legacy mirror on load | **Confirmed at the f5ee0c5 audit baseline; new-entry route fixed by PR #114** | At the historical baseline `InsertNameText` accepted `|`, while `SaveGame:491` writes `@PCNAME|` and `LoadSavedGame:563` tokenizes on `|`. PR #114 now rejects U+007C for new player-name keyboard input and paste, and `SetUtf8PlayerName` rejects it again at the store boundary. Existing P64X names containing `|` remain readable in the tag-4 store; full `SaveGame.cpp` legacy-description/load integration for those old saves is not covered by the new regression. |
| **R6** | gender/plural zeroed/stale across renames and second career | **Confirmed in source; partly inherited legacy behavior** | 3-arg `SetUtf8PlayerShipName` zeroes gender/plural (`Utf8Names.cpp:146–148`), matching legacy `EnterShipName:1168–1169` (intentional for user names). `NamePlayerShipsRevenge:368–378` sets `.text` only, leaves gender/plural from prior career. `MakeFlagship` gives promoted slot resource metadata while keeping its user UTF-8 name. Store carries no metadata |
| **R7** | Hall of Fame legacy-byte-only; non-legacy player name not preserved | **Confirmed limitation; unreachable via normal play** | `RetirementScreen:643` passes `&g_playerName` (legacy); `AddChampion:159`/`SaveChampions`→`LoadOrSaveStrings`. Input restricts player names to legacy repertoire → champion name always representable. Exotic loaded name → champion stores its lossy projection |
| **R8** | `MakeFlagship(0)` degenerate path desynchronizes names | **Not reproducible / obsolete (dead path) — destructive sequence confirmed but unreachable** | `GameGlobals.h:731–734`: "Nothing in the game writes either" (`g_hudClickAction`/`g_hudClickShip`) → HUD caller `SailingLoop:640` is dead. Only live caller `MakeFlagship(1)` (Tab, guarded `nShips>1 && nShips<=FLEET_SIZE`, `:763`). Trace of `MakeFlagship(0)` (self-capture, `nShips++/--`, stale `g_sTmpShipName` because `GetShipName` returns early on `ST_None`) is destructive **if** ever invoked with 0 |
| **R9** | `LoadSavedGame` reports success after failed legacy load; partial state remains | **Confirmed inherited behavior; requires runtime/oracle validation before contract change** | `SaveGame.cpp:527–528` comment + `:582` `return true` regardless of `ok`. Callers: `SailingLoop:470` (ignored), `:862` (checked but always true → `PrepareSailing` on partial state), `LoadSaveMenu:640` (ignored), `:134` (header-only, meaningful). "ERROR loading game." popup shown but game proceeds |

**Residual Package C observation (out of lifecycle scope, one line):** merged #111 kept the matching-branch deviations flagged pre-merge — `#else` branches now check `OpenText` (were unchecked), `LoadCityNames` uses a staged array for all configs, and the `&& !file.AtEnd()` loop guards lost their `#ifdef PIRATES_BUGFIX`. These affect the matching oracle, not name-lifecycle correctness; refer to Package C review.

---

## 5. Existing test coverage (verified)

**Compiled production sources** — both `test_p64x_save_integration.py` (`:696–699`) and `test_name_table_p64x_roundtrip.py` (`:161–164`) compile exactly:
`src/core/Utf8.cpp`, `src/core/Utf8NamesCodec.cpp`, `src/game/Utf8NamesStore.cpp`, `src/game/P64XSaveExtension.cpp`.

**Dynamic cases** (driver dispatch `:645–664`): regular tag-4 write; optional names don't suppress legacy chunks; oversized rejected before bytes; invalid CP1252 byte rejects init; reconcile preserves unchanged + tracks moves; reconcile failure atomic; CP1252 decode; **flagship promotion sequence (simulated via store APIs, not `GameState.cpp`)**; iron-man ordering/patch offset; legacy-without-extension; old-P64X-without-tag4; restore all 137; corrupt tag-4 atomic; unknown chunks skipped; duplicate tag-4 rejected; truncated extension no publish; load-save-load byte preservation; editor sync explicit CP1251; failed reset drops previous career; late city/fleet slot sync. `test_name_table_p64x_roundtrip.py:148` round-trips **real `CityNames_UTF8_ENU.txt`** through production codec/store.

**Static source-text assertions** (`SaveGameFailurePropagationSourceTests:787–831`): `PrepareUtf8NamesForSave` before `FM_Write`; error string present; `ok &= LoadOrSaveExtension()`; encode-before-MAGIC. These verify #109 ordering **textually**, not by executing `SaveGame.cpp`.

**Already covered well:** codec/container atomicity, tag-4 schema, CRC, store reconcile/move/reset semantics, real-resource round-trip, #109 save-refusal ordering (static).

---

## 6. Missing test coverage

1. **Wrapper coverage remains partial.** At the original audit baseline, `Utf8Names.cpp` wrappers were not compiled. PR #129 now compiles and exercises `MoveUtf8PlayerShipName` and the relevant `Get/Set` paths during fleet removal and flagship promotion, including snapshot reconciliation. Other wrapper APIs and unrelated lifecycle call sequences are not all covered.
2. **GameState fleet coverage remains partial.** PR #129 executes the real `RemoveShipFromFleet(0)` and `MakeFlagship(2)` functions; the existing harness also covers its declared capture/removal and flagship scenarios. It does not cover every ship index, every fleet permutation, or all possible `CaptureShip` / `GetShipName` interactions.
3. **`SaveGame.cpp` call chain is never executed** — `SaveGame`/`LoadSavedGame`/`LoadOrSaveExtension`/`PrepareUtf8NamesForSave` only static-checked; the full `New career → rename → Save → Load → Save → Load` sequence is not driven through production code.
4. **R3 city-name interval — covered by Task 3.** `signup_reconciliation` now checks the production UTF-8 accessor immediately after `LoadCityNames` and before save preparation, across all 128 slots. It reproduces the stale interval. `TavernUtf8Chain::TryAuthoritativeName` is a real gameplay consumer of the UTF-8 city store. Current gameplay ordering protects the consumer: arrival `SaveGame` reconciles before `VisitTown`/tavern entry. Thus the interval is latent only under the existing arrival-save ordering, and that dependency should be preserved or replaced with post-publication synchronization if the ordering changes. `quick_start` remains the control case.
5. **R4 collision — now covered by merged PR #129.** The historical gap was two distinct UTF-8 names sharing a legacy projection. The new cases execute production fleet removal and flagship promotion, then reconcile and verify identity preservation.
6. **R5 pipe — input/store portion covered by PR #114.** `tests/test_player_name_pipe.py` tests typed-input policy, clipboard filtering, store rejection, preservation of previously imported tag-4 values and P64X round-trip under CP1251/CP1252. The test does not execute the full `SaveGame.cpp` description/load chain for a pre-existing pipe-containing save.
7. **R6 metadata** — no second-career / rename / flagship gender-plural invariant test.
8. **R7 champions** — no UTF-8 champion persistence test (none exists by design).
9. **R8** — no reachability assertion/guard test for `MakeFlagship(0)`.
10. **R9** — no failed-full-load caller-behavior test.
11. **Load ordering** — city-table republish after tag-4 load (table changed between save/load) not tested.

---

## 7. Proposed production-linked test matrix

Harness rule (per project convention): **compile the real `.cpp`**, stub only engine/render/audio/SDL globals; no source-text assertions as a substitute for execution. ASan/UBSan variant recommended.

| # | Scenario | Production functions to compile & exercise | Expected invariant |
|---|---|---|---|
| T1 | New-career signup timing (R3) | `NameTables.cpp`: `LoadCityNames`,`PublishCityNames`,`NamePlayerShipsRevenge`; `Utf8Names.cpp`: `ResetUtf8NamesFromLegacy`,`EnsureUtf8NamesInitialized`,`GetUtf8Names`,`ReconcileUtf8NamesWithLegacy`; `NewGame.cpp`: `BeginSignupSheet`,`StoreUtf8PlayerName` | After `LoadCityNames`, `GetUtf8Names().cityNames` reflects published cities **or** reconcile-at-save repairs them losslessly; document which is the contract |
| T2 | QuickStart vs signup init | `GameState.cpp`: `InitializeGameData`; `NameTables.cpp`: `NamePlayerShipsRevenge`; `Utf8Names.cpp` wrappers | QuickStart store cities correct at init (lazy Ensure after load); signup cities stale until reconcile |
| T3 | Full lifecycle round-trip | `SaveGame.cpp`: `SaveGame`,`LoadSavedGame`,`LoadOrSaveExtension`,`PrepareUtf8NamesForSave`,`LoadOrSaveGameCore`; `Utf8Names.cpp`; `Utf8NamesStore.cpp`; `P64XSaveExtension.cpp`; `Utf8NamesCodec.cpp` | `New career → rename → Save → Load → Save → Load`: all 137 UTF-8 names byte-identical; tag-4 CRC stable; legacy core intact |
| T4 | #109 refusal in real chain | `SaveGame.cpp:SaveGame` with forced `ReconcileFromLegacy` failure (invalid legacy byte / oversize) | Returns false **before** `FM_Write`; existing save file untruncated; popup string set |
| T5 | Fleet capture/remove (R6) | `GameState.cpp`: `CaptureShip`,`RemoveShipFromFleet`,`AssignShipName`; `ShipSpawn.cpp`: `GetShipName`; `Utf8Names.cpp`: `SyncUtf8PlayerShipNameFromLegacy`,`MoveUtf8PlayerShipName` | Store/legacy/snapshots consistent after compaction over all 8 slots; gender/plural copied; trailing slot duplicate consistent |
| T6 | Flagship promotion (R6/R8) | `GameState.cpp`: `MakeFlagship`; `Utf8Names.cpp`: `Get/SetUtf8PlayerShipName` | `MakeFlagship(k>0)`: promoted UTF-8 at slot 0, old flagship UTF-8+metadata at last; legacy mirror consistent |
| T7 | `MakeFlagship(0)` guard (R8) | `GameState.cpp:MakeFlagship`; `GameGlobals` | Assert unreachable in current build (no writer of `g_hudClickAction`); if a guard is added, `MakeFlagship(0)` is a no-op or safely handled |
| T8 | Projection collision (R4) | `Utf8NamesStore.cpp:ReconcileFromLegacy`,`MovePlayerShipName`; `Utf8Names.cpp:ReconcileUtf8NamesWithLegacy`; `GameState.cpp:RemoveShipFromFleet` | Distinct em-dash and ASCII-hyphen names share a CP1251 projection; execute real `RemoveShipFromFleet(0)` and verify `MoveUtf8PlayerShipName` preserves the moved UTF-8 identity through reconciliation |
| T9 | Pipe in name (R5) | `NewGame.cpp`: `InsertNameText`,`HandleNameEditorKey`,`StoreUtf8PlayerName`; `Utf8NamesStore.cpp`; `P64XSaveExtension.cpp` | **Input/store acceptance covered by PR #114:** player keyboard and paste reject `|`; store boundary rejects it; old tag-4 values remain byte-exact. Full `SaveGame.cpp` description/load behavior for a legacy save already containing `|` remains untested. |
| T10 | Second career metadata (R6) | `NameTables.cpp:NamePlayerShipsRevenge`; `NewGame.cpp:BeginSignupSheet`,`EnterShipName`; `GameState.cpp:InitializeGameData` | gender/plural invariant after second career defined and asserted (reset vs inherit) |
| T11 | Champions (R7) | `HallOfFame.cpp`: `AddChampion`,`SaveChampions`,`LoadChampions`; `SaveGame.cpp:LoadOrSaveChampions`; `RetirementScreen.cpp:643` | Champion name = legacy projection; document limitation or verify additive UTF-8 chunk if adopted |
| T12 | Failed full load (R9) | `SaveGame.cpp:LoadSavedGame`; callers `SailingLoop.cpp:862`,`LoadSaveMenu.cpp:640` | Define contract: failed full load must not leave caller treating partial state as success |
| T13 | Load with changed city table | `SaveGame.cpp:LoadOrSaveExtension`; `NameTables.cpp:LoadCityNames`; `Utf8Names.cpp:SetUtf8Names`,`ReconcileUtf8NamesWithLegacy` | Define whether tag-4 cities are authoritative or re-derived from current resource at next save |
| T14 | Load reset failure | `SaveGame.cpp:211` (`ResetUtf8NamesFromLegacy` rc ignored) + no tag-4 | Store uninitialized → next save refused with diagnostic; no stale previous-session names |

---

## 8. Minimal prioritized fixes (only where a defect is demonstrated)

1. **R5 — new-entry path fixed by PR #114.** No further UI/store filter change is needed. Preserve the legacy save layout. The remaining characterization item is a full `SaveGame.cpp` load test for a pre-existing tag-4 player name containing `|`; do not expand scope to rewrite legacy descriptions without a demonstrated requirement.
2. **R3 — no runtime fix justified while arrival ordering is preserved.** A reachable gameplay reader already exists: `TavernUtf8Chain::TryAuthoritativeName` reads UTF-8 city names. Today, `EnterPort`'s arrival `SaveGame` reconciles the store before `VisitTown` and tavern entry; `PrepareUtf8NamesForSave` runs before the save file is opened, so the synchronization is not contingent on a successful file write. Preserve this ordering, or add transactional synchronization after successful city-table publication before changing/bypassing the arrival save. The test intentionally characterizes the current stale interval and should be revised if the contract is changed.
3. **R4 — current production wrappers verified by PR #129.** No change to byte-projection reconciliation was justified: the tested `RemoveShipFromFleet(0)` and `MakeFlagship(2)` paths preserve full UTF-8 identities through the synchronization wrappers. Keep this wrapper contract mandatory for future fleet mutations; add a corresponding production-linked regression for any new mutation path.
4. **R8 — no fix required now (unreachable).** Document the dead path; optionally add a defensive guard/static assertion so a future HUD writer cannot invoke `MakeFlagship(0)`. Acceptance: T7.
5. **R6 / R7 / R9 — decisions + tests, not blind fixes.** R6: define the gender/plural invariant for second career/flagship, then fix only what T5/T6/T10 prove. R7: explicit compatibility decision (documented limitation vs additive versioned UTF-8 champion chunk; legacy layout untouched). R9: audit callers + oracle the original exe before changing the documented "full load returns true" contract; prefer caller-side handling or an explicit out-param.

**Do not** propose global `String`/`WideString` changes, legacy save-format/layout changes, or schema changes. Tag 0–4 layout stays fixed.

---

## 9. Unresolved questions and confidence

| Question | Confidence | Notes |
|---|---|---|
| Is `MakeFlagship(0)` truly unreachable? | **High** (dead-path comment + 2 callers found) | Cheap confirmation: full-source grep for writers of `g_hudClickAction`/`g_hudClickShip` and any other `MakeFlagship` caller. I inspected the HUD/render/menu/sailing files; a whole-`src` grep is the acceptance step |
| Does R4 affect the audited production fleet mutations? | **Resolved for tested paths** | PR #129 exercises real `RemoveShipFromFleet(0)` and `MakeFlagship(2)` operations with equal CP1251 projections and verifies identities after reconciliation. It does not prove safety for future code that bypasses the wrappers. |
| Should tag-4 city names survive a changed resource table? | **Low (design decision)** | T13 must fix the contract before any code change |
| Original-exe behavior on failed load / tag-4 interop | **Unverified** | Oracle experiment required (ledger §19.4:1963); do not claim from Linux CI |
| R6 intended gender/plural invariant | **Low (design decision)** | Partly inherited legacy behavior; fix only what tests demonstrate |
| Resources submodule contents | **Not inspected** | Gitlink recorded (`9670b87…`); font/atlas coverage is Analyst 4 |

**Overall confidence at the historical audit baseline:** high for R2 (fixed), R3/R5/R6/R7/R9 (source-confirmed), R8 (unreachable); R4 projection collision is confirmed by the CP1251 encoder and its normal editor path, while production loss was not established at that time. **Post-baseline updates:** R5's new-entry portion is fixed by PR #114; R4's current fleet-removal and flagship-promotion wrapper paths are covered by merged PR #129; a full old-save `SaveGame.cpp` delimiter round-trip remains untested. All original line references are against main `f5ee0c5a000a922c2d6a4d9f387b8c30fa2cca3d`.

---

## 10. Production-linked test harness

**Current main baseline:** `3633002de7babedabe6c00bdb3363a232d1f5a2e`  
**Harness implementation baseline:** `963d2ded1182cd4b2c9c94dad8fd938c42051680` (extended by merged PR #129, commit `3633002de7babedabe6c00bdb3363a232d1f5a2e`)  
**Source:** `linux/tests/utf8_name_lifecycle.cpp` and its support/stub files.  
**CTest group:** `game.utf8_name_lifecycle.*`

The harness compiles production implementations of:

- `src/game/Utf8Names.cpp`, `Utf8NamesStore.cpp`, `GameState.cpp`, `NameTables.cpp`, `SaveGame.cpp`, `P64XSaveExtension.cpp`;
- `src/core/Utf8NamesCodec.cpp`, `String.cpp`, `Utf8.cpp`, and `Utf8Text.cpp`;
- `src/game/ShipSpawn.cpp`.

**Substituted boundaries:** deterministic in-memory file/asset streams; UTF-8 asset fixture reader; TextFileStream I/O; formatter description/UI output; renderer, audio, SDL cursor, watchdog and debug services.

**Nine separate-process CTest scenarios:**

| Scenario | Production path and principal assertion |
|---|---|
| `quick_start` | Loads name tables and invokes `NamePlayerShipsRevenge`; verifies 128 city slots and all eight default ship names |
| `signup_reconciliation` | Executes production reset and city publication; checks all 128 UTF-8 city slots against the published legacy table before any save reconciliation (reproduces the stale interval), then executes `SaveGame` and verifies reconciliation repairs the slots |
| `fleet_capture_remove` | Executes `CaptureShip`, `RemoveShipFromFleet`, wrapper synchronization and reconciliation across all eight slots, including legacy metadata |
| `flagship_promotion` | Executes `MakeFlagship(2)`; verifies promoted UTF-8 name and old flagship at the final active slot |
| `save_load_roundtrip` | Executes production Save→Load→Save→Load and verifies all 137 UTF-8 names and tag-4 payload identity |
| `failed_save_preparation` | Forces oversized legacy name validation failure; verifies SaveGame returns false without modifying the existing file |
| `failed_reset` | Forces a failed legacy-only reset after a prior career; verifies previous UTF-8 names are cleared and the next save is refused |
| `r4_collision_remove` | Executes production `RemoveShipFromFleet(0)` with two distinct UTF-8 names sharing a CP1251 projection; verifies moved identity and reconciliation |
| `r4_collision_flagship` | Executes production `MakeFlagship(2)` with colliding projections; verifies promoted/old flagship identities, metadata and reconciliation |

The harness does **not** execute the full `BeginSignupSheet`, `MMA_QuickStart`, complete `InitializeGameData` or full world-generation paths. T1 and T2 are boundary tests, not full gameplay journeys. T3 covers persistence of all 137 stored names but not an entire user-driven career creation/rename journey. `MakeFlagship(0)`, second-career metadata (T10), champions (T11), failed-load caller behavior (T12), and changed city resources (T13) remain outside the nine current scenarios. R4 collision coverage was added by PR #129. Task 3 now reproduces the R3 pre-reconciliation interval directly; it is observable through `GetUtf8Names()`, but no production gameplay consumer is reached before save-time reconciliation.

**Run:**

```bash
cmake --build build/linux --target utf8_name_lifecycle_check
ctest --test-dir build/linux --output-on-failure -R '^game\.utf8_name_lifecycle\.'
```

The test group validates the production name/persistence layer with engine boundaries stubbed; it does not establish visual rendering or full gameplay behavior.

---

*End of report.*
