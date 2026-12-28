# Governor Package 3E — accepted read-only audit

**Status:** accepted by the project owner as a complete READ-ONLY audit on 2026-12-25. No implementation is authorized.  
**Repository:** knightofflamingsword-beep/pirates-archlinux  
**Pinned baseline:** `e5c2cc66c9fa67a8c6df719efb137b207a1d45a5`  
**Primary file:** `src/town/Governor.cpp`  
**Primary function:** `SpeakToLeader(int cityIndex)`  
**Platform scope:** Linux / Arch Linux only.

## 0. Executive summary

At the pinned baseline, `src/town/Governor.cpp` contains exactly **83 unique formatter calls: 45 SetText + 38 AppendText**. The source blob SHA is `8de4c9ac83a591f01d4e3f67fbb3184ccbd08ac5`. The inventory was re-counted from the pinned file using balanced call parsing; the O01–O83 mapping was reconciled against source positions, rather than inferred from an earlier summary.

The function is not one linear dialogue. It is a multi-branch scene/state machine with early returns, labels and goto transitions (`sayFarewell`, `nearestEnemy`, `fencingMaster`, `governorBusiness`, `grantEstate`). It has local formatting chains, standalone boxes, non-dialogue labels and route text, as well as helper-owned buffer writers.

The accepted migration contract is the **complete message chain and its buffer owner**, not an isolated SetText/AppendText call. A future UTF-8 implementation must preserve output ownership, append/overwrite behavior, the exact position of WordWrap and consumers, and gameplay side effects. Whole-chain formatting failure must not replay irreversible helper actions.

The following remain explicit implementation constraints:
- B1: the shared MT_NationAttacksTown case in DescribeNearbyDeliveryMission is stock-game-unreachable: the invasion producer creates a Mission in g_missions, not a DeliveryMission in g_deliveryMissions. The recorded upstream image scan reports no active type/targetCity writes in either examined compile (its scratch script is untracked and was not rerun). For externally edited/modded records the field contract remains unknown; do not substitute, clamp or type-convert it. See [provenance follow-up](deliverymission-provenance-audit.md).
- B2–B4: FormatUtf8 does not publish to g_strBuffer; local formatter calls interleave with raw strcat; helper writers have different ownership and side effects.
- B5–B13: per-fragment OnTextFormatted behavior, strict typed formatting, NameRecord metadata, token bounds/order, interactive helpers, append-only helper no-match behavior, romance snapshot semantics and locale separator behavior must remain explicit.
- B14: O75/O76 are conditional buffer replacements, but their consumer is unconditional whenever an active escort/attack mission exists. With another detailedType, the consumer displays the current g_strBuffer, which can contain helper output or text carried forward from an earlier chain. Do not clear it or skip the consumer.

No source files, tests, CMake, resources, localization files or saves were changed by the audit. No build, automated test, game run, runtime formatter check or visual parity test was executed.

## 1. Baseline and evidence

| Object | Pinned evidence |
|---|---|
| Governor.cpp | blob `8de4c9ac83a591f01d4e3f67fbb3184ccbd08ac5` |
| Russian localization/ru/text.ini | blob `7d5c482a0a7954c0fd935ef17c279ef1d6800ce8` |
| resources submodule | `9670b872380232611887a65837e1841314b07fe7` |
| original Assets/Pak/text.ini | blob `d0afff7ed37bef88139ee9c5cc79b72deb8a1fd1` |
| GameTypes.h | blob `d651048df9f3e808f25468682e243ba2474a25ba` |
| EventLog.cpp | blob `835e314bd2e35991aa68d81e278bcf6220e54431` |
| Missions.cpp | blob `7029ce5d53949d9ce77df76f348d06f51abf9ae8` |
| DeliveryMissions.cpp | blob `703e9e97c8f57027c7c616ec0ed725a8edfef23f` |
| TownLeaders.cpp | blob `0b486cbafff30e198d44f437a6039ffbb4c4bf42` |
| TextWrap.cpp | blob `907ce10a01958e6627a20092cc612a1aca6f95dc` |
| Utf8FormatName.h / .cpp | blobs `60ace379d196e5f6589135f6830556dc6bdd3737` / `45900c48d5fc1c1c4b2c1991b2fc470f30f02492` |
| Utf8FormatBuffer.h | blob `f92d143c945636d4ce0333f4e4560c9f5643edbc` |

Other supporting files inspected at the same baseline include GameState.cpp, SaveGame.cpp, CrewAllocation.cpp, Challenge.cpp, String/TextFormat implementation and MessageBox.cpp. File line references below refer to the pinned versions. The report distinguishes source-proven facts, static control-flow conclusions, proposed tests and unverified runtime behavior.

## 2. Complete inventory: O01–O83

Arguments are listed in the exact source order. An operation is an inventory item, not necessarily an independently migratable unit.

### 2.1 O01–O58

