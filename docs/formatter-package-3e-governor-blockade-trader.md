# Governor Package 3E — O40/O41 blockade and trader notices

**Audit case:** G3E-15  
**Scope:** O40 (Brig blockade notice) and O41 (trader sighting) only  
**Branch:** `feat/governor-blockade-trader-utf8`  
**Base:** `22b1c4ed917390c92df62c450a1386627a601ce1` (upstream `main`, after the nearest-enemy work)

## Production path

Both operations are emitted from `SpeakToLeader(int cityIndex)`, after the nearest enemy harbour has been selected and its map notice shown. The existing eligibility guard remains unchanged:

- the player allegiance matches the speaking Governor's nation;
- the enemy city is farther than `s_governorBlockadeMinDistance`;
- the speaking city has `CF_HasPort`.

The difficulty split also remains unchanged: Apprentice/Journeyman (0–1) use O41; Adventurer/Rogue/Swashbuckler (2–4) use O40.

### O40 — Brig blockade

The real `SpawnShip(cityIndex, ST_Brig)` producer runs first. Governor then writes destination, tipped-off flag, raider career, maneuverability and the production-selected starting city, and calls `GetShipName`. Only after those operations finish are the exact `NameRecord` snapshots for ship and city plus the enemy nationality saved.

The UTF-8 token order is `Name(ship)`, `Name(city)`, `ListIndex(nationality)`. Both name records retain their grammatical gender and plural metadata. The picture, animation, flash, wrapping, message-box ownership, sound stop and tavern highlight remain outside the formatting fallback.

### O41 — trader sighting

The real `SpawnTradeShip(cityIndex)` path performs its route selection, initial goods setup and name selection. Governor then applies enemy nationality, selects the trader hull using the original three-tier random expression, fills crew, cannons, cargo, maneuverability and gold, and snapshots the completed nationality and ship type.

The UTF-8 token order is `ListIndex(nationality)`, `ListIndex(ship type)`. City ship-tick update, picture, `GF_PassingTime`, all 150 `MoveShip` calls and clearing the flag remain outside the fallback callback. O40 and O41 use distinct `TownUtf8Chain` instances, so a failed chain replays only its own complete message.

For both operations the callback captures immutable formatter arguments and performs only the original `g_textFormatter.SetText` call. It does not rerun ship creation/name selection, RNG, city queries, mission state, flags, movement or presentation actions. Non-Russian and Pirate-Day paths call the original formatter directly and retain the original `WordWrap(40, 0)` path.

## Production-linked test coverage

The existing `formatter_package_3e_governor_check` target now links production `src/game/ShipSpawn.cpp` in addition to the actual Governor, formatter, StringTable, UTF-8 name conversion and WordWrap implementations. Stubs are restricted to the movement observation boundary (`MoveShip`) and UI picture selection (`SetMessagePicture`). The real `GetCityProsperity` and `GetCityNearShip` implementations are linked from `CityEconomy.cpp` and `ShipNavigation.cpp`.

G3E-15 tests cover:

- every difficulty value from Apprentice through Swashbuckler, including the 1/2 split;
- successful O40/O41 spawn and exhausted ship-slot failure for both;
- the three production-selected O41 trader hull classes and resulting ship fields;
- exact Russian O40/O41 output, name metadata, message coordinates and timeout;
- non-Russian and Pirate-Day legacy paths for both messages;
- an injected formatting failure in each message independently, comparing next RNG value, ship count/state, city ticks, flags, movement count, picture, animation, message box and highlight with the successful UTF-8 run.

The CTest source-contract check also verifies producer-before-snapshot ordering, token domains and order, independent chains, unchanged eligibility/difficulty gates, and that fallback callbacks contain only the original formatter call.

## Package 3 implementation ledger

This PR branch adds two audited operations to the last merged-main snapshot (277/325):

| Scope | Original | Migrated on this branch | Remaining |
|---|---:|---:|---:|
| Governor Package 3E | 83 | 37 | 46 |
| Package 3 total | 325 | 279 | 46 |

The merged-main count remains 277/325 until this PR is merged. This section records the PR branch implementation, not a claim that upstream `main` already contains it. CI status is tracked by the PR workflow.