| ID | Line | Call | Format / role | Arguments in source order |
|---|---:|---|---|---|
| O01 | 272 | SetText | Rescued-daughter greeting: RANK + PCNAME | RankWith(stats.nation), g_playerName |
| O02 | 282 | SetText | Lost-city story prefix | — |
| O03 | 283 | AppendText | LOSTCITY map-piece sentence | (int)g_player.nLostCitiesFound |
| O04 | 286 | AppendText | Map-piece story ending | — |
| O05 | 295 | SetText | Rescued-daughter ring request: RANK + PCNAME | rank, player name |
| O06 | 309 | SetText | Ordinary governor greeting: RANK + PCNAME | rank, player name |
| O07 | 329 | SetText | Dynamic war-list prefix; four locale/layout variants | — |
| O08 | 345 | AppendText | Final “and” in run-on war list | — |
| O09 | 352 | AppendText | Spanish war-list item | — |
| O10 | 355 | AppendText | English war-list item | — |
| O11 | 358 | AppendText | French war-list item | — |
| O12 | 361 | AppendText | Dutch war-list item | — |
| O13 | 369 | SetText | No-war statement for R_None; replaces O07 | — |
| O14 | 371 | SetText | No-war statement for ranked player; replaces O07 | — |
| O15 | 389 | AppendText | Treaty-list introduction, run-on | — |
| O16 | 391 | AppendText | Final “and” in run-on treaty list | — |
| O17 | 397 | AppendText | Treaty-list colon heading, multiline | — |
| O18 | 401 | AppendText | NATIONALITY treaty item | current other-loop index |
| O19 | 434 | SetText | Pleased-event lead-in, run-on | — |
| O20 | 436 | SetText | Pleased-event lead-in, multiline | — |
| O21 | 447 | AppendText | “and” between pleased events, before DescribeLogEvent | — |
| O22 | 482 | AppendText | Positive reputation suffix | — |
| O23 | 486 | AppendText | Someday promotion line, RANK | rank + 1 |
| O24 | 488 | AppendText | Well-on-your-way line, RANK | rank + 1 |
| O25 | 490 | AppendText | Soon promotion line, RANK | rank + 1 |
| O26 | 513 | SetText | Offended-event lead-in; four layout variants | — |
| O27 | 521 | AppendText | “and” between offended events, before DescribeLogEvent | — |
| O28 | 531 | AppendText | Offense warning suffix | — |
| O29 | 568 | SetText | Letter of Marque base statement | — |
| O30 | 573 | AppendText | Pardon fee NUM + NATIONALITY + choices | cost, (int)stats.nation |
| O31 | 584 | AppendText | Purchase fee NUM + choices | cost |
| O32 | 618 | SetText | Promotion NATIONALITY + RANK | nation, updated rank |
| O33 | 622 | AppendText | RANKBONUS in NATIONALITY ports | RankWith(stats.nation), nation |
| O34 | 654 | SetText | First estate grant, NUM acres | standing * 50 |
| O35 | 657 | SetText | Estate increase, NUM acres | standing * 50 |
| O36 | 684 | SetText | Modern-only allegiance pledge: RANK + PCNAME + NATIONALITY | rank, player name, nation |
| O37 | 703 | SetText | Short nearest-enemy map notice | enemy nation, city name, direction |
| O38 | 707 | SetText | Long nearest-enemy map notice | enemy nation, city name, direction |
| O39 | 714 | SetText | CITYNAME route label, not dialog | enemy city name |
| O40 | 739 | SetText | Brig blockade: SHIPNAME + CITYNAME + NATIONALITY | temp ship name, enemy city, enemy nation |
| O41 | 765 | SetText | Trader sighting: NATIONALITY + SHIPTYPE | trader nation, trader ship type |
| O42 | 787 | SetText | Fencing-master invitation | — |
| O43 | 789 | AppendText | Fencing choices; choice 0 scratch, 1 practice | — |
| O44 | 799 | SetText | “Instructor” duel label, not dialog | — |
| O45 | 844 | SetText | Daughter invitation: BEAUTY + PCNAME + RANK | beauty, player name, danceRank |
| O46 | 853 | SetText | Stylish-hat ball invitation: BEAUTY | beauty |
| O47 | 858 | SetText | No-hat ball invitation: BEAUTY | beauty |
| O48 | 867 | SetText | Married-daughter invitation: BEAUTY; replaces prior invite | beauty |
| O49 | 882 | SetText | Apprentice dance tutorial | — |
| O50 | 906 | SetText | Dance-failure response: RANK + PCNAME | rank, player name |
| O51 | 958 | SetText | Repeat greeting: BEAUTY + RANK + PCNAME | beauty, RankWith(stats.nation), player name |
| O52 | 962 | SetText | “Darling!” repeat greeting: BEAUTY; replaces O51 | beauty |
| O53 | 974 | SetText | Jewelry wish: RANK + PCNAME | rank, player name |
| O54 | 976 | AppendText | Jewelry wish continuation | — |
| O55 | 979 | AppendText | No-jewelry answer | — |
| O56 | 982 | AppendText | APROP1 jewelry gift description | IT_Jewelry |
| O57 | 985 | AppendText | APROP2 jewelry gift description | IT_Jewelry |
| O58 | 987 | AppendText | “Ummm…” answer after nonzero inventory branch | — |

### 2.2 O59–O83

| ID | Line | Call | Format / args in source order | Chain, condition and consumer |
|---|---:|---|---|---|
| O59 | 995 | SetText | “Oh my goodness…”; no args | Jewelry give response when choice is GIVE and inventory is nonzero; separate box |
| O60 | 1015 | SetText | RANK, PCNAME; RankWith(stats.nation), g_playerName | Fiancé challenge, RP_GaveJewelry; start of O60–O62 |
| O61 | 1016 | AppendText | Fiancé attention sentence; no args | Continuation of O60 |
| O62 | 1018 | AppendText | Duel challenge sentence; no args | End of O60–O62; wrap 56, fiancé animation and daughter box |
| O63 | 1024 | SetText | Return/courage sentence; no args | Second separate box in RP_GaveJewelry branch; wrap 48 |
| O64 | 1033 | SetText | RANK, PCNAME; RankWith(stats.nation), g_playerName | RP_WonDuel; start of O64–O68 |
| O65 | 1035 | AppendText | Fiancé awaits by fountain; no args | Continuation of O64 |
| O66 | 1036 | AppendText | Injury concern; no args | Continuation |
| O67 | 1037 | AppendText | Fight response; no args | Choice 0, SUITOR_CHOICE_FIGHT |
| O68 | 1038 | AppendText | Forgot sword response; no args | Choice 1 |
| O69 | 1064 | SetText | “Fiance”; no args | Duel setup label, not dialog; immediately before Duel |
| O70 | 1075 | SetText | RANK, PCNAME; RankWith(stats.nation), g_playerName | Lost-duel response, beginning O70–O71 |
| O71 | 1077 | AppendText | Younger-sister / farewell sentence; no args | End of O70–O71; wrap 48 and daughter box |
| O72 | 1145 | SetText | RANK, PCNAME; RankWith(stats.nation), g_playerName | Marriage proposal prompt; choices and wrap 48 |
| O73 | 1152 | SetText | RANK, PCNAME; RankWith(stats.nation), g_playerName | Proposal accepted; timed daughter box |
| O74 | 1158 | SetText | Wedding pronouncement; no args | Wrap 40, then PlayWeddingScene; not an ordinary governor box |
| O75 | 1201 | SetText | SHIPTYPE, SHIPNAME, CITYNAME; ship type, g_sTmpShipName, destination city | Only when active mission detailedType is MT_DeliverUltimatum |
| O76 | 1207 | SetText | SHIPTYPE, SHIPNAME, CITYNAME; ship type, g_sTmpShipName, destination city | Only when active mission detailedType is MT_DeliverPeaceProposal |
| O77 | 1241 | SetText | NATIONALITY, CITYNAME; recipient, target city | New mission; RelationOf(governor nation, target nation) == WP_War; start C12 |
| O78 | 1244 | AppendText | SHIPTYPE, SHIPNAME; spawned ship type and name | Peace-proposal continuation; start of delivery-ship sentence |
| O79 | 1248 | SetText | NATIONALITY, CITYNAME, NATION; recipient, target city, recipient again | New mission; opposite relation branch; start C13 |
| O80 | 1251 | AppendText | SHIPTYPE, SHIPNAME; spawned ship type and name | Ultimatum continuation |
| O81 | 1255 | AppendText | Vessel-arrival sentence; no args | Common suffix for C12/C13 |
| O82 | 1256 | AppendText | Escort / no-escort choices; no args | End of C12/C13; choice 0 escorts |
| O83 | 1284 | SetText | RANK, PCNAME; RankWith(stats.nation), g_playerName | sayFarewell; box shown only for DAUGHTER or ALONE, not NONE |

Special consumers:
- O39 is supplied to ShowCityRouteOnMap, not a dialog box.
- O44 and O69 are duel setup labels.
- O74 is consumed on the wedding-scene path.
- O75/O76 are alternative messages about an already active mission; they are not the new-mission chains C12/C13.
- O83 is formatted on entry to sayFarewell but may not be displayed when farewell is NONE.

## 3. Chain map C01–C13

C01–C13 are 13 local composite formatter chains, not a complete partition of all 83 operations. Standalone messages, route/duel labels and helper-owned output remain outside these chain IDs.

| Chain | Operations | Branch / message ownership | Consumer and external writes |
|---|---|---|---|
| C01 | O02–O04 | Rescued daughter; lost-city count < 4 | Wrap 56, daughter box, then GiveMapPiece |
| C02 | O07–O18 | Diplomatic war/treaty summary | Wrap 48 and war box; raw strcat separators/newline |
| C03 | O19/O20, O21, O22–O25 | Pleased-event list and standing | Wrap 52 and congratulation box; DescribeLogEvent appends |
| C04 | O26–O28 | Offended-event list | Wrap 52 and offense box; DescribeLogEvent appends |
| C05 | O29–O31 | Letter of Marque | Wrap 48; conditional offer box |
| C06 | O32–O33 | Promotion | Wrap 48 and promotion box |
| C07 | O42–O43 | Fencing-master offer | Wrap 48 and choice box |
| C08 | O53–O58 | Jewelry request and response | Wrap 56 and daughter choice box; O55/O56/O57 conditional alternatives |
| C09 | O60–O62 | Fiancé challenge first message | Wrap 56 and daughter box |
| C10 | O64–O68 | Suitor duel invitation and choices | Wrap 56 and choice box |
| C11 | O70–O71 | Lost-duel response | Wrap 48 and daughter box |
| C12 | O77, O78, O81, O82 | New peace-proposal errand | Wrap 58 and governor choice box; SpawnDeliveryMission precedes text and must not be replayed |
| C13 | O79, O80, O81, O82 | New ultimatum errand | Same consumer; mutually exclusive start with C12 and common suffix O81/O82 |

C12 and C13 replace the earlier incorrect mapping: they are two alternative new diplomatic mission text chains at lines 1241–1256. O75/O76 remain independent existing-mission notices.

Other standalone operations include O01/O05/O06; O13/O14 as replacement alternatives within C02; O37/O38; O39; O40/O41; O44; O45–O52; O59; O63; O69; O72–O74; O75/O76; and O83. A dialogue branch may contain several independent windows.

Direct buffer writes:
- C02 uses direct strcat for commas, bullets, punctuation and its final newline.
- C03/C04 use direct strcat for punctuation; DescribeLogEvent appends each event description into the existing buffer.
- C12/C13 share O81/O82 exactly once after the selected prefix/ship fragment.
- Preserve the order of all formatter calls and direct buffer writes.

## 4. External helper writers and safe fallback

### 4.1 DescribeLogEvent(eventIndex) — EventLog.cpp

Append-only text writer. The caller owns the lead-in, conjunction, selection order and final punctuation. The helper owns the event-specific description; it may add a dash prefix and newline when LogLinesAreDashed() requires it. It does not own the Governor box or WordWrap.

Relevant conditional families include:
- city events: immigrants, malaria, governor outcome, attacks, crops, reinforcements, gold, bounty;
- relations: city capture, wars, truces, peace treaties, cancellations and amnesty;
- ship events: attack, capture and sinking, including mission-type-specific text and generic ship fallback;
- visited cities: haven, village, mission, settlement and town;
- promotion / Letter of Marque; item APROP1/APROP2 selection; specialist recruitment;
- captured villain: criminal, Raymondo, Mendoza or Montalban;
- daughter meeting, duel, rescue and marriage;
- treasure, relative rescue, captured town, top-pirate defeat, marooning/imprisonment;
- fleet/silver-train location, smuggler, top-pirate base, villain sighting and bounty offered.

Important payload branches to preserve include LE_WarDeclared and LE_PeaceTreatySigned (arg2 distinguishes player-delivered vs nation-vs-nation events), captured/sunk ship mission variants, LE_PlayerVisitedCity, LE_PlayerGotPromoted, LE_PlayerGotItem, LE_PlayerCapturedVillain, LE_PlayerCapturedTown, LE_PlayerMaroonedOrImprisoned, LE_VillainSeenInCity and LE_BountyOfferedForCharacter. Do not reorder selected events or normalize payloads.

This helper is text-only for the inspected event index and can be considered for cached reformatting if the exact selected event indexes and ordering are snapshotted. Do not assume all other helper writers have the same property.

### 4.2 DescribeNearbyDeliveryMission(cityIndex, maxDistance, missionTypeFilter) — Missions.cpp

Append-only writer. It scans delivery mission slots from 1 upward; candidate.type must be positive and satisfy the filter (Governor passes -1). A candidate must have distance strictly less than maxDistance; the nearest replaces the previous one only when strictly nearer, so ties keep the first scanned slot. No match returns 0 without appending or clearing the caller's existing buffer.

For Governor, maxDistance is 154 and filter is -1. Supported descriptions include medicine, seedlings, immigrants, amnesty, troops, new governor, nation attacks town, pirate attack and Indian attack. Some ship-bearing variants call LaunchDeliveryShip when delivery.ship == -1; the helper may set SF_Rumoured after formatting when shipIndex > 0.

A positive nearest index does not itself guarantee text: the switch has no default. Use a supported switch type when testing a helper hit that appends a fragment.

Important ownership distinction: this helper selects from g_deliveryMissions. The active Governor errand later reads g_missions[town.escortOrAttackMission]. They are separate arrays/records and must not be assumed to describe the same mission.

**Safe decision:** do not rerun this helper to recover text. It may launch a ship or mutate rumour flags for other supported delivery types, so keep the helper and its owner chain on the legacy path unless a one-time action result and immutable text replay boundary are introduced. The MT_NationAttacksTown case itself has no stock-game DeliveryMission producer; preserve it defensively for nonstandard loaded/edited states without inventing a field contract.

### 4.3 CreateMendozaQuest(cityIndex) — Missions.cpp

Owns the kidnapping plea text and may reuse or create a Mendoza mission, ship, quest state and event log entry. It builds its message through its own SetText/AppendText sequence, then returns a ship index. The Governor wraps and displays the result and maps choice 1 to accept, 0 to decline.

**Safe decision:** never rerun this helper for formatting fallback. Keep the helper and consuming rescue-plea chain legacy until a one-time quest transaction can expose a pure, immutable text result.

### 4.4 ReceiveGiftFromDaughter(cityIndex, scoreLevel) — TownLeaders.cpp

Interactive helper with its own choices, boxes, animation/picture branches, buffer clears and gameplay updates. It may call nested quests, grant map pieces or items, alter inventory/flags/logs, consume RNG and change romance-related state. Its return value is a gameplay/result flag, not a string length or formatted output.

**Safe decision:** keep the entire helper interaction and its caller integration legacy. Do not rerun it or nested quest writers for text fallback.

### 4.5 General cache/replay rule

For a helper that owns gameplay side effects:
1. Execute the action/helper once.
2. Preserve selected branch, choices, indexes, returned IDs and all immutable output inputs.
3. Never re-enter the helper to restore text.
4. Retry only from cached data through a pure formatter.
5. If no pure replay input exists, retain the whole owner chain on legacy formatting.

Undoing RNG, quest creation, ship launch, inventory, message boxes or log events is not a valid fallback strategy.

## 5. Dynamic lists and exact selection behavior

### 5.1 Wars and treaties

Both lists use two passes: first count, then emit in ascending nation index order (0 up to but excluding NAT_Pirate). War uses WP_War; treaty uses WP_PeaceTreaty.

- War count 0: replace the prefix with O13 or O14 depending on rank.
- Treaty count 0: emit no treaty heading or item.
- One item: no conjunction.
- Two items: final “and”.
- Three/four items: commas and final “and” in run-on English.
- Multiline locales use the heading and one bullet per item.
- Raw strcat punctuation is interleaved with formatter appends and must remain in the same order.

### 5.2 Pleased events — exact told semantics

The source loop is bounded by event > g_logEventCount - s_governorPleasedEvents, with s_governorPleasedEvents == 15, and event > 0. It starts at newest index (count - 1) and, under the loop condition, can visit at most 14 candidate indexes (count - 1 through count - 14), stopping after two accepted events.

The local told starts at -1 and is updated only when an event is accepted. A candidate is eligible only when its pleased bit includes the Governor nation. Duplicate suppression compares only the candidate against the last accepted event's (type,arg1):
- arg2 is ignored;
- a non-pleased candidate is skipped and does not update told;
- the immediately next accepted duplicate key is skipped;
- the same key may be accepted again after a different event becomes the last accepted event;
- this is not a global set of every key already seen.

Do not simplify this into a global dedupe set or change the scan boundary.

### 5.3 Offended events

The loop uses event > g_logEventCount - s_governorOffendedEvents with s_governorOffendedEvents == 16, plus event > 0. It can inspect indexes count - 1 through count - 15, accepting at most two matching offended bits. There is no told/deduplication check. Warning suffix O28 is added only when offences != 0.

### 5.4 Other dynamic selection

- Letter of Marque cost counts other nations' commissions in ascending index order, doubles accumulated cost per other commission, applies favor and difficulty rules, and shows the offer only when gold is sufficient.
- Nearest enemy selection scans major cities ascending and replaces only for a strictly closer qualifying enemy port; ties keep the earlier city.
- Daughter item candidates are random distinct eligible special item indexes, bounded by the clamped score level; the candidate sequence must not be reordered.
- Nearby delivery mission selection scans slot order and uses strict distance comparisons; ties keep the first candidate.
- Recipient/hunter mission loops, target selection, ship choice and random draw order are gameplay behavior and not formatting inputs to recompute.

## 6. Token types, argument positions and bounds

Definitions are from pinned Russian text.ini, cross-checked with original Assets/Pak/text.ini and TextFormat token kinds.

| Token | Kind | Typed argument | Cardinality / rule |
|---|---|---|---|
| RANK, RANKBONUS | __VAR | ListIndex | 10 values, indexes 0–9 |
| NATIONALITY | __VAR | ListIndex | 8 values, indexes 0–7 |
| NATION | __VAR | ListIndex | 5 values, indexes 0–4 |
| LOSTCITY | __VAR | ListIndex | 4 values, indexes 0–3 |
| DIRECTION | __VAR | ListIndex | 8 values, indexes 0–7 |
| SHIPTYPE | __VAR | ListIndex | 27 values, indexes 0–26 |
| BEAUTY | __VAR | ListIndex | 3 values, indexes 0–2 |
| APROP1, APROP2 | __VAR | ListIndex | 17 values, indexes 0–16 |
| NUM | __NUM | Number(int) | signed integer |
| PCNAME | __MALE | validated Name | NameRecord metadata required |
| CITYNAME, SHIPNAME | __PER | validated Name | NameRecord metadata required |

External helper tokens include ANATIONALITY, TOP10, EVILNAME, NPCNAME, SPEC, RELATIVE, ARELATIVE, PROP1–PROP3, CHAR, MONTH and BEAUTY, with typed producers described in the source report.

Positional rules that must not be normalized:
- O45: BEAUTY, PCNAME, RANK.
- O51: BEAUTY, RANK, PCNAME.
- O36: RANK, PCNAME, NATIONALITY.
- O32: NATIONALITY, RANK; O33: RANKBONUS, NATIONALITY.
- O79: NATIONALITY, CITYNAME, NATION. The same recipient integer is supplied twice but uses two different token lists.
- O75/O76: SHIPTYPE, SHIPNAME, CITYNAME.
- O77: NATIONALITY, CITYNAME; O78: SHIPTYPE, SHIPNAME.
- O79/O80 are not equivalent to O77/O78; O79 has a third NATION argument and different branch text.
- O37/O38: nation list index, person-name record, direction list index.

PCNAME, CITYNAME, SHIPNAME and helper name tokens must be constructed through Utf8FormatName::TryCreate. Do not reinterpret legacy String bytes as UTF-8. Preserve gender/plural metadata; failure selects the whole owner-chain fallback.

### 6.1 daughterBeauty boundary

GameTypes.h declares daughterBeauty as an int with the documented values 0=plain, 1=attractive, 2=beautiful. Normal city initialization writes rand() % 3, so this initialization produces 0..2.

EventLog.cpp LE_PlayerMarried formats g_cities[arg1].daughterBeauty & 3. This is a bitwise AND, not modulo 4; it can evaluate to 3 if the low two bits of the loaded/stored value are 11. BEAUTY has only three entries (0..2).

SaveGame serializes g_cities as raw data and the inspected load path does not validate/clamp daughterBeauty. ReceiveGiftFromDaughter modifies a local effective-beauty variable rather than writing its adjusted value back to the city field. No other writer was found in the inspected files, but this is not a proof that no writer exists anywhere in the repository.

Preserve the exact & 3 expression. Do not clamp or replace it with % 3. Separate % 4 uses in StartGovernorSceneSounds and local Governor beauty calculations have different consumers and do not change the LE_PlayerMarried expression.

## 7. Gameplay and scene invariants

Formatter work must not alter:
1. city/nation dispatch, early returns, labels, goto targets or four-crown scope;
2. g_warPeace read order, relation state, atWarMask, counts or event-log contents;
3. ascending nation/city/mission order, newest-first event scan, strict tie stability and told semantics;
4. standing formulas, promotion thresholds, favor, gold, rank, morale, acreage and promotion bookkeeping;
5. mission recipient/hunter loops, target selection, flags, ship type and RNG draw order;
6. mission/ship ownership, SF_FollowingPlayer, SF_Rumoured and route calls;
7. romance local snapshot versus live town.romanceProgress behavior, daughter flags, marriage flags and score/favor changes;
8. random daughter item selection, candidate order, inventory and reward calculation;
9. choice indexes and actions: Letter pass=1; fencing practice=1; ball accept=0/retreat=1; jewelry give=0; suitor fight=0; rescue accept=1/decline=0; proposal ask=0; escort=0;
10. duel arguments/outcomes, camera, animation, audio, wedding music, scene cleanup and GF_InTownScene;
11. helper call positions and all helper-owned side effects;
12. legacy save layout, serialized data or P64X schema.

Do not correct grammar, punctuation, stale mission descriptions, malformed helper arguments, spelling or unrelated gameplay quirks in this migration. Record them as risks and preserve existing behavior.

## 8. Risks and required handling

| ID | Severity | Risk / required handling |
|---|---|---|
| B1 | Scoped to nonstandard states | The MT_NationAttacksTown case is not reached through the established stock producer flow: the invasion is a `Mission`, not a `DeliveryMission`. External edited/modded records have no proven `ship` domain. Preserve source behavior defensively; no guessed typed index or repair. |
| B2 | Blocking | FormatUtf8 returns Utf8Text and does not publish to m_output/g_strBuffer. Compose owned UTF-8 text and explicitly publish complete output before consumers. |
| B3 | Blocking | AppendText interleaves with direct strcat(g_strBuffer,...). Compose the entire owner chain in source order, including punctuation and separators. |
| B4 | Blocking | External helpers write, append or clear buffers and have differing side effects. Integrate them deliberately or retain their owner chains on legacy. |
| B5 | High | OnTextFormatted runs for each legacy SetText/AppendText fragment; FormatUtf8 does not. Preserve per-fragment behavior for English US/Canada and Talk Like a Pirate Day, or keep those modes legacy until parity is demonstrated. |
| B6 | High | Typed formatter has strict token, argument-kind/count, list-bound, name-metadata and capacity validation. On any failure, discard the complete staged chain and use a whole-chain legacy fallback. Do not mix prefixes. |
| B7 | High | NameRecord metadata is required. Use Utf8FormatName::TryCreate; do not treat legacy bytes as UTF-8. |
| B8 | High | Token lists have different cardinalities. Use token-specific ListIndex and explicit bounds. |
| B9 | Medium | Similar prose can have different argument order, notably O36/O45/O51/O79. Test each exact position. |
| B10 | High | ReceiveGiftFromDaughter is interactive, clears buffers and mutates game state. Keep its whole interaction legacy unless a one-shot result/replay interface exists. |
| B11 | High | DescribeNearbyDeliveryMission is append-only; no-match returns 0 without clearing or replacing the caller buffer. Test pre-seeded buffers and do not rerun its side effects. |
| B12 | Medium | Local romance snapshot differs from live town.romanceProgress. Do not recompute or substitute. |
| B13 | Medium | Run-on English and multiline locales put separators/newlines in different positions. Compare complete pre-wrap and post-wrap output. |
| B14 | High | O75/O76 are conditional SetText replacements, while WordWrap/ShowGovernorBox/StopTownDialogSounds/ShowShipRouteOnMap are unconditional within active mission block. For other detailedType values, preserve the current g_strBuffer; it can contain helper append output or a previous chain. Do not clear, early-return or skip the consumer. |

## 9. B1 and helper boundaries in more detail

### 9.1 MT_NationAttacksTown / delivery.ship — stock-game reachability resolved

The shared producer/provenance question is resolved for the unmodified stock game path; see [DeliveryMission provenance audit](deliverymission-provenance-audit.md).

- `SpawnDeliveryMission(..., MT_NationAttacksTown)` creates a `Mission` in `g_missions`; `MarkDeliveryMissionShip()` updates that mission and its ship. It does not create a `DeliveryMission`.
- The upstream original-image scan note reports no active `g_deliveryMissions.type/targetCity` writes in either examined compile. The cited scratch scan script is not tracked and the scan could not be independently repeated.
- No provenance-confirmed original save containing `MT_NationAttacksTown` in `g_deliveryMissions` was found. Thus the formatter case passing `delivery.ship` to `NATIONALITY` is present in source but stock-game-unreachable on the established producer path.
- The shared postlude still interprets positive `delivery.ship` as a ship index for `SF_Rumoured`; this does not establish any contract for a hand-crafted record. No OOB is confirmed in stock gameplay.
- For editor/mod/memory-created records, the field domain remains unknown. Do not substitute `targetStats.nation`, clamp, type-convert to `ListIndex`, or alter the postlude by guess. Preserve the legacy case defensively if such nonstandard states are within the compatibility scope.

The helper as a whole remains side-effecting for other supported cases. Its caller must still execute it at most once; the cached-result/pure-text fallback boundary remains an independent implementation constraint.

### 9.2 daughterBeauty

The confirmed normal initializer range 0..2 does not prove all historical/raw saved values are in range. The expression & 3 can return 3 for some persisted values; that is a potential invalid BEAUTY index, not proof that normal play reaches it. Preserve source behavior and keep the uncertainty visible.

### 9.3 Helper fallback decision

- DescribeLogEvent: may be reformatted from snapshotted event indexes because the inspected helper is a text writer; keep selection/order and all payload inputs fixed.
- DescribeNearbyDeliveryMission: do not call again; may launch ships and set rumour flags. Keep helper/caller buffer path legacy until a one-execution cached-result boundary exists.
- CreateMendozaQuest: do not call again; quest, ship, RNG and event effects are not replay-safe. Keep helper plus plea consumer legacy until a pure text snapshot is available.
- ReceiveGiftFromDaughter and nested quest writers: do not call again; keep the full interactive helper and caller integration legacy.

## 10. Supplemental accepted finding — O75/O76 unconditional consumer

This addendum closes the final review question for Package 3E. Pinned source positions: Governor.cpp lines 1189–1216; Missions.cpp lines 249–347; TextWrap.cpp lines 169–236; MessageBox.cpp around lines 557–558 and 965.

### 10.1 Exact sequence

1. DescribeNearbyDeliveryMission(cityIndex, s_governorDeliveryReach, -1) may append to g_strBuffer. On no candidate it returns 0 without touching the caller buffer.
2. strcpy(g_townSceneDialogText, "") clears a different buffer; g_townSceneTextPending = 1 and farewell assignment do not clear g_strBuffer.
3. At governorBusiness, PlayTownSceneAnimation and GetShipName do not replace g_strBuffer; GetShipName writes g_sTmpShipName.
4. O75 SetText runs only for MT_DeliverUltimatum. O76 SetText runs only for MT_DeliverPeaceProposal. Each replaces the earlier g_strBuffer.
5. WordWrap(48,0), ShowGovernorBox, StopTownDialogSounds and ShowShipRouteOnMap are unconditional inside town.escortOrAttackMission > 0. They do not depend on O75/O76.
6. ShowGovernorBox is a thin wrapper around ShowMessageBox and passes no separate text argument. ShowMessageBox reads g_strBuffer, saves a copy, splits text for display and restores the saved copy before returning.

### 10.2 Carry-forward is source-supported

The RP_GaveJewelry branch formats and displays the fiancé challenge, then SetText replaces it with the separate return/courage message O63 and displays that second box. ShowMessageBox restores g_strBuffer after display. The saved local romance snapshot remains RP_GaveJewelry, so the later daughter-gift condition explicitly excludes this branch; the proposal condition does not match either. The function can then reach DescribeNearbyDeliveryMission without another SetText or g_strBuffer clear.

This proves that carry-forward from a preceding formatter chain is possible in the source path. It does not prove that every combination with a particular active mission occurs in an ordinary playthrough; that combination requires runtime reproduction.

### 10.3 Buffer outcomes

Let P be g_strBuffer immediately before DescribeNearbyDeliveryMission, H the helper text appended by a supported switch branch, and W(x) the result of WordWrap(48,0).

| Active mission detailedType | Helper result | Buffer after O75/O76 | Text consumer receives |
|---|---|---|---|
| MT_DeliverUltimatum | Hit and append | O75 replaces prior text | W(O75) |
| MT_DeliverUltimatum | No match | O75 replaces P | W(O75) |
| MT_DeliverPeaceProposal | Hit and append | O76 replaces prior text | W(O76) |
| MT_DeliverPeaceProposal | No match | O76 replaces P | W(O76) |
| Other detailedType | Hit with supported helper type | No replacement; P + H remains | W(P + H) |
| Other detailedType | No match | No replacement; P remains | W(P) |
| Other detailedType | No match and P empty | Empty buffer remains empty | empty-text consumer |

A positive helper return also needs a supported switch type to guarantee an append; the switch has no default. The helper searches g_deliveryMissions, while the active errand block reads g_missions[town.escortOrAttackMission]. Do not conflate these records.

### 10.4 Required G3E-28 test extension

Cover:
- active MT_DeliverUltimatum and MT_DeliverPeaceProposal, each with pre-seeded P and helper hit/no-hit cases; O75/O76 must overwrite both P and any H;
- an active mission with another detailedType, with a supported helper hit (for example MT_DeliverMedicineMan) and with helper return 0;
- for the other detailedType, verify P+H and P respectively reach WordWrap and ShowGovernorBox unchanged except for wrapping;
- an empty P/no-hit case remains empty;
- capture buffer before helper, after helper, after conditional O75/O76 section, after WordWrap and at ShowGovernorBox entry;
- assert StopTownDialogSounds and ShowShipRouteOnMap are still called for every detailedType when active mission exists.

The helper-hit fixture should use a supported delivery type. Set the separate active g_missions record independently so the test does not pretend the g_deliveryMissions selection and active errand are the same object.

### 10.5 Migration consequence

B14 is a real output/buffer compatibility requirement. A UTF-8 staging adapter must reproduce the conditional overwrite and unconditional consumer structure. Do not introduce buffer clearing, an early return, a default message or a skipped route/box call for unrecognized detailedType. B2, B3, B4 and B11 all apply at this boundary.

## 11. Production-linked test plan — proposals only

No test in this table was added or run. A future harness must call the actual SpeakToLeader path and production formatter/helper code. It may stub only narrow renderer/audio/map/scene/duel boundaries and must snapshot g_strBuffer, choices, RNG, state, missions, ships, flags, romance, inventory, log events and side-effect order.

| Test | Scenario | Key assertions |
|---|---|---|
| G3E-01 | Entry dispatch | Correct delegate/return for pirate haven, settlement, Jesuit, Indian, unsupported and crown city |
| G3E-02 | Rescued daughter | Lost-city counts 0/3/4, marriage, map-piece and early-farewell boundaries |
| G3E-03 | War summary zero | O13/O14 replacement, no empty treaty item |
| G3E-04 | War cardinality | 1–4 wars, ascending order, separators and atWarMask |
| G3E-05 | Treaty cardinality | 0–4 treaties, heading and conjunction rules |
| G3E-06 | Locale layout | Run-on English vs multiline Russian, separators and wrap |
| G3E-07 | Pleased events | Exact told semantics, duplicates, skipped candidates, scan bound and two-event cap |
| G3E-08 | Offended events | No dedupe, scan bound, two-event cap and warning suffix |
| G3E-09 | Standing | Someday / well-on-way / Soon boundaries, R_None and Duke, Modern knobs |
| G3E-10 | Letter of Marque | Other commissions, favor, cost cap, Apprentice and gold boundary |
| G3E-11 | Promotion | Rank/ties/gold, favor, morale, flags, allegiance and log |
| G3E-12 | Estate | Zero/nonzero acreage and Modern reset behavior |
| G3E-13 | Pledge | Modern guard, CanPledge, accept/decline side effects |
| G3E-14 | Nearest enemy | No enemy, distance 29/30, ties, port flags and route label |
| G3E-15 | Blockade / trader | Difficulty, spawn success/failure, random class and ship state |
| G3E-16 | Fencing master | Lost duel, difficulty boundary, choices and duel side effects |
| G3E-17 | Daughter eligibility | Flags, romance, rank, hat and skill |
| G3E-18 | Ball invitation | Beauty/hat/rank/marriage, first meeting and accept/retreat |
| G3E-19 | Dance outcome | Score boundaries, failure/success, gift level and progress |
| G3E-20 | Jewelry | Inventory 0/1/2, APROP source and choice order |
| G3E-21 | Fiancé sequence | GaveJewelry, WonDuel, refuse/fight, win/loss |
| G3E-22 | Kidnapped | CreateMendozaQuest once, ship state, choice and quest effects |
| G3E-23 | Gift helper | Beauty/score, map, Montalban, items, criminal mission, buffer clears |
| G3E-24 | Proposal / wedding | Accept/decline, music, marriage flags and event |
| G3E-25 | Nearby mission picker | No match, nearest, ties, slot order |
| G3E-26 | Nearby mission types | Each supported type, launch conditions, name and rumour flag |
| G3E-27 | B1 characterization | MT_NationAttacksTown delivery.ship: no unproven typed index, no repair |
| G3E-28 | Existing errand consumer | O75/O76, unknown detailedType, helper hit/no-hit, carry-forward P and unconditional route/box |
| G3E-29 | New errand generation | Recipient/hunter loops, target, mission, detailedType and RNG |
| G3E-30 | Farewell | Nation phrases, NONE/ALONE/DAUGHTER and conditional box |
| G3E-31 | Name metadata | Gender/plural, invalid metadata and codepage conversion |
| G3E-32 | Token bounds | Min/max/one-past, wrong kinds and OOB rejection |
| G3E-33 | Chain atomicity | First/middle/last fragment failure, capacity and no stale prefix |
| G3E-34 | Hook parity | Russian, English US/Canada and Talk Like a Pirate Day |
| G3E-35 | Complete buffer parity | Pre-wrap, post-wrap, box, route, duel and scene consumers |

G3E-07 must include:
1. consecutive eligible events with same (type,arg1): second skipped;
2. same pair but different arg2: second still skipped;
3. same key after a different accepted event: may be accepted;
4. same type/different arg1: may be accepted;
5. candidate without pleased bit: skipped and told unchanged;
6. non-pleased event between identical keys: does not change last accepted event;
7. literal event > count - 15 and event > 0 bounds, maximum two accepted events.

For tests exercising helper integration, keep production DescribeLogEvent / DescribeNearbyDeliveryMission / CreateMendozaQuest / ReceiveGiftFromDaughter linked where specified; do not mock away the very ownership boundaries under test. Assert the absence of duplicate game actions on formatting failure.

## 12. Staged implementation discussion — not authorization

### Part A — formatter integration seam
Create a chain builder around typed FormatUtf8 arguments, validated names and owned storage; include raw separators and exact buffer publication. On failure, discard the whole staged result. For side-effecting helper owners, choose legacy before the action unless immutable result data supports pure replay. Test invalid token, kind, index, name, capacity, NUL termination and atomic fallback.

### Part B — standalone messages and token adapters
Consider standalone messages individually: O01/O05/O06, O34/O35, O36 under its Modern guard, O37/O38/O39, O40/O41, O44, O45–O52, O59, O63, O69, O72–O76 and O83. Test route/duel/wedding consumers with their real boundaries.

### Part C — pure local chains
Consider C01, C05–C11 and C12/C13 with separate tests. Keep C12/C13 mutually exclusive with common O81/O82 suffix. Do not replay SpawnDeliveryMission or other mission creation.

### Part D — diplomatic and reputation lists
Only after separator semantics and helper dependencies are ready, consider C02/C03/C04. Preserve two-pass counts, enum order, exact event bounds, told behavior, raw separators and helper order.

### Part E — helper boundaries
Keep DescribeNearbyDeliveryMission, CreateMendozaQuest and ReceiveGiftFromDaughter owner paths legacy until one-shot action/cached-text boundaries exist. DescribeLogEvent may be considered with snapshotted event inputs. Do not claim the Governor package migrated while legacy helper output is accidentally appended to a UTF-8 prefix.

### Part F — errand and farewell closure
After helper boundaries and deterministic mission/RNG snapshots, handle C12/C13 and O83. Preserve mission creation and detailedType order, recipient/hunter RNG, escort flag, route and farewell display rules.

## 13. Whole-package acceptance criteria for any future implementation

1. Reconcile all 83 source operations and document each moved or retained site.
2. Preserve corrected C01–C13 chain boundaries and all standalone/special consumers.
3. Keep helper buffer owners coordinated; do not repeat side-effecting helpers.
4. Treat B1 as closed for ordinary stock-game reachability. Preserve the static case defensively for nonstandard edited/modded records if those are in scope; do not invent a value contract. The helper's side-effect/fallback constraints remain independent.
5. Preserve B14 conditional overwrite/unconditional consumer and the carry-forward buffer behavior.
6. Preserve raw strcat punctuation and exact formatter append order.
7. Preserve exact event loop bounds and told semantics.
8. Preserve daughterBeauty & 3; no clamp or modulo substitution.
9. Validate token kind, count, bounds, NameRecord metadata and per-format argument order.
10. Match Russian output with pinned resources; verify English hook behavior or retain legacy modes.
11. Compare full output before and after WordWrap.
12. Guarantee no partial UTF-8 output is visible after failure.
13. Preserve mission, ship, romance, inventory, RNG, log, choice and scene snapshots.
14. Use production-linked tests and relevant production helpers; source-text assertions alone are insufficient.
15. Keep unrelated code, CMake, resources, localization, saves and gameplay changes outside the implementation PR.

## 14. Limitations and final disposition

This is a static audit. Runtime combinations, rendered output, date-dependent Talk Like a Pirate Day reachability and complete live-state helper behavior were not exercised. Proposed G3E tests are not executed evidence.

Open technical constraints remain:
- no stock-game producer for a MT_NationAttacksTown DeliveryMission was found; externally edited/modded record semantics remain unknown;
- repository-wide absence of other daughterBeauty writer paths is not proven;
- no pure replay API exists for side-effecting helpers; retain their complete owner chains legacy;
- production-linked tests, build, game run and visual parity are outstanding.

**Final disposition:** Governor Package 3E is accepted as a complete read-only audit. The analytical report is complete; the implementation gate remains closed pending the overall cross-package gate, the two residual operation decisions, consolidated test/dependency review and the project owner's separate authorization to implement.

---

## 13. C08 implementation/evidence follow-up — O53–O58

**Implementation baseline:** cdd20177498c6dfcca15293af35effac2a10929c  
**Scope:** SpeakToLeader() RP_DancedWell jewelry request only. C09 (RP_GaveJewelry) and neighboring Governor chains remain separate.

### 13.1 Production path

The RP_DancedWell branch delegates to ShowGovernorJewelryRequest(stats, town). Its formatter owner builds the complete O53–O58 sequence with TownUtf8Chain only under the original gate:

- g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay.
- O53 uses typed RANK ListIndex followed by validated PCNAME NameRecord.
- O54 is its own literal append.
- O55 is selected only when jewelry inventory is zero.
- O56 is selected only when inventory equals one and uses APROP1 / IT_Jewelry.
- O57 is selected only when inventory equals two and uses APROP2 / IT_Jewelry.
- O58 follows the APROP selection for every nonzero inventory value.

The production owner calls Wrap(56, 0) and Publish() once for the entire Russian chain, before pending flash, the ring-request animation or the choice box. The legacy callbacks contain only the original formatter calls and arguments. A staging, token/name conversion or bounded-copy failure discards the entire UTF-8 prefix and replays O53–O58 plus WordWrap(56, 0) through the complete original legacy sequence. No gameplay action is replayed.

Non-Russian locales and Russian Pirate Day remain on the original legacy formatter path, preserving per-fragment OnTextFormatted behavior. The inventory tests remain separate equality checks; no else-if, clamping or normalization was introduced.

### 13.2 Choice and gameplay ownership

The original post-publication order remains: pending flash, ring-request animation, daughter choice box, StopTownDialogSounds, then the original GIVE condition. O59 remains a separate legacy message. On a successful GIVE, the original inventory count is snapshotted, romance progress, favor and score are updated once, inventory is decremented once, and only then the gift animation and gratitude box run. On decline or empty inventory, the original kept/hope animation, buffer clear, timed box, sound cleanup, ten-percent score penalty and scene-wait reset remain in place.

A test-only choice-box capture is compiled only under PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING; production continues to call ShowGovernorBox. It captures the actual published g_strBuffer at the C08 consumer boundary and returns a configured test choice. It does not replace production formatter behavior.

### 13.3 Production-linked tests

The existing formatter_package_3e_governor_check target continues to compile the real Governor.cpp, TextFormat.cpp, StringTable.cpp, Utf8FormatName.cpp and TextWrap.cpp. Added cases cover inventory 0/1/2, exact APROP1/APROP2 selection and fragment order, GIVE/keep choices, non-Russian legacy, Pirate-Day legacy, early and final-fragment whole-chain fallback, and bounded UTF-8 staging-copy failure. The test-only message-box observer captures the actual wrapped string, position, timeout and choice; animation and sound stubs record execution order and snapshot inventory/romance/favor/score at the gift animation. A dedicated C08 source-contract test guards the Russian/Pirate-Day gate, formatter operation order, wrap/publish boundary and post-publication gameplay sequence.

No translation/catalogue data, shared global status files, save format or neighboring dialogue chains are part of this change.

### 13.4 CI evidence

CI evidence will be recorded against the final implementation commit after the focused C08 tests and complete Linux/Arch workflow pass.


---

## 13.5 C02 implementation/evidence follow-up — O07–O18

**Implementation branch:** task/governor-c08-c02-utf8  
**Implementation baseline:** upstream main at 16205b6c7868f75785c568713a9e73cf1c77a65c, with the complete C08 implementation from PR #149 carried forward.  
**Scope:** the diplomatic war/treaty summary in SpeakToLeader() only. C03/C04 and the later nearest-enemy gameplay selection remain separate.

### Production path

The C02 formatter owner now stages the complete war/treaty summary with TownUtf8Chain for Russian non-Pirate-Day output. The original non-Russian, Pirate-Day and non-modern paths retain the complete legacy formatter sequence and WordWrap(48, 0).

The staged chain preserves:
- O07's four legacy layout/rank prefix variants and O13/O14's no-war replacement semantics.
- The two-pass war count and ascending nation order, including atWarMask calculation in the first pass and enemies in the emission pass.
- O08's final conjunction behavior in the legacy run-on route, plus the exact multiline bullet behavior.
- O09–O12 nation descriptions and the original NAT_Pirate loop bound.
- O15–O17 treaty heading/conjunction behavior and O18's typed NATIONALITY list index.
- Direct comma, bullet, punctuation and final-newline writes as distinct staged literal operations with their original legacy callbacks.
- WordWrap(48, 0) before the existing war animation and governor box.

The formatter helper returns atWarMask and enemies through the same references consumed later by SpeakToLeader(). Animation, flash, message box and sound cleanup remain outside formatter callbacks. A failed staged operation is intended to discard the UTF-8 prefix and replay the complete legacy text chain once.

### Production-linked coverage added

The existing formatter_package_3e_governor_check target now includes:
- Russian parity cases for empty, one-, multiple- and four-nation war/treaty lists, rank variants and mixed war/treaty states.
- English run-on legacy coverage in two valid, disjoint diplomacy states: four simultaneous wars to verify the war-list commas/final conjunction, and three simultaneous peace treaties to verify the treaty-list commas/final conjunction. A nation is never configured as both at war and under treaty with the player.
- Exact comparison against the original Russian legacy output after WordWrap(48, 0).
- Atomic fallback cases for the opening fragment, O13/O14 no-war replacement, treaty heading, war-list separator/item, typed treaty nationality and final newline.
- Assertions that atWarMask and enemies remain unchanged.
- A bounded-copy capacity failure using an oversized CP1251 NATIONALITY value, proving that the complete legacy message is published rather than partial UTF-8.

A dedicated C02 source-contract test checks the chain owner, typed nationality argument, first-pass war mask, legacy path, wrapping/publication boundary and placement before the existing war animation/box.

### Validation status

The C02 implementation and test registration have been added to the fork branch. Focused C02 CTest, full native CTest, ./build.sh, and the complete Linux/Arch workflow remain to be run against the resulting branch head. No CI success is claimed in this addendum.
