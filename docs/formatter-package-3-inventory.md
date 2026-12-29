# Formatter Package 3 — source inventory and migration audit

**Status:** historical 325-operation source census with current implementation addenda below. The original audit and pinned source inventory are preserved; the merged implementation and validation state are summarized here.

> **Last merged implementation status — PR #156 (historical snapshot, merged at `ef193d43b0308e8baaab542df0ec6d007a8ceba5`):**
>
> | Group | Total | Migrated | Remaining |
> |---|---:|---:|---:|
> | 3A | 35 | 35 | 0 |
> | 3B | 20 | 20 | 0 |
> | 3C | 68 | 68 | 0 |
> | 3D | 84 | 84 | 0 |
> | 3E Governor | 83 | 28 | 55 |
> | 3F Exceptional dialogues | 33 | 33 | 0 |
> | Separate residuals | 2 | 2 | 0 |
> | **Total** | **325** | **270** | **55** |
>
> **Overall:** 270/325 (83.1%). Governor's 28 migrated operations are C02 (12), C05 (3), C06 (2), C07 (2), C08 (6), and C09 (3); all 55 remaining operations belong to Governor Package 3E. Package 3F is complete: VisitMerchant 3/3, DivideLoot 20/20, prize panel 10/10. Both separate residuals are complete.
>
> PR #156: [merged upstream PR](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/156), merge commit `ef193d43b0308e8baaab542df0ec6d007a8ceba5`. [CI #958](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52232507050) passed Python/tool tests, localization, Russian catalogue validation, Linux/Arch build, native CTest (186/186), and package build.
>
> C10/O64–O68 and C11/O70–O71 are the next bounded Governor implementation candidate; neither is migrated. The 55 remaining operations are all Governor Package 3E.
>
> The accepted Tavern 37-category matrix remains partially covered. CI and production-linked test results do not establish exhaustive gameplay/RNG parity or interactive visual sign-off. The source census and immutable audit baselines in §§1–11 remain historical evidence and are not rewritten.

> **Historical pre-merge snapshot — PR #162:** C10/O64–O68 and C11/O70–O71 are implemented and passed CI on code head `9ef8f35ddbbf0b3f20967dbc7fdf0d8959592f36`. The validated branch ledger is **277/325 (85.2%)**, with Governor **35/83 migrated / 48 remaining**. At the time this historical snapshot was recorded, merged upstream `main` remained **270/325**; PR #162 has since merged. See §16 for the current ledger. [PR #162](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/162) · [CI #52238489718](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52238489718) — all jobs passed, including native CTest **199/199** and Arch package build.
>
> The PR #162 test record covers the production C10 fight/refusal paths, non-Russian/Pirate-Day legacy behavior, injected first/middle/final fragment failures, the C11 lost-duel path and first/final fragment failures. Interactive in-game visual parity is not claimed.

- Repository: knightofflamingsword-beep/pirates-archlinux
- Exact audited baseline: d25baaae555ede05294f90f3c19cca7d2d2b918a
- Branch: audit/formatter-package-3-inventory
- Scope: seven complete source files.
- Platform scope: Linux/Arch; Windows-specific work excluded.

## 1. Audit method and limitations

All seven source files were fetched at the immutable baseline. The 325 raw `g_textFormatter.SetText` / `AppendText` call sites were enumerated with balanced argument parsing and source line tracking. Per-file and global raw counts were independently recomputed and match the requested totals.

Containing functions were resolved with branch-aware structural parsing. `PIRATES_MODERN` and `PIRATES_BUGFIX` were each selected both enabled and disabled (four configurations per file); inactive branches were blanked without changing line numbers, comments/string/character literals were masked, and brace-matched function ranges were used to assign each call. Every call site resolves to one named enclosing function consistently across the applicable configurations. The complete per-function totals are in §3.1; helper functions with no local `SetText` are kept separate in §6.2.

Token definitions were read from `localization/ru/text.ini`. The argument model and production implementation were checked in `src/core/TextFormat.h` and `src/core/TextFormat.cpp`. The compatibility contract was checked in `docs/formatter-compatibility-audit.md`.

This is static source inspection. It does not prove runtime reachability, actual rendering, or visual parity. A lexical count is not an independently migratable operation. Function labels are structurally verified against the four relevant preprocessor configurations, but they are not a runtime call graph. Chain groups remain lexical source-order candidates, not a control-flow proof; helper-owned appends are called out separately in §6.2.

## 2. Per-file inventory and exact counts

| Complete source file | SetText | AppendText | Raw total |
|---|---:|---:|---:|
| src/town/TownMenu.cpp | 15 | 28 | 43 |
| src/town/TradeScreen.cpp | 25 | 3 | 28 |
| src/town/Tavern.cpp | 55 | 29 | 84 |
| src/town/Governor.cpp | 45 | 38 | 83 |
| src/town/Shipwright.cpp | 18 | 1 | 19 |
| src/town/TownGossip.cpp | 6 | 4 | 10 |
| src/town/TownLeaders.cpp | 36 | 22 | 58 |
| **Total** | **200** | **125** | **325** |

## 3. Line-by-line call-site inventory

Every lexical occurrence is listed. Format expressions and argument expressions are preserved in source order. Token kinds are taken from the RU text.ini, not inferred from token names.

| File | Line | Operation | Containing function | Format expression | Remaining arguments | Tokens (see §4 for actual Type) | Format source | Initial disposition |
|---|---:|---|---|---|---|---|---|---|
| src/town/TownMenu.cpp | 285 | SetText | `VisitMerchant` | refusal |  | — | dynamic/conditional | candidate; consumer review |
| src/town/TownMenu.cpp | 290 | SetText | `VisitMerchant` | "We do not trade with @NATIONALITY heretics.\n" | (int)g_player.allegiance | @NATIONALITY | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 295 | SetText | `VisitMerchant` | "We do not trade with @NATIONALITY heretics.\n" | (int)g_player.allegiance | @NATIONALITY | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 380 | SetText | `DivideLoot` | "With great anticipation, the loot is divided among the crew. " |  | — | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 405 | AppendText | `DivideLoot` | shareText | crewShare | — | dynamic/conditional | chain-only |
| src/town/TownMenu.cpp | 418 | AppendText | `DivideLoot` | "You'll be able to keep your flagship @SHIPNAME. " | g_playerShipNames[0] | @SHIPNAME | literal | chain-only |
| src/town/TownMenu.cpp | 419 | AppendText | `DivideLoot` | "As @DIFFICULTY captain, your @SHARE percent share of the loot comes to @NUM \x01.\n" | g_difficulty, g_difficulty, playerShare | @DIFFICULTY, @SHARE, @NUM | literal | chain-only |
| src/town/TownMenu.cpp | 421 | AppendText | `DivideLoot` | " OK, sounds good.\n Never mind, we'll divide later.\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 440 | SetText | `DivideLoot` | "Your health is @HEALTH and as the months pass you quickly become bored with life on "
                              "land. " | age | @HEALTH | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 444 | SetText | `DivideLoot` | "Though your health is @HEALTH, still as the months pass you quickly become bored with "
                              "life on land. " | age | @HEALTH | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 448 | AppendText | `DivideLoot` | "And so your flagship is refit and a bold crew assembled as you prepare to set sail for "
                             "further adventures!\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 451 | AppendText | `DivideLoot` | " Continue as @DIFFICULTY captain.\n" | g_difficulty | @DIFFICULTY | literal | chain-only |
| src/town/TownMenu.cpp | 452 | AppendText | `DivideLoot` | " Advance to @DIFFICULTY captain.\n" | g_difficulty + 1 | @DIFFICULTY | literal | chain-only |
| src/town/TownMenu.cpp | 453 | AppendText | `DivideLoot` | " Retire from pirating.\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 455 | AppendText | `DivideLoot` | " Continue as @DIFFICULTY captain.\n" | g_difficulty | @DIFFICULTY | literal | chain-only |
| src/town/TownMenu.cpp | 456 | AppendText | `DivideLoot` | " Revert to @DIFFICULTY captain.\n" | g_difficulty - 1 | @DIFFICULTY | literal | chain-only |
| src/town/TownMenu.cpp | 457 | AppendText | `DivideLoot` | " Retire from pirating.\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 459 | AppendText | `DivideLoot` | " Continue as @DIFFICULTY captain.\n" | g_difficulty | @DIFFICULTY | literal | chain-only |
| src/town/TownMenu.cpp | 460 | AppendText | `DivideLoot` | " Retire from pirating.\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 464 | SetText | `DivideLoot` | "Time and the ravages of the sea have taken their toll on your health. " |  | — | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 465 | AppendText | `DivideLoot` | "After @NUM years of action and adventure, it is finally time to retire.\n" | g_elapsedYears | @NUM | literal | chain-only |
| src/town/TownMenu.cpp | 484 | SetText | `DivideLoot` | "Are you sure you want to retire and end your career?\n No, adventure awaits.\n Yes, it is "
                          "time.\n" |  | — | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 506 | SetText | `DivideLoot` | "@MONTH @NUM\n" | g_elapsedGameTicks / TICKS_PER_MONTH % s_monthsPerYear, g_eraStartYear + g_elapsedYears | @MONTH, @NUM | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 857 | SetText | `VisitTown` | description | (int)stats.nation, GetCityRank(cityIndex), g_cityNames[cityIndex], stats.populationLevel * s_townPeoplePerPopulationLevel | @NATIONALITY, @CITYTYPE, @CITYNAME, @NUM (dynamic `description`) | dynamic/conditional | candidate; consumer review |
| src/town/TownMenu.cpp | 860 | AppendText | `VisitTown` | "@UNIQUES" | cityIndex | @UNIQUES | literal | chain-only |
| src/town/TownMenu.cpp | 866 | AppendText | `VisitTown` | "\nDo you...\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 868 | AppendText | `VisitTown` | " Talk to the Captain\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 873 | AppendText | `VisitTown` | " Talk to @TOP10 (at sea)\n" | g_topPirateNames[pirateHere] | @TOP10 | literal | chain-only |
| src/town/TownMenu.cpp | 878 | AppendText | `VisitTown` | " Talk to @TOP10\n" | g_topPirateNames[pirateHere] | @TOP10 | literal | chain-only |
| src/town/TownMenu.cpp | 885 | AppendText | `VisitTown` | "\nDo you...\n Talk to the Chief\n Trade with the Chief\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 888 | AppendText | `VisitTown` | "\nDo you...\n Talk to the Abbot\n Trade with the Abbot\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 891 | AppendText | `VisitTown` | "\nDo you...\n Talk to the Mayor\n Visit the Tavern\n Trade with the Merchant\n "
                                     "Consult with the Shipwright\n Divide the Plunder\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 903 | AppendText | `VisitTown` | options |  | — | dynamic/conditional | chain-only |
| src/town/TownMenu.cpp | 911 | AppendText | `VisitTown` | " Check Status\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 931 | AppendText | `VisitTown` | leave |  | — | dynamic/conditional | chain-only |
| src/town/TownMenu.cpp | 1055 | SetText | `VisitTown` | "'Captain, there's a group of @NUM men back at the tavern eager to join our "
                                          "crew.'\n" | g_curRecruitableMen | @NUM | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 1059 | AppendText | `VisitTown` | " Let's sign them up.\n No matter, cast off!\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 1071 | SetText | `VisitTown` | "'@RANK @PCNAME, the governor requests the pleasure of your company!'\n" | (int)rank, g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 1074 | AppendText | `VisitTown` | " Very well, tell him I'm coming.\n No matter, cast off!\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 1089 | SetText | `VisitTown` | "'Captain, the merchant will offer a good price for those goods we're "
                                          "hauling.'\n" |  | — | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 1092 | AppendText | `VisitTown` | " Let's sell them then.\n No matter, cast off!\n" |  | — | literal | chain-only |
| src/town/TownMenu.cpp | 1107 | SetText | `VisitTown` | "The crew is mutinous after @NUM months of sailing. Roll call reveals that 1 "
                                          "crewman has deserted.\n" | (int)g_player.monthsAtSea | @NUM | literal | candidate; consumer review |
| src/town/TownMenu.cpp | 1111 | SetText | `VisitTown` | "The crew is mutinous after @NUM months of sailing. Roll call reveals that "
                                          "@NUM crewmen have deserted.\n" | (int)g_player.monthsAtSea, deserters | @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 461 | SetText | `TradeScreen::Run` | "Buy @ITEM for @NUM gold" | good, m_prices[good] | @ITEM, @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 463 | SetText | `TradeScreen::Run` | "Take @ITEM" | good | @ITEM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 469 | SetText | `TradeScreen::Run` | "Sell @ITEM for @NUM gold" | good, m_prices[good] | @ITEM, @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 471 | SetText | `TradeScreen::Run` | "Drop @ITEM" | good | @ITEM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 479 | SetText | `TradeScreen::Run` | "Sell all cargo for @NUM gold" | sellAllValue | @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 690 | SetText | `TradeScreen::Draw` | "Take All!" |  | — | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 702 | SetText | `TradeScreen::Draw` | "Sell All!" | sellAllValue | — | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 714 | SetText | `TradeScreen::Draw` | "@PCNAME" | g_playerName | @PCNAME | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 719 | SetText | `TradeScreen::Draw` | "@TRADER" | m_mode | @TRADER | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 761 | SetText | `TradeScreen::Draw` | format | amount | — | dynamic/conditional | candidate; consumer review |
| src/town/TradeScreen.cpp | 777 | SetText | `TradeScreen::Draw` | format | amount | — | dynamic/conditional | candidate; consumer review |
| src/town/TradeScreen.cpp | 804 | SetText | `TradeScreen::Draw` | "(@NUM months)" | months | @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 811 | SetText | `TradeScreen::Draw` | "@NUM gold" | m_prices[good] | @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 817 | SetText | `TradeScreen::Draw` | "@ITEM" | good | @ITEM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 828 | SetText | `TradeScreen::Draw` | "Space in hold: @NUM tons" | space | @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 836 | SetText | `TradeScreen::Draw` | m_mode == TM_Merchant ? "Total stock: @NUM tons" : "Total cargo: @NUM tons" | total | @NUM | dynamic/conditional | candidate; consumer review |
| src/town/TradeScreen.cpp | 876 | SetText | `TradeScreen::Draw` | "@NUM gold pieces plundered!" | m_shownGold | @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 891 | SetText | `TradeScreen::Draw` | "What shall we do with the enemy ship, Captain? " |  | — | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 892 | AppendText | `TradeScreen::Draw` | "(@SHIPTYPE, @NUM tons)" | g_ships[m_prizeShip].type, g_shipTypes[g_ships[m_prizeShip].type].maxCargo | @SHIPTYPE, @NUM | literal | chain-only |
| src/town/TradeScreen.cpp | 896 | AppendText | `TradeScreen::Draw` | " We are short @NUM crew to keep our fleet sailing at full speed.\n" | CalculateCrewRequirement(m_prizeShip) + fleetCrew - g_player.crew | @NUM | literal | chain-only |
| src/town/TradeScreen.cpp | 899 | AppendText | `TradeScreen::Draw` | " We need @NUM of our @NUM available crew to keep her sailing.\n" | CalculateCrewRequirement(m_prizeShip), available | @NUM | literal | chain-only |
| src/town/TradeScreen.cpp | 908 | SetText | `TradeScreen::Draw` | "Keep her" |  | — | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 915 | SetText | `TradeScreen::Draw` | "Sink her" |  | — | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 923 | SetText | `TradeScreen::Draw` | "Warning - Fleet speed reduced" |  | — | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 936 | SetText | `TradeScreen::Draw` | "Hull Damage: @NUM%" | g_ships[m_prizeShip].hullDamage | @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 939 | SetText | `TradeScreen::Draw` | "Sail Damage: @NUM%" | g_ships[m_prizeShip].sailDamage | @NUM | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 953 | SetText | `TradeScreen::Draw` | "No Upgrades" |  | — | literal | candidate; consumer review |
| src/town/TradeScreen.cpp | 972 | SetText | `TradeScreen::Draw` | "Your fleet is full." |  | — | literal | UTF-8 candidate; consumer audit accepted ([report](formatter-package-3-trade-fleet-full-audit.md)) |
| src/town/Tavern.cpp | 251 | SetText | `VisitTavern` | g_textPirateHunter |  | — | dynamic/conditional | candidate; consumer review |
| src/town/Tavern.cpp | 292 | SetText | `VisitTavern` | "A motley collection of @CITYNAME's finest have gathered at the tavern this "
                                    "evening." | g_cityNames[cityIndex] | @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 315 | SetText | `VisitTavern` | format | g_cityNames[cityIndex] | — | dynamic/conditional | candidate; consumer review |
| src/town/Tavern.cpp | 325 | AppendText | `VisitTavern` | " Your inquiries here are completed.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 327 | AppendText | `VisitTavern` | " Who would you like to talk to?\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 344 | SetText | `VisitTavern` | "'Shhh, can't talk now. The captain of the guard'll lock me up for loose "
                                            "talk.'\n" |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 352 | SetText | `VisitTavern` | "The bartender motions you over, " |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 382 | AppendText | `VisitTavern` | remark |  | — | dynamic/conditional | chain-only |
| src/town/Tavern.cpp | 402 | SetText | `VisitTavern` | "The bartender motions you over, 'The @EVILNAME is hiding "
                                                            "in the back. If you wish, I will take you to him.'\n" | g_evilNames[villain - V_Mendoza] | @EVILNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 407 | SetText | `VisitTavern` | "The bartender motions you over, 'The @NPCADJECTIVE "
                                                            "@CHAR. @NPCNAME is hiding in the back. If you wish, I "
                                                            "will take you to him.'\n" | villain - V_Chatterly, (char)(mission % CRIMINAL_LETTER_COUNT + 'A'), g_criminalNames[villain - V_Chatterly] | @NPCADJECTIVE, @CHAR, @NPCNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 415 | SetText | `VisitTavern` | "The bartender motions you over, 'The @TOP10 is hiding in "
                                                            "the back. If you wish, I will take you to him.'\n" | g_topPirateNames[villain] | @TOP10 | literal | candidate; consumer review |
| src/town/Tavern.cpp | 420 | AppendText | `VisitTavern` | " Yes, he must answer to me.\n No, the time is not right.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 430 | SetText | `VisitTavern` | "'You have found me at last Mr. @PCNAME, but you will regret "
                                                        "crossing swords with me! En Garde!'\n" | g_playerName | @PCNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 435 | SetText | `VisitTavern` | "'Guards, take this pathetic creature and escort him to the "
                                                        "prison. " |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 437 | AppendText | `VisitTavern` | "Perhaps he will think twice before challenging a master "
                                                           "swordsman such as myself!'\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 443 | SetText | `VisitTavern` | "'You are a master swordsman, sir. " |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 444 | AppendText | `VisitTavern` | "I will return to face justice in @CITYNAME. " | g_cityNames[g_missions[mission].issuingCity] | @CITYNAME | literal | chain-only |
| src/town/Tavern.cpp | 451 | AppendText | `VisitTavern` | "You have certainly earned your reward. (@NUM "
                                                                       "\x01)" | g_missions[mission].reward | @NUM | literal | chain-only |
| src/town/Tavern.cpp | 455 | AppendText | `VisitTavern` | " But perhaps a gift of @RAREPROP1 will "
                                                                           "encourage you to overlook the overblown "
                                                                           "charges against me.'\n" | item | @RAREPROP1 | literal | chain-only |
| src/town/Tavern.cpp | 460 | AppendText | `VisitTavern` | " But perhaps a gift of @RAREPROP2 will "
                                                                           "encourage you to overlook the overblown "
                                                                           "charges against me.'\n" | item | @RAREPROP2 | literal | chain-only |
| src/town/Tavern.cpp | 465 | AppendText | `VisitTavern` | " No, you must stand trial.\n Excellent, I'll "
                                                                       "take it.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 468 | AppendText | `VisitTavern` | "You have certainly earned your reward.' (@NUM "
                                                                       "\x01)" | g_missions[mission].reward | @NUM | literal | chain-only |
| src/town/Tavern.cpp | 480 | SetText | `VisitTavern` | "'You are a master swordsman, sir. I will reveal to "
                                                                "you the truth that you seek. " |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 482 | AppendText | `VisitTavern` | "Your @RELATIVE is held captive in a remote "
                                                                   "location. " | g_player.nRelativesFound | @RELATIVE | literal | chain-only |
| src/town/Tavern.cpp | 485 | AppendText | `VisitTavern` | "This map should help you in your quest to restore "
                                                                   "your family.'\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 492 | SetText | `VisitTavern` | "The evil Marquis leaps out of the window and "
                                                                "disappears. " |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 494 | AppendText | `VisitTavern` | "Among the papers in his room is a fragment of a "
                                                                   "map showing the location of his secret hideout, "
                                                                   "deep in indian territory." |  | — | literal | chain-only |
| src/town/Tavern.cpp | 511 | SetText | `VisitTavern` | "@EVILNAME" | g_evilNames[villainHere - V_Mendoza] | @EVILNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 513 | SetText | `VisitTavern` | "Mr. @CHAR. @NPCNAME" | (char)(mission % CRIMINAL_LETTER_COUNT + 'A'), g_criminalNames[villainHere - V_Chatterly] | @CHAR, @NPCNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 518 | SetText | `VisitTavern` | "@TOP10" | g_topPirateNames[villainHere] | @TOP10 | literal | candidate; consumer review |
| src/town/Tavern.cpp | 522 | SetText | `VisitTavern` | "Mendoza" |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 553 | SetText | `VisitTavern` | "The governor's daughter is held hostage in a back "
                                                                "room. " |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 555 | AppendText | `VisitTavern` | "'Oh dear @RANK @PCNAME, I dreamt every night that you would come to "
                                            "rescue me! " | (unsigned char)g_player.promotions[g_cityStats[daughterCity].nation], g_playerName | @RANK, @PCNAME | literal | chain-only |
| src/town/Tavern.cpp | 560 | AppendText | `VisitTavern` | "Let us return to my father in @CITYNAME and speak "
                                                                   "of our future together.'\n" | g_cityNames[daughterCity] | @CITYNAME | literal | chain-only |
| src/town/Tavern.cpp | 587 | SetText | `VisitTavern` | "You are arrested and locked away in the @CITYNAME prison.\n" | g_cityNames[cityIndex] | @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 616 | SetText | `VisitTavern` | "The bartender motions you over, 'The evil "
                                                                    "@EVILNAME is on his way here, he set sail from "
                                                                    "@CITYNAME @NUM days ago.'\n" | g_evilNames[villain - V_Mendoza], g_cityNames[s.startingCity], daysAgo | @EVILNAME, @CITYNAME, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 623 | SetText | `VisitTavern` | "The bartender motions you over, 'The evil "
                                                                    "@NPCADJECTIVE @CHAR. @NPCNAME is on his way "
                                                                    "here, he set sail from @CITYNAME @NUM days "
                                                                    "ago.'\n" | villain - V_Chatterly, (char)(mission % CRIMINAL_LETTER_COUNT + 'A'), g_criminalNames[villain - V_Chatterly], g_cityNames[s.startingCity], daysAgo | @NPCADJECTIVE, @CHAR, @NPCNAME, @CITYNAME, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 633 | SetText | `VisitTavern` | "The bartender motions you over, 'The evil @TOP10 "
                                                                    "is on his way here, he set sail from @CITYNAME "
                                                                    "@NUM days ago.'\n" | g_topPirateNames[villain], g_cityNames[s.startingCity], daysAgo | @TOP10, @CITYNAME, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 640 | AppendText | `VisitTavern` | " I see. I'll note that in my log.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 663 | SetText | `VisitTavern` | "The bartender motions you over, 'The evil "
                                                                    "@EVILNAME was seen in town, but set sail @NUM "
                                                                    "days ago in the direction of @CITYNAME.'\n" | g_evilNames[villain - V_Mendoza], daysAgo, g_cityNames[s.destinationCity] | @EVILNAME, @NUM, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 670 | SetText | `VisitTavern` | "The bartender motions you over, 'The evil "
                                                                    "@NPCADJECTIVE @NPCNAME was seen in town, but set "
                                                                    "sail @NUM days ago in the direction of "
                                                                    "@CITYNAME.'\n" | villain - V_Chatterly, g_criminalNames[villain - V_Chatterly], daysAgo, g_cityNames[s.destinationCity] | @NPCADJECTIVE, @NPCNAME, @NUM, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 679 | SetText | `VisitTavern` | "The bartender motions you over, 'The evil @TOP10 "
                                                                    "was seen in town, but set sail @NUM days ago in "
                                                                    "the direction of @CITYNAME.'\n" | g_topPirateNames[villain], daysAgo, g_cityNames[s.destinationCity] | @TOP10, @NUM, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 686 | AppendText | `VisitTavern` | " Hmmmm, I'll note that in my log.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 712 | SetText | `VisitTavern` | "The bartender scratches his head, 'The evil "
                                                                    "@EVILNAME? Last I heard he had left @CITYNAME "
                                                                    "and was headed in the direction of @CITYNAME.'\n" | g_evilNames[villain - V_Mendoza], g_cityNames[s.startingCity], g_cityNames[s.destinationCity] | @EVILNAME, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 720 | SetText | `VisitTavern` | "The bartender scratches his head, 'The evil "
                                                                    "@NPCADJECTIVE @NPCNAME? Last I heard he had left "
                                                                    "@CITYNAME and was headed in the direction of "
                                                                    "@CITYNAME.'\n" | villain - V_Chatterly, g_criminalNames[villain - V_Chatterly], g_cityNames[s.startingCity], g_cityNames[s.destinationCity] | @NPCADJECTIVE, @NPCNAME, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 730 | SetText | `VisitTavern` | "The bartender scratches his head, 'The evil "
                                                                    "@TOP10? Last I heard he had left @CITYNAME and "
                                                                    "was headed in the direction of @CITYNAME.'\n" | g_topPirateNames[villain], g_cityNames[s.startingCity], g_cityNames[s.destinationCity] | @TOP10, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 741 | SetText | `VisitTavern` | "The bartender scratches his head, 'The evil "
                                                                    "@EVILNAME? Last I heard he was holed up in "
                                                                    "@CITYNAME.'\n" | g_evilNames[villain - V_Mendoza], g_cityNames[s.destinationCity] | @EVILNAME, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 748 | SetText | `VisitTavern` | "The bartender scratches his head, 'The evil "
                                                                    "@NPCADJECTIVE @NPCNAME? Last I heard he was "
                                                                    "holed up in @CITYNAME.'\n" | villain - V_Chatterly, g_criminalNames[villain - V_Chatterly], g_cityNames[s.destinationCity] | @NPCADJECTIVE, @NPCNAME, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 756 | SetText | `VisitTavern` | "The bartender scratches his head, 'The evil "
                                                                    "@TOP10? Last I heard he was holed up in "
                                                                    "@CITYNAME.'\n" | g_topPirateNames[villain], g_cityNames[s.destinationCity] | @TOP10, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 764 | AppendText | `VisitTavern` | " Well, I'll note that in my log.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 822 | SetText | `VisitTavern` | "The barmaid is annoyed by the pushy captain of the guard. 'Buzz off you "
                                        "young whippersnapper or I'll run you through,' he threatens. You reply...\n" |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 824 | AppendText | `VisitTavern` | " Pardon my insolence, sir.\n I'll teach you some manners, knave!\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 839 | SetText | `VisitTavern` | "Annoying Captain" |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 861 | SetText | `VisitTavern` | "'My, but you're a bold one. That quick sword of yours will come in handy "
                                            "around these parts. Looks like more men are looking to join your "
                                            "crew.'\n" |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 886 | SetText | `VisitTavern` | "The barmaid eyes you warmly, 'Congratulations "
                                                                "@PCNAME, I hear you've been given an @NATIONALITY "
                                                                "Letter of Marque. " | g_playerName, stats.nation | @PCNAME, @NATIONALITY | literal | candidate; consumer review |
| src/town/Tavern.cpp | 890 | AppendText | `VisitTavern` | "I expect you'll be dripping in gold the next time "
                                                                   "you visit this tavern.'\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 893 | SetText | `VisitTavern` | "The barmaid eyes you warmly, 'Congratulations "
                                                                "@PCNAME, I hear you've been promoted to @RANK.'\n" | g_playerName, (unsigned char)g_player.promotions[stats.nation] | @PCNAME, @RANK | literal | candidate; consumer review |
| src/town/Tavern.cpp | 897 | AppendText | `VisitTavern` | "'Well, shucks', you reply modestly.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 923 | SetText | `VisitTavern` | "'It's rumored that there's a skilled @SPEC on board the "
                                                            "'@SHIPNAME'. " | specialist, g_sTmpShipName | @SPEC, @SHIPNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 927 | AppendText | `VisitTavern` | " I believe she's @ANATIONALITY @SHIPTYPE bound for "
                                                               "@CITYNAME', the barmaid whispers.\n" | s.nation, s.type, g_cityNames[s.destinationCity] | @ANATIONALITY, @SHIPTYPE, @CITYNAME | literal | chain-only |
| src/town/Tavern.cpp | 939 | SetText | `VisitTavern` | "The barmaid notices you immediately, 'I tremble with "
                                                            "apprehension @PCNAME. It's said you're now the @ORDINAL "
                                                            "most notorious pirate on the entire Spanish Main.'\n" | g_playerName, g_topPirates[0].ordinal | @PCNAME, @ORDINAL | literal | candidate; consumer review |
| src/town/Tavern.cpp | 943 | AppendText | `VisitTavern` | "'Fear not, madam', you reply graciously.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 954 | SetText | `VisitTavern` | "'It's rumored that the Spanish Treasure Fleet is headed "
                                                            "for @CITYNAME with a fortune in gold bullion!'\n Indeed! "
                                                            "I'll note that in my log.\n" | g_cityNames[g_treasureShipCity] | @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1035 | SetText | `VisitTavern` | "@TOP10, (the @ORDINAL most notorious pirate in the "
                                                            "Caribbean), sails out of the pirate haven '@CITYNAME' "
                                                            "near the city of @CITYNAME. " | g_topPirateNames[pirate], tp.ordinal, g_cityNames[tp.baseCity], g_cityNames[nearCity] | @TOP10, @ORDINAL, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1040 | AppendText | `VisitTavern` | "He's known to carry over @NUM gold doubloons!\n" | g_ships[pirateShip].stock.normal.gold / 100 * 100 | @NUM | literal | chain-only |
| src/town/Tavern.cpp | 1067 | SetText | `VisitTavern` | "'It's rumored the @NATIONALITY have put a price on "
                                                                "your head of @NUM,000 gold pieces', the barmaid "
                                                                "whispers.\n" | bountyNation, -leastFavor | @NATIONALITY, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1078 | SetText | `VisitTavern` | "It's pretty quiet around here, sweetie.\n" |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1106 | SetText | `VisitTavern` | "'It's rumored that the '@SHIPNAME' bound for @CITYNAME "
                                                            "is carrying over @NUM in gold!" | g_sTmpShipName, g_cityNames[s.destinationCity], gold / 100 * 100 | @SHIPNAME, @CITYNAME, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1110 | AppendText | `VisitTavern` | " I believe she's @ANATIONALITY @SHIPTYPE', the "
                                                               "barmaid whispers.\n" | s.nation, s.type | @ANATIONALITY, @SHIPTYPE | literal | chain-only |
| src/town/Tavern.cpp | 1131 | SetText | `VisitTavern` | "@NATIONALITY @SHIPTYPE headed for @CITYNAME" | s.nation, s.type, g_cityNames[s.destinationCity] | @NATIONALITY, @SHIPTYPE, @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1162 | SetText | `VisitTavern` | "Times are tough in @CITYNAME. A hardy band of @NUM men offers to "
                                                "join your current crew of @NUM.\n Welcome aboard mates!\n Sorry "
                                                "lads, we're full.\n" | g_cityNames[cityIndex], men, g_player.crew | @CITYNAME, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1168 | SetText | `VisitTavern` | "Jobs are scarce in @CITYNAME. An experienced band of @NUM men offers "
                                                "to join your current crew of @NUM.\n Welcome aboard mates!\n Sorry "
                                                "lads, we're full.\n" | g_cityNames[cityIndex], men, g_player.crew | @CITYNAME, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1174 | SetText | `VisitTavern` | "The locals are mostly content, yet a eager band of @NUM men offers "
                                                "to join your current crew of @NUM.\n Welcome aboard mates!\n Sorry "
                                                "lads, we're full.\n" | men, g_player.crew | @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1180 | SetText | `VisitTavern` | "Despite the booming economy, an adventurous band of @NUM men offers "
                                                "to join your current crew of @NUM.\n Welcome aboard mates!\n Sorry "
                                                "lads, we're full.\n" | men, g_player.crew | @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1240 | SetText | `VisitTavern` | "A mysterious traveler offers to sell you part of a secret map "
                                                "showing the location of the pirate @TOP10's buried treasure for @NUM "
                                                "\x01.\n I'll take it.\n No, thanks.\n" | g_topPirateNames[g_mapQuests[MQ_BuriedTreasure].topPirate], mapPrice | @TOP10, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1245 | SetText | `VisitTavern` | "A mysterious traveler offers to sell you an additional part of a "
                                                "secret map showing the location of @TOP10's buried treasure for @NUM "
                                                "\x01.\n I'll take it.\n No, thanks.\n" | g_topPirateNames[g_mapQuests[MQ_BuriedTreasure].topPirate], mapPrice | @TOP10, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1302 | SetText | `VisitTavern` | "A mysterious traveler offers to sell you @APROP1. '@PCNAME, "
                                                    "@PROP3 and can be yours for only @NUM gold pieces.' " | item, g_playerName, item, cost | @APROP1, @PCNAME, @PROP3, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1306 | SetText | `VisitTavern` | "A mysterious traveler offers to sell you @APROP2. '@PCNAME, "
                                                    "@PROP3 and can be yours for only @NUM gold pieces.' " | item, g_playerName, item, cost | @APROP2, @PCNAME, @PROP3, @NUM | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1311 | AppendText | `VisitTavern` | "Unfortunately you only have @NUM gold pieces.\n" | g_player.stock[GT_Gold] | @NUM | literal | chain-only |
| src/town/Tavern.cpp | 1314 | AppendText | `VisitTavern` | "(You currently have @NUM \x01.)\n" | g_player.stock[GT_Gold] | @NUM | literal | chain-only |
| src/town/Tavern.cpp | 1315 | AppendText | `VisitTavern` | " I'll take it.\n That's too much for me.\n" |  | — | literal | chain-only |
| src/town/Tavern.cpp | 1344 | SetText | `VisitTavern` | "A mysterious traveler offers to share with you information from his "
                                            "recent visit to @CITYNAME.\n Sure, tell me more.\n Not interested.\n" | g_cityNames[newsCity] | @CITYNAME | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1364 | SetText | `VisitTavern` | "I have heard amazing news of your family which I will reveal to you for "
                                            "1000 \x01.\n Tell me more.\n I'm not interested.\n" |  | — | literal | candidate; consumer review |
| src/town/Tavern.cpp | 1412 | SetText | `VisitTavern` | "'Good day, lads.'\n" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 272 | SetText | `SpeakToLeader` | "'Father, brave @RANK @PCNAME has rescued me from the evil Colonel Mendoza!'\n" | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 282 | SetText | `SpeakToLeader` | "'I have an amazing story to tell you, my love. " |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 283 | AppendText | `SpeakToLeader` | "While held captive I managed to obtain this piece of a map to the legendary lost "
                                 "city of the @LOSTCITY! " | (int)g_player.nLostCitiesFound | @LOSTCITY | literal | chain-only |
| src/town/Governor.cpp | 286 | AppendText | `SpeakToLeader` | "I will trust it to you for safekeeping.'\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 295 | SetText | `SpeakToLeader` | "'Father, I have much to tell you. However, I believe when @RANK @PCNAME returns he will "
                              "have a very important question to ask you!'\n" | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 309 | SetText | `SpeakToLeader` | "My dear @RANK @PCNAME, please come in...\n" | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 329 | SetText | `SpeakToLeader` | format |  | — | dynamic/conditional | candidate; consumer review |
| src/town/Governor.cpp | 345 | AppendText | `SpeakToLeader` | " and " |  | — | literal | chain-only |
| src/town/Governor.cpp | 352 | AppendText | `SpeakToLeader` | "the evil Spanish" |  | — | literal | chain-only |
| src/town/Governor.cpp | 355 | AppendText | `SpeakToLeader` | "the perfidious English" |  | — | literal | chain-only |
| src/town/Governor.cpp | 358 | AppendText | `SpeakToLeader` | "the slimy French" |  | — | literal | chain-only |
| src/town/Governor.cpp | 361 | AppendText | `SpeakToLeader` | "the greedy Dutch" |  | — | literal | chain-only |
| src/town/Governor.cpp | 369 | SetText | `SpeakToLeader` | "You may be interested to know that we are at peace with our neighbors." |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 371 | SetText | `SpeakToLeader` | "As you know we are at peace with our neighbors." |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 389 | AppendText | `SpeakToLeader` | " We have a peace treaty with " |  | — | literal | chain-only |
| src/town/Governor.cpp | 391 | AppendText | `SpeakToLeader` | " and " |  | — | literal | chain-only |
| src/town/Governor.cpp | 397 | AppendText | `SpeakToLeader` | "We have a peace treaty with:" |  | — | literal | chain-only |
| src/town/Governor.cpp | 401 | AppendText | `SpeakToLeader` | "the @NATIONALITY" | other | @NATIONALITY | literal | chain-only |
| src/town/Governor.cpp | 434 | SetText | `SpeakToLeader` | "I understand that recently " |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 436 | SetText | `SpeakToLeader` | "I understand that recently:\n" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 447 | AppendText | `SpeakToLeader` | " and " |  | — | literal | chain-only |
| src/town/Governor.cpp | 482 | AppendText | `SpeakToLeader` | "Excellent! The King will be pleased." |  | — | literal | chain-only |
| src/town/Governor.cpp | 486 | AppendText | `SpeakToLeader` | " Someday you might be promoted to @RANK." | rank + 1 | @RANK | literal | chain-only |
| src/town/Governor.cpp | 488 | AppendText | `SpeakToLeader` | " You're well on your way to the rank of @RANK." | rank + 1 | @RANK | literal | chain-only |
| src/town/Governor.cpp | 490 | AppendText | `SpeakToLeader` | " Soon you will be promoted to @RANK." | rank + 1 | @RANK | literal | chain-only |
| src/town/Governor.cpp | 513 | SetText | `SpeakToLeader` | format |  | — | dynamic/conditional | candidate; consumer review |
| src/town/Governor.cpp | 521 | AppendText | `SpeakToLeader` | " and " |  | — | literal | chain-only |
| src/town/Governor.cpp | 531 | AppendText | `SpeakToLeader` | " Such offenses will not go unpunished!\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 568 | SetText | `SpeakToLeader` | "I am pleased to offer a Letter of Marque which authorizes you to plunder and sink the ships "
                          "of our enemies!" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 573 | AppendText | `SpeakToLeader` | " A discreet payment of @NUM gold pieces will allow us to forgive your previous "
                                 "offenses against the @NATIONALITY crown.\n 'That seems reasonable.'\n 'I'll pass.'\n" | cost, (int)stats.nation | @NUM, @NATIONALITY | literal | chain-only |
| src/town/Governor.cpp | 584 | AppendText | `SpeakToLeader` | " The cost of this valuable document is a mere @NUM gold pieces.\n 'That seems "
                                     "reasonable.'\n 'I'll pass.'" | cost | @NUM | literal | chain-only |
| src/town/Governor.cpp | 618 | SetText | `SpeakToLeader` | "In recognition of your service to the @NATIONALITY crown, I am pleased to promote you "
                              "to the rank of @RANK, Congratulations! " | (int)stats.nation, (int)g_player.promotions[stats.nation] | @NATIONALITY, @RANK | literal | candidate; consumer review |
| src/town/Governor.cpp | 622 | AppendText | `SpeakToLeader` | "(@RANKBONUS in @NATIONALITY ports)\n" | RankWith(stats.nation), (int)stats.nation | @RANKBONUS, @NATIONALITY | literal | chain-only |
| src/town/Governor.cpp | 654 | SetText | `SpeakToLeader` | "I am also pleased to grant you an estate of @NUM acres on the outskirts of town.\n" | standing * s_governorAcresPerFavor | @NUM | literal | candidate; consumer review |
| src/town/Governor.cpp | 657 | SetText | `SpeakToLeader` | "I am happy to increase the size of your estate by @NUM acres.\n" | standing * s_governorAcresPerFavor | @NUM | literal | candidate; consumer review |
| src/town/Governor.cpp | 684 | SetText | `SpeakToLeader` | "@RANK @PCNAME, your deeds have not gone unnoticed at court. Would you swear your "
                                "allegiance to the @NATIONALITY crown?\n I would be honored.\n Perhaps another time.\n" | RankWith(stats.nation), g_playerName, (int)stats.nation | @RANK, @PCNAME, @NATIONALITY | literal | candidate; consumer review |
| src/town/Governor.cpp | 703 | SetText | `SpeakToLeader` | "As this map will show, the nearest enemy city is the @NATIONALITY city of @CITYNAME, "
                              "which lies a short distance to the @DIRECTION.\n" | (int)enemy.nation, g_cityNames[enemyCity], direction | @NATIONALITY, @CITYNAME, @DIRECTION | literal | candidate; consumer review |
| src/town/Governor.cpp | 707 | SetText | `SpeakToLeader` | "As this map will show, the nearest enemy city is the @NATIONALITY city of @CITYNAME, "
                              "which lies a long distance to the @DIRECTION.\n" | (int)enemy.nation, g_cityNames[enemyCity], direction | @NATIONALITY, @CITYNAME, @DIRECTION | literal | candidate; consumer review |
| src/town/Governor.cpp | 714 | SetText | `SpeakToLeader` | "Nearest Enemy City: @CITYNAME" | g_cityNames[enemyCity] | @CITYNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 739 | SetText | `SpeakToLeader` | "I am about to send the Brig '@SHIPNAME' to blockade @CITYNAME. Perhaps you would "
                                  "like to tag along and pluck a few @NATIONALITY prizes!\n" | g_sTmpShipName, g_cityNames[enemyCity], (int)enemy.nation | @SHIPNAME, @CITYNAME, @NATIONALITY | literal | candidate; consumer review |
| src/town/Governor.cpp | 765 | SetText | `SpeakToLeader` | "In fact a juicy @NATIONALITY @SHIPTYPE was seen this morning headed in that "
                                  "direction!\n" | (int)trader.nation, (int)trader.type | @NATIONALITY, @SHIPTYPE | literal | candidate; consumer review |
| src/town/Governor.cpp | 787 | SetText | `SpeakToLeader` | "I see by the scar on your cheek that you have been wounded in battle. Perhaps a brief "
                          "session with my fencing master will sharpen your skills." |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 789 | AppendText | `SpeakToLeader` | "\n No, it is but a scratch.\n Well, practice makes perfect.\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 799 | SetText | `SpeakToLeader` | "Instructor" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 844 | SetText | `SpeakToLeader` | "The governor's @BEAUTY daughter enters the room, 'My Mr. @PCNAME, you are quite a "
                                  "handsome young ruffian. Perhaps when you have achieved the rank of @RANK, you could "
                                  "escort me to the grand ball!'\n" | beauty, g_playerName, danceRank | @BEAUTY, @PCNAME, @RANK | literal | candidate; consumer review |
| src/town/Governor.cpp | 853 | SetText | `SpeakToLeader` | "The governor's @BEAUTY daughter enters the room, she admires your stylish clothing and "
                              "invites you to this evening's grand ball. Do you...\n Accept her invitation.\n Beat a "
                              "hasty retreat.\n" | beauty | @BEAUTY | literal | candidate; consumer review |
| src/town/Governor.cpp | 858 | SetText | `SpeakToLeader` | "The governor's @BEAUTY daughter enters the room, she seems quite taken with you and "
                              "invites you to this evening's grand ball. Do you...\n Accept her invitation.\n Beat a "
                              "hasty retreat.\n" | beauty | @BEAUTY | literal | candidate; consumer review |
| src/town/Governor.cpp | 867 | SetText | `SpeakToLeader` | "'Darling! How wonderful to see you again. Surely you will accompany me to this evening's "
                              "grand ball.' Do you...\n Accept her invitation.\n Beat a hasty retreat.\n" | beauty | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 882 | SetText | `SpeakToLeader` | "Excellent! Just follow my hand gestures and you'll do just fine.\n" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 906 | SetText | `SpeakToLeader` | "Why, @RANK @PCNAME you are so witty and charming. However, I hope your seamanship "
                                  "is better than your terpsichory!\n" | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 958 | SetText | `SpeakToLeader` | "The governor's @BEAUTY daughter enters the room, '@RANK @PCNAME, how nice to see you "
                          "again.'\n" | beauty, RankWith(stats.nation), g_playerName | @BEAUTY, @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 962 | SetText | `SpeakToLeader` | "The governor's @BEAUTY daughter enters the room, 'Darling! How wonderful to see you "
                              "again.'\n" | beauty | @BEAUTY | literal | candidate; consumer review |
| src/town/Governor.cpp | 974 | SetText | `SpeakToLeader` | "'@RANK @PCNAME, I understand you are quite a successful young swashbuckler. " | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 976 | AppendText | `SpeakToLeader` | "I have always dreamt of wearing a flashing ruby ring or sparkling diamond necklace. "
                             "Perhaps you shall come upon one in your travels.'" |  | — | literal | chain-only |
| src/town/Governor.cpp | 979 | AppendText | `SpeakToLeader` | "\n I hope that I shall, madam.\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 982 | AppendText | `SpeakToLeader` | "\n I just happen to have @APROP1!\n" | IT_Jewelry | @APROP1 | literal | chain-only |
| src/town/Governor.cpp | 985 | AppendText | `SpeakToLeader` | "\n I just happen to have @APROP2!\n" | IT_Jewelry | @APROP2 | literal | chain-only |
| src/town/Governor.cpp | 987 | AppendText | `SpeakToLeader` | " Ummm, I wouldn't know where to look.\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 995 | SetText | `SpeakToLeader` | "Oh my goodness, you shouldn't.\nWell OK. I'm overwhelmed!\n" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 1015 | SetText | `SpeakToLeader` | "'@RANK @PCNAME, I was so hoping you would return. " | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 1016 | AppendText | `SpeakToLeader` | "However, your generous gift has come to the attention of my fiance, a very jealous senior "
                             "lieutenant. " |  | — | literal | chain-only |
| src/town/Governor.cpp | 1018 | AppendText | `SpeakToLeader` | "In fact, he has challenged you to a duel upon your next visit!\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 1024 | SetText | `SpeakToLeader` | "As much as I detest the thought of bloodshed, I do hope that you will prove yourself to be "
                          "a fearless swordsman upon your return.\n" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 1033 | SetText | `SpeakToLeader` | "'@RANK @PCNAME, I knew that your courage would not desert you. " | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 1035 | AppendText | `SpeakToLeader` | "My jealous fiance awaits you by the fountain. " |  | — | literal | chain-only |
| src/town/Governor.cpp | 1036 | AppendText | `SpeakToLeader` | "I pray no harm will come to you.'\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 1037 | AppendText | `SpeakToLeader` | " Have no fear madam, I will deal with him quickly.\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 1038 | AppendText | `SpeakToLeader` | " Oh darn, I forgot my sword.\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 1064 | SetText | `SpeakToLeader` | "Fiance" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 1075 | SetText | `SpeakToLeader` | "'My my, @RANK @PCNAME, I trust you are not seriously injured. " | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 1077 | AppendText | `SpeakToLeader` | "Perhaps you would do well to meet my younger sister. Good bye.'\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 1145 | SetText | `SpeakToLeader` | "'@RANK @PCNAME, I believe you have a very important question to ask my father...'\n Sir, "
                          "I ask for your daughter's hand in marriage.\n Sorry, got to run.\n" | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 1152 | SetText | `SpeakToLeader` | "'Oh @RANK @PCNAME, I am the luckiest woman in the Western Hemisphere!'\n" | RankWith(stats.nation), g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 1158 | SetText | `SpeakToLeader` | "'I now pronounce you man and wife - you may kiss the bride.'\n" |  | — | literal | candidate; consumer review |
| src/town/Governor.cpp | 1201 | SetText | `SpeakToLeader` | "I trust you will tend to the @SHIPTYPE '@SHIPNAME' which is delivering an ultimatum to "
                              "@CITYNAME.\n" | (int)g_ships[shipIndex].type, g_sTmpShipName, g_cityNames[g_ships[shipIndex].destinationCity] | @SHIPTYPE, @SHIPNAME, @CITYNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 1207 | SetText | `SpeakToLeader` | "I trust you will tend to the @SHIPTYPE '@SHIPNAME' which is delivering a peace treaty to "
                              "@CITYNAME.\n" | (int)g_ships[shipIndex].type, g_sTmpShipName, g_cityNames[g_ships[shipIndex].destinationCity] | @SHIPTYPE, @SHIPNAME, @CITYNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 1241 | SetText | `SpeakToLeader` | "The King has ordered me to dispatch an offer of peace to the @NATIONALITY city of "
                                  "@CITYNAME." | recipient, g_cityNames[target] | @NATIONALITY, @CITYNAME | literal | candidate; consumer review |
| src/town/Governor.cpp | 1244 | AppendText | `SpeakToLeader` | " The offer will be carried by the @SHIPTYPE '@SHIPNAME'." | (int)g_ships[shipIndex].type, g_sTmpShipName | @SHIPTYPE, @SHIPNAME | literal | chain-only |
| src/town/Governor.cpp | 1248 | SetText | `SpeakToLeader` | "The King has ordered me to dispatch an ultimatum to the @NATIONALITY city of "
                                  "@CITYNAME which will surely lead to war with @NATION." | recipient, g_cityNames[target], recipient | @NATIONALITY, @CITYNAME, @NATION | literal | candidate; consumer review |
| src/town/Governor.cpp | 1251 | AppendText | `SpeakToLeader` | " The ultimatum will be carried by the @SHIPTYPE '@SHIPNAME'." | (int)g_ships[shipIndex].type, g_sTmpShipName | @SHIPTYPE, @SHIPNAME | literal | chain-only |
| src/town/Governor.cpp | 1255 | AppendText | `SpeakToLeader` | " Please insure that this vessel arrives safely at it's destination.\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 1256 | AppendText | `SpeakToLeader` | " I will escort it personally.\n I doubt an escort is necessary.\n" |  | — | literal | chain-only |
| src/town/Governor.cpp | 1284 | SetText | `SpeakToLeader` | format | RankWith(stats.nation), g_playerName | — | dynamic/conditional | candidate; consumer review |
| src/town/Shipwright.cpp | 413 | SetText | `Shipwright::Run` | refusal |  | — | dynamic/conditional | UTF-8 candidate; consumer audit accepted ([report](formatter-package-3-shipwright-refusal-audit.md)); keep the current English fallback; translation is deferred outside UTF-8 migration |
| src/town/Shipwright.cpp | 461 | SetText | `Shipwright::Run` | "@SHIPTYPE (@NUM tons)" | type, g_shipTypes[type].maxCargo | @SHIPTYPE, @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 464 | SetText | `Shipwright::Run` | "'@SHIPNAME'" | g_playerShipNames[s_shipwrightShip % FLEET_SIZE] | @SHIPNAME | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 469 | SetText | `Shipwright::Run` | "You will need to dispose of @NUM tons of cargo if you sell this ship.\n" | abs(space - g_shipTypes[g_ships[s_shipwrightShip].type].maxCargo) | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 476 | SetText | `Shipwright::Run` | "Sail Damage: @NUM%" | sailDamage | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 480 | SetText | `Shipwright::Run` | "Hull Damage: @NUM%" | hullDamage | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 487 | SetText | `Shipwright::Run` | "The shipwright can upgrade your ships with @UPGRADE (@UPGRADED)." | m_upgrade, m_upgrade | @UPGRADE, @UPGRADED | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 490 | SetText | `Shipwright::Run` | "The shipwright offers to upgrade your ship with @UPGRADE (@UPGRADED). " | m_upgrade, m_upgrade | @UPGRADE, @UPGRADED | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 493 | AppendText | `Shipwright::Run` | "Unfortunately, you need @NUM gold." | upgradeCost | @NUM | literal | chain-only |
| src/town/Shipwright.cpp | 504 | SetText | `Shipwright::Run` | "Gold: @NUM" | g_player.stock[GT_Gold] | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 508 | SetText | `Shipwright::Run` | "Space in hold: @NUM tons" | space | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 517 | SetText | `Shipwright::Run` | "@UPGRADE" | upgrade | @UPGRADE | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 548 | SetText | `Shipwright::Run` | "Repair\n@NUM gold" | repairCost | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 572 | SetText | `Shipwright::Run` | "Sell\n@NUM gold" | salePrice | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 594 | SetText | `Shipwright::Run` | "Upgrade: @UPGRADE\n@NUM gold" | m_upgrade, upgradeCost | @UPGRADE, @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 660 | SetText | `Shipwright::Run` | "Ship #@NUM" | slot + 1 | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 731 | SetText | `Shipwright::Run` | "Are you sure you want to sell this ship and dump @NUM tons of cargo and "
                                          "lose @NUM crew?\n 'Yes, I'm sure.'\n 'On second thought, no.'\n" | tons, crew | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 735 | SetText | `Shipwright::Run` | "Are you sure you want to sell this ship and dump @NUM tons of cargo?\n "
                                          "'Yes, I'm sure.'\n 'On second thought, no.'\n" | tons | @NUM | literal | candidate; consumer review |
| src/town/Shipwright.cpp | 740 | SetText | `Shipwright::Run` | "Are you sure you want to sell this ship and lose @NUM crew?\n 'Yes, I'm "
                                      "sure.'\n 'On second thought, no.'\n" | crew | @NUM | literal | candidate; consumer review |
| src/town/TownGossip.cpp | 145 | AppendText | `CommentAboutNearbyVillainQuests` | format | *name, g_cityNames[cityIndex], g_cityNames[villainShip.startingCity], daysAgo | — | dynamic/conditional | chain-only |
| src/town/TownGossip.cpp | 169 | AppendText | `CommentAboutNearbyVillainQuests` | format | *name, g_cityNames[cityIndex], daysAgo, g_cityNames[villainShip.destinationCity] | — | dynamic/conditional | chain-only |
| src/town/TownGossip.cpp | 173 | AppendText | `CommentAboutNearbyVillainQuests` | " Hmmmm, I'll note that in my log.\n" |  | — | literal | chain-only |
| src/town/TownGossip.cpp | 246 | SetText | `CommentAboutDaughterOrUpgradeOrGoods` | format | good, g_cityNames[bestCity], g_cities[bestCity].goodPrices[good] | — | dynamic/conditional | candidate; consumer review |
| src/town/TownGossip.cpp | 267 | SetText | `CommentAboutDaughterOrUpgradeOrGoods` | "'The shipwright in @CITYNAME can upgrade your ship with @UPGRADE if you like. " | g_cityNames[bestCity], GossipUpgradeOfferedIn(bestCity) | @CITYNAME, @UPGRADE | literal | candidate; consumer review |
| src/town/TownGossip.cpp | 269 | AppendText | `CommentAboutDaughterOrUpgradeOrGoods` | "Your ship will @UPGRADED.'\n" | GossipUpgradeOfferedIn(bestCity) | @UPGRADED | literal | chain-only |
| src/town/TownGossip.cpp | 290 | SetText | `CommentAboutDaughterOrUpgradeOrGoods` | "'I hear you've been introduced to the governor's daughter. Ain't she a real beauty!'" |  | — | literal | candidate; consumer review |
| src/town/TownGossip.cpp | 293 | SetText | `CommentAboutDaughterOrUpgradeOrGoods` | "'I hear you've been introduced to the governor of @CITYNAME's daughter? Ain't she a real "
                             "beauty!'" | g_cityNames[bestCity] | @CITYNAME | literal | candidate; consumer review |
| src/town/TownGossip.cpp | 299 | SetText | `CommentAboutDaughterOrUpgradeOrGoods` | "'Have you been introduced to the governor's daughter? They say she's a real beauty.'" |  | — | literal | candidate; consumer review |
| src/town/TownGossip.cpp | 302 | SetText | `CommentAboutDaughterOrUpgradeOrGoods` | "'Have you been introduced to the governor of @CITYNAME's daughter? They say she's a real "
                         "beauty.'" | g_cityNames[bestCity] | @CITYNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 126 | AppendText | `ListNearbyColonies` | oddLine | g_cityNames[city] | — | dynamic/conditional | chain-only |
| src/town/TownLeaders.cpp | 128 | AppendText | `ListNearbyColonies` | evenLine | g_cityNames[city] | — | dynamic/conditional | chain-only |
| src/town/TownLeaders.cpp | 165 | SetText | `SpeakToPirateCaptain` | "'Since you were last here the men have set out to sea seeking plunder. They should "
                              "return in a few months.'\n" |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 173 | SetText | `SpeakToPirateCaptain` | g_textPirateHunter |  | — | dynamic/conditional | candidate; consumer review |
| src/town/TownLeaders.cpp | 175 | SetText | `SpeakToPirateCaptain` | g_textHavenPlunder |  | — | dynamic/conditional | candidate; consumer review |
| src/town/TownLeaders.cpp | 180 | SetText | `SpeakToPirateCaptain` | "My men have gambled away their last golden doubloons. It is time to take to the seas to "
                              "plunder and pillage! " |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 182 | AppendText | `SpeakToPirateCaptain` | "Which city is most weakly defended?\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 187 | AppendText | `SpeakToPirateCaptain` | " The time is not right, captain.\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 193 | SetText | `SpeakToPirateCaptain` | "Very well, plunder awaits!\n" |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 205 | SetText | `SpeakToPirateCaptain` | "I understand you are now the @ORDINAL ranked pirate in the Caribbean. Well, I am not "
                          "impressed." | g_topPirates[0].ordinal | @ORDINAL | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 209 | SetText | `SpeakToPirateCaptain` | "I am @TOP10, the @ORDINAL ranked pirate in the Caribbean, and you are not!" | g_topPirateNames[captain], g_topPirates[captain].ordinal | @TOP10, @ORDINAL | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 213 | SetText | `SpeakToPirateCaptain` | "You'll soon regret stealing my buried treasure." |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 215 | AppendText | `SpeakToPirateCaptain` | " Now go away you little pile of dog poop or I'll give you the Black Spot.\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 241 | SetText | `SpeakToMayor` | "'I have been appointed as the new governor of @CITYNAME. " | g_cityNames[governorCity] | @CITYNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 242 | AppendText | `SpeakToMayor` | "I have big plans for economic growth. " |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 243 | AppendText | `SpeakToMayor` | "@PCNAME, I assume you will protect my ship from harm as I travel to assume my new "
                                 "duties.'\n" | g_playerName | @PCNAME | literal | chain-only |
| src/town/TownLeaders.cpp | 263 | SetText | `SpeakToMayor` | "Our farmers have developed a disease-resistant variety of sugar cane, which we gladly share "
                          "with our fellow colonists.\n" |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 269 | AppendText | `SpeakToMayor` | " I care little for agriculture.\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 278 | SetText | `SpeakToMayor` | "We will send them at once, @PCNAME.\n" | g_playerName | @PCNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 286 | SetText | `SpeakToMayor` | "'So you have returned? Things here are much the same as last time you visited.'" |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 298 | SetText | `ShowAbbotNothingNew` | "'Back so soon? Not much has happened since your last visit.'" |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 312 | SetText | `SpeakToAbbot` | "'Back so soon? Not much has happened since your last visit.'" |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 322 | SetText | `SpeakToAbbot` | g_textAbbotNoHelp |  | — | dynamic/conditional | candidate; consumer review |
| src/town/TownLeaders.cpp | 359 | SetText | `SpeakToAbbot` | "A ship carrying refugees from Europe has arrived at our mission. " |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 360 | AppendText | `SpeakToAbbot` | "These hard-working immigrants seek a home in the New World, can you help "
                                     "them?\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 366 | AppendText | `SpeakToAbbot` | " Their problems do not concern me.\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 380 | SetText | `SpeakToAbbot` | "Godspeed, good captain @PCNAME.\n" | g_playerName | @PCNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 394 | SetText | `SpeakToAbbot` | "'I see that the @NATIONALITY have put a price on your head, yet I sense that you are a "
                              "basically good person. " | g_cityStats[city].nation | @NATIONALITY | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 397 | AppendText | `SpeakToAbbot` | "If you wish I will send Brother Paolo to my friend, the Governor of @CITYNAME, and he "
                                 "will grant you amnesty upon my recommendation.'\n" | g_cityNames[city] | @CITYNAME | literal | chain-only |
| src/town/TownLeaders.cpp | 401 | AppendText | `SpeakToAbbot` | " I will escort Brother Paolo personally.\n No, I despise the @NATIONALITY.\n" | g_cityStats[city].nation | @NATIONALITY | literal | chain-only |
| src/town/TownLeaders.cpp | 411 | SetText | `SpeakToAbbot` | "Godspeed, good captain @PCNAME.\n" | g_playerName | @PCNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 414 | SetText | `SpeakToAbbot` | "As you wish captain @PCNAME.\n" | g_playerName | @PCNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 452 | SetText | `SpeakToIndianChief` | refusal |  | — | dynamic/conditional | candidate; consumer review |
| src/town/TownLeaders.cpp | 463 | SetText | `SpeakToIndianChief` | "Our warriors grow tired of the presence of the European colonists. Our war canoe is "
                          "prepared." |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 465 | AppendText | `SpeakToIndianChief` | "Which city is weak and ripe for destruction?\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 470 | AppendText | `SpeakToIndianChief` | " The time is not yet right, chief.\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 478 | SetText | `SpeakToIndianChief` | "We will crush the weaklings, @PCNAME.\n" | g_playerName | @PCNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 483 | SetText | `SpeakToIndianChief` | "'Your face looks very familiar. Our war canoe is presently under repair.'" |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 538 | SetText | `ReceiveGiftFromDaughter` | "'I almost forgot, a recent visitor told wondrous tales of the fabled Lost City of "
                                  "the @LOSTCITY. " | g_player.nLostCitiesFound | @LOSTCITY | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 541 | AppendText | `ReceiveGiftFromDaughter` | "I was able to make some quick notes - I will trust these to you for "
                                     "safekeeping.'\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 575 | SetText | `ReceiveGiftFromDaughter` | "My, @RANK @PCNAME you are such a charming rogue. Perhaps you could use one of "
                                  "these items...\n " | (unsigned char)g_player.promotions[nation], g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 580 | AppendText | `ReceiveGiftFromDaughter` | "@PROP1.\n " | items[i] | @PROP1 | literal | chain-only |
| src/town/TownLeaders.cpp | 582 | AppendText | `ReceiveGiftFromDaughter` | "@PROP2.\n " | items[i] | @PROP2 | literal | chain-only |
| src/town/TownLeaders.cpp | 595 | SetText | `ReceiveGiftFromDaughter` | "The @PROP1, apparently @PROP3." | item, item | @PROP1, @PROP3 | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 597 | SetText | `ReceiveGiftFromDaughter` | "The @PROP2, apparently @PROP3." | item, item | @PROP2, @PROP3 | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 599 | AppendText | `ReceiveGiftFromDaughter` | "\n I'll take it.\n What else have you got?\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 613 | SetText | `ReceiveGiftFromDaughter` | "Please come back soon, I look forward to hearing more of your daring adventures.\n" |  | — | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 632 | SetText | `ReceiveGiftFromDaughter` | "My, @RANK @PCNAME you are such a charming rogue. " | (unsigned char)g_player.promotions[nation], g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 634 | AppendText | `ReceiveGiftFromDaughter` | "I believe I mentioned this to you earlier...\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 682 | SetText | `ReceiveGiftFromDaughter` | "My, @RANK @PCNAME you are such a charming rogue. " | (unsigned char)g_player.promotions[nation], g_playerName | @RANK, @PCNAME | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 684 | AppendText | `ReceiveGiftFromDaughter` | "I have information that may interest you...\n" |  | — | literal | chain-only |
| src/town/TownLeaders.cpp | 692 | SetText | `ReceiveGiftFromDaughter` | "A 1000 gold reward is offered for a certain Mr. @CHAR. Chatterley who is wanted "
                                      "by the crown for indecency. " | letter | @CHAR | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 698 | SetText | `ReceiveGiftFromDaughter` | "A 2000 gold reward is offered for a certain Mr. @CHAR. Farthingsworth who is "
                                      "wanted by the crown for embezzlement. " | letter | @CHAR | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 704 | SetText | `ReceiveGiftFromDaughter` | "A 3000 gold reward is offered for a certain Mr. @CHAR. Connery who is wanted by "
                                      "the crown for espionage. " | letter | @CHAR | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 710 | SetText | `ReceiveGiftFromDaughter` | "A 4000 gold reward is offered for a certain Mr. @CHAR. Shawshank who is wanted "
                                      "by the crown for blackmail. " | letter | @CHAR | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 716 | SetText | `ReceiveGiftFromDaughter` | "A 5000 gold reward is offered for a certain Mr. @CHAR. Faulkes who is wanted by "
                                      "the crown for treason. " | letter | @CHAR | literal | candidate; consumer review |
| src/town/TownLeaders.cpp | 722 | AppendText | `ReceiveGiftFromDaughter` | "I have reason to believe he is hiding in the city of @CITYNAME, the tavernkeeper "
                                 "there will assist you.\n" | g_cityNames[g_missions[mission].city] | @CITYNAME | literal | chain-only |
| src/town/TownLeaders.cpp | 725 | AppendText | `ReceiveGiftFromDaughter` | " Excellent, I'll note that in my log.\n" |  | — | literal | chain-only |

*Function names are resolved from function definitions preceding the call; global-scope calls are marked explicitly. Control-flow nesting is still described separately in §6.*


### 3.1 Enclosing-function totals

Function ownership is verified for every call site. The totals below reconcile to the per-file and global raw counts.

| Source file | Enclosing function | SetText | AppendText | Total |
|---|---|---:|---:|---:|
| `src/town/TownMenu.cpp` | `VisitMerchant` | 3 | 0 | 3 |
| `src/town/TownMenu.cpp` | `DivideLoot` | 6 | 14 | 20 |
| `src/town/TownMenu.cpp` | `VisitTown` | 6 | 14 | 20 |
| `src/town/TradeScreen.cpp` | `TradeScreen::Run` | 5 | 0 | 5 |
| `src/town/TradeScreen.cpp` | `TradeScreen::Draw` | 20 | 3 | 23 |
| `src/town/Tavern.cpp` | `VisitTavern` | 55 | 29 | 84 |
| `src/town/Governor.cpp` | `SpeakToLeader` | 45 | 38 | 83 |
| `src/town/Shipwright.cpp` | `Shipwright::Run` | 18 | 1 | 19 |
| `src/town/TownGossip.cpp` | `CommentAboutNearbyVillainQuests` | 0 | 3 | 3 |
| `src/town/TownGossip.cpp` | `CommentAboutDaughterOrUpgradeOrGoods` | 6 | 1 | 7 |
| `src/town/TownLeaders.cpp` | `ListNearbyColonies` | 0 | 2 | 2 |
| `src/town/TownLeaders.cpp` | `SpeakToPirateCaptain` | 8 | 3 | 11 |
| `src/town/TownLeaders.cpp` | `SpeakToMayor` | 4 | 3 | 7 |
| `src/town/TownLeaders.cpp` | `ShowAbbotNothingNew` | 1 | 0 | 1 |
| `src/town/TownLeaders.cpp` | `SpeakToAbbot` | 7 | 4 | 11 |
| `src/town/TownLeaders.cpp` | `SpeakToIndianChief` | 4 | 2 | 6 |
| `src/town/TownLeaders.cpp` | `ReceiveGiftFromDaughter` | 12 | 8 | 20 |
| **Total** | **17 functions** | **200** | **125** | **325** |
## 4. Token and argument semantics

### 4.1 Production type model

The production eTextTokenKind enum distinguishes:
- TTK_NUMBER / __NUM: Number(int).
- TTK_CHAR / __CHAR: Character(char).
- TTK_LIST / __VAR: index into that token's configured Value list.
- TTK_STRING / __STR: String(char*).
- TTK_GENERIC, TTK_PERSON, fixed-gender variants, TTK_SINGULAR and TTK_PLURAL: NameRecord-like text plus gender/plural metadata as dictated by the kind.

### 4.2 Token definitions referenced by Package 3

| Token | RU text.ini Type | Typed meaning |
|---|---|---|
| @ANATIONALITY | __VAR | ListIndex |
| @APROP1 | __VAR | ListIndex |
| @APROP2 | __VAR | ListIndex |
| @BEAUTY | __VAR | ListIndex |
| @CHAR | __CHAR | Character(char) |
| @CITYNAME | __PER | Name(gender,singular) |
| @CITYTYPE | __VAR | ListIndex |
| @DIFFICULTY | __VAR | ListIndex |
| @DIRECTION | __VAR | ListIndex |
| @EVILNAME | __MALE | Name(fixed male singular) |
| @HEALTH | __VAR | ListIndex |
| @ITEM | __VAR | ListIndex |
| @LOSTCITY | __VAR | ListIndex |
| @MONTH | __VAR | ListIndex |
| @NATION | __VAR | ListIndex |
| @NATIONALITY | __VAR | ListIndex |
| @NPCADJECTIVE | __VAR | ListIndex |
| @NPCNAME | __MALE | Name(fixed male singular) |
| @NUM | __NUM | Number(int) |
| @ORDINAL | __VAR | ListIndex |
| @PCNAME | __MALE | Name(fixed male singular) |
| @PROP1 | __VAR | ListIndex |
| @PROP2 | __VAR | ListIndex |
| @PROP3 | __VAR | ListIndex |
| @RANK | __VAR | ListIndex |
| @RANKBONUS | __VAR | ListIndex |
| @RAREPROP1 | __VAR | ListIndex |
| @RAREPROP2 | __VAR | ListIndex |
| @RELATIVE | __VAR | ListIndex |
| @SHARE | __VAR | ListIndex |
| @SHIPNAME | __PER | Name(gender,singular) |
| @SHIPTYPE | __VAR | ListIndex |
| @SPEC | __VAR | ListIndex |
| @TOP10 | __MALE | Name(fixed male singular) |
| @TRADER | __VAR | ListIndex |
| @UNIQUES | __VAR | ListIndex |
| @UPGRADE | __VAR | ListIndex |
| @UPGRADED | __VAR | ListIndex |

### 4.3 Required semantic distinctions

- @NUM → Number(int), never a list index.
- @CHAR → Character(char32_t); source sites often explicitly cast to char because mission letters are ASCII.
- @CITYTYPE is __VAR → ListIndex. The dynamic `description` alternatives at TownMenu.cpp:840–850 place it after @NATIONALITY; the SetText at line 857 supplies `GetCityRank(cityIndex)` in that second token position. Validate the producer's range and mapping against the `[CITYTYPE]` Value order.
- @RELATIVE, @QUAYLE, @NATIONALITY, @ANATIONALITY and all other __VAR tokens → ListIndex(size_t), not String.
- @TOP10, @NPCNAME, @EVILNAME and @PCNAME use configured fixed-gender semantics. In this RU resource they are __MALE: use fixed male singular Name metadata; do not infer gender from runtime character.
- @CITYNAME and @SHIPNAME are __PER: Name with gender-sensitive singular metadata.
- @RANK, @SHIPTYPE, @UPGRADE, @UPGRADED, @ITEM, property tokens, @DIFFICULTY, @ORDINAL, @BEAUTY, @SPEC and @TRADER must follow their actual text.ini Type and Value order. Where Type is __VAR, pass ListIndex even if the displayed result looks like a string.
- UPGRADE/UPGRADED and property families have Link relationships. Keep paired indices aligned; never independently choose their strings.
- Repeated tokens remain positional. Verify order against expansion and translated placeholders, not only argument count.

### 4.4 Site-specific semantic hotspots

- @RANK receives RankWith(...), promotion-array bytes and rank variables. Confirm rank-to-list offset and valid range at each producer.
- @SHIPTYPE receives ship-type enum/index values; preserve exact enum-to-list mapping.
- @UPGRADE/@UPGRADED paired indices must remain aligned in Shipwright and TownGossip.
- @CHAR letter arguments are mission-derived characters, not numeric display values or list indices.
- @TRADER receives m_mode, an enum/index. Validate mode values against the TRADER list order.
- @CITYTYPE receives `GetCityRank(cityIndex)` at TownMenu.cpp:857. Validate the enum/index mapping and range against `[CITYTYPE]`.
- @HEALTH, @MONTH, @SHARE, @LOSTCITY, @RELATIVE and less obvious tokens require explicit bounds and source-type checks.

## 5. Dynamic format sources and producer tracing

Dynamic expressions are not assumed to be literals. Local producers visible in the seven files are identified here; globals and caller-supplied values remain cross-file dependencies.

| Site | Dynamic source | Producer / branch semantics | Required treatment |
|---|---|---|---|
| TownMenu.cpp:285 | refusal | Modern relation logic selects g_textIndianNoHelp, g_textIndianCruel, g_textPirateHunter, g_textCaptainGrudge, g_textMerchantEnemy or g_textMerchantVillain; otherwise a Spanish-heretic literal is used. | Trace global declarations, initialization and encoding; not a simple literal. |
| TownMenu.cpp:405 | shareText | Five literal narrative variants selected by shareStep; each contains @NUM and control byte 0x01. | Five-branch format family; preserve Number argument and control marker. |
| TownMenu.cpp:857 | description | Five wealth-level branches; all use @NATIONALITY, @CITYTYPE, @CITYNAME and @NUM. | Branch matrix; nation/city type are list indices, city is Name, population is Number. |
| TownMenu.cpp:903 | options | Town type selects pirate haven, Indian village, Jesuit mission or colony options; some branches jump to colonyOptions. | Preserve branch selection, disabled-option flags and choice-index mapping. |
| TownMenu.cpp:931 | leave | Landing-party town type chooses Leave Pirate Haven/Village/Mission/Town; otherwise Sail away. | Preserve town-card choice order. |
| TradeScreen.cpp:761, 777 | format | Goods loop selects @NUM gold, @NUM guns or @NUM tons; amount is calculated separately from stock. | Dynamic finite set; keep amount and format branch coupled. |
| TradeScreen.cpp:836 | conditional format | Merchant selects Total stock; other mode selects Total cargo. | Preserve mode condition and numeric argument. |
| Tavern.cpp:315 | format | Branch-selected tavern introduction using current city NameRecord. | Enumerate all assignments at the preceding branch; do not assume one literal. |
| Tavern.cpp:382 | remark | Dynamic bartender remark appended after bartender lead-in. | Trace all producers and determine raw format vs already-formatted text. |
| Governor.cpp | local format families | Multiple formats selected by diplomatic state, list lengths, reward/standing and narrative branches. | Each producer family needs its own token-signature and argument matrix. |
| TownGossip.cpp:145, 169 | format + name | Villain class selects EVILNAME, NPCNAME or TOP10 and matching NameRecord pointer. The two quest-state formats differ in argument order. | Preserve three-way pairing, Name metadata and exact positional order. |
| TownGossip.cpp:246 | format | Selected in goods/daughter/upgrade gossip logic; arguments include good, best-city NameRecord and price. | Trace each assignment and validate each token signature. |
| TownLeaders.cpp:126, 128 | oddLine/evenLine | Parameters to ListNearbyColonies; selected by nation parity and supplied by callers. | Inspect every caller; confirm each supplied format accepts one city Name. |
| TownLeaders.cpp:452 | refusal | Selected from Indian-relations/artifact/favor refusal text globals. | Trace global declaration, resource source, encoding and initialization. |
| Multiple files | shared refusal globals | Same relation/refusal strings appear in TownMenu, Shipwright and TownLeaders. | Cross-file encoding and token audit mandatory. |

## 6. Append-chain inventory

### 6.1 Rule

Legacy SetText resets formatter output; AppendText extends it. A UTF-8 migration must produce each complete logical chain in one encoding domain. Never append legacy CP1251 output to an already UTF-8 buffer. A failed later fragment must not leave a half-published UTF-8 prefix followed by legacy suffix bytes.

### 6.2 Function-local SetText-to-AppendText groupings

Each `SetText` starts a candidate chain within its actual enclosing function; following `AppendText` calls are listed up to the next `SetText` in that same function. The line numbers are lexical source-order candidates, not a control-flow proof. Mutually exclusive branches still require branch-aware runtime tests. An `AppendText` before any local `SetText` is reported separately and is never attached to a preceding function's last `SetText.

- `src/town/TownMenu.cpp` — `VisitMerchant` (3 SetText, 0 AppendText): SetText→AppendText: 285→—; 290→—; 295→—.
- `src/town/TownMenu.cpp` — `DivideLoot` (6 SetText, 14 AppendText): SetText→AppendText: 380→405, 418, 419, 421; 440→—; 444→448, 451, 452, 453, 455, 456, 457, 459, 460; 464→465; 484→—; 506→—.
- `src/town/TownMenu.cpp` — `VisitTown` (6 SetText, 14 AppendText): SetText→AppendText: 857→860, 866, 868, 873, 878, 885, 888, 891, 903, 911, 931; 1055→1059; 1071→1074; 1089→1092; 1107→—; 1111→—.
- `src/town/TradeScreen.cpp` — `TradeScreen::Run` (5 SetText, 0 AppendText): SetText→AppendText: 461→—; 463→—; 469→—; 471→—; 479→—.
- `src/town/TradeScreen.cpp` — `TradeScreen::Draw` (20 SetText, 3 AppendText): SetText→AppendText: 690→—; 702→—; 714→—; 719→—; 761→—; 777→—; 804→—; 811→—; 817→—; 828→—; 836→—; 876→—; 891→892, 896, 899; 908→—; 915→—; 923→—; 936→—; 939→—; 953→—; 972→—.
- `src/town/Tavern.cpp` — `VisitTavern` (55 SetText, 29 AppendText): SetText→AppendText: 251→—; 292→—; 315→325, 327; 344→—; 352→382; 402→—; 407→—; 415→420; 430→—; 435→437; 443→444, 451, 455, 460, 465, 468; 480→482, 485; 492→494; 511→—; 513→—; 518→—; 522→—; 553→555, 560; 587→—; 616→—; 623→—; 633→640; 663→—; 670→—; 679→686; 712→—; 720→—; 730→—; 741→—; 748→—; 756→764; 822→824; 839→—; 861→—; 886→890; 893→897; 923→927; 939→943; 954→—; 1035→1040; 1067→—; 1078→—; 1106→1110; 1131→—; 1162→—; 1168→—; 1174→—; 1180→—; 1240→—; 1245→—; 1302→—; 1306→1311, 1314, 1315; 1344→—; 1364→—; 1412→—.
- `src/town/Governor.cpp` — `SpeakToLeader` (45 SetText, 38 AppendText): SetText→AppendText: 272→—; 282→283, 286; 295→—; 309→—; 329→345, 352, 355, 358, 361; 369→—; 371→389, 391, 397, 401; 434→—; 436→447, 482, 486, 488, 490; 513→521, 531; 568→573, 584; 618→622; 654→—; 657→—; 684→—; 703→—; 707→—; 714→—; 739→—; 765→—; 787→789; 799→—; 844→—; 853→—; 858→—; 867→—; 882→—; 906→—; 958→—; 962→—; 974→976, 979, 982, 985, 987; 995→—; 1015→1016, 1018; 1024→—; 1033→1035, 1036, 1037, 1038; 1064→—; 1075→1077; 1145→—; 1152→—; 1158→—; 1201→—; 1207→—; 1241→1244; 1248→1251, 1255, 1256; 1284→—.
- `src/town/Shipwright.cpp` — `Shipwright::Run` (18 SetText, 1 AppendText): SetText→AppendText: 413→—; 461→—; 464→—; 469→—; 476→—; 480→—; 487→—; 490→493; 504→—; 508→—; 517→—; 548→—; 572→—; 594→—; 660→—; 731→—; 735→—; 740→—.
- `src/town/TownGossip.cpp` — `CommentAboutNearbyVillainQuests` (0 SetText, 3 AppendText): entry AppendText 145, 169, 173.
- `src/town/TownGossip.cpp` — `CommentAboutDaughterOrUpgradeOrGoods` (6 SetText, 1 AppendText): SetText→AppendText: 246→—; 267→269; 290→—; 293→—; 299→—; 302→—.
- `src/town/TownLeaders.cpp` — `ListNearbyColonies` (0 SetText, 2 AppendText): entry AppendText 126, 128.
- `src/town/TownLeaders.cpp` — `SpeakToPirateCaptain` (8 SetText, 3 AppendText): SetText→AppendText: 165→—; 173→—; 175→—; 180→182, 187; 193→—; 205→—; 209→—; 213→215.
- `src/town/TownLeaders.cpp` — `SpeakToMayor` (4 SetText, 3 AppendText): SetText→AppendText: 241→242, 243; 263→269; 278→—; 286→—.
- `src/town/TownLeaders.cpp` — `ShowAbbotNothingNew` (1 SetText, 0 AppendText): SetText→AppendText: 298→—.
- `src/town/TownLeaders.cpp` — `SpeakToAbbot` (7 SetText, 4 AppendText): SetText→AppendText: 312→—; 322→—; 359→360, 366; 380→—; 394→397, 401; 411→—; 414→—.
- `src/town/TownLeaders.cpp` — `SpeakToIndianChief` (4 SetText, 2 AppendText): SetText→AppendText: 452→—; 463→465, 470; 478→—; 483→—.
- `src/town/TownLeaders.cpp` — `ReceiveGiftFromDaughter` (12 SetText, 8 AppendText): SetText→AppendText: 538→541; 575→580, 582; 595→—; 597→599; 613→—; 632→634; 682→684; 692→—; 698→—; 704→—; 710→—; 716→722, 725.

**Append-only helper / caller-owned buffer cases**

- `TownLeaders.cpp::ListNearbyColonies` has no local `SetText`; it appends at lines 126 and 128. It is called from `SpeakToPirateCaptain` (call line 184; caller `SetText` 180 and `AppendText` 182), `SpeakToMayor` (266; caller `SetText` 263), `SpeakToAbbot` (363; caller `SetText` 359 and `AppendText` 360), and `SpeakToIndianChief` (467; caller `SetText` 463 and `AppendText` 465). The helper's two appends extend each caller-owned formatter buffer between the caller's own operations; include them in the caller's logical chain when migrating, but do not assign them to the caller's function column.
- `TownGossip.cpp::CommentAboutNearbyVillainQuests` has no local `SetText`; it appends at lines 145, 169, and 173. `TownGossip.h` documents that it writes into `g_textFormatter`. No caller appears among the `src/town/` files at this baseline, so the external caller/buffer owner remains an explicit cross-directory trace item; do not attach these appends to a preceding source-order `SetText`.

These helper effects are why function-local grouping and interprocedural buffer ownership are tracked separately. The table above deliberately does not pretend to prove the runtime path through helper calls.
### 6.3 Major branch-sensitive chains

- TownMenu / VisitTown: description → optional unique-town fragment → town-type-specific conversation choices → dynamic options → status → dynamic leave. Preserve option order, disabled-option mask and returned choice indices.
- TownMenu / DivideLoot: opening sentence → selected share sentence → flagship name → difficulty/share/amount → choice lines. Later retirement/continue branches reset the formatter for alternate prompts. Preserve morale side effects and choice enum mapping.
- TradeScreen / prize ship: initial question → ship type/cargo → one of two crew-shortage explanations. One dialog composition.
- Tavern: EVILNAME/NPCNAME/TOP10 alternatives, quest status, city/day data, rewards, optional rare-property offers, refusal/acceptance options and acknowledgements. Treat each dialogue state as a chain.
- Governor: war/treaty lists, standing/reward descriptions, daughter's dialogue and marriage sequence include long conditional chains and list-building loops.
- TownLeaders: nearby-colony helper appends caller-provided formats; determine reset ownership at every caller.
- TownGossip: villain-quest fragments are appended in a helper; determine whether the caller establishes initial buffer and whether previous output is retained.

### 6.4 Chain questions required before implementation

1. Does every path execute SetText before its first AppendText?
2. Which branches reset text and which continue it?
3. Is a prefix measured, wrapped, drawn or shown before later appends?
4. Is any dynamic fragment already formatted? Does it contain @ tokens or legacy bytes?
5. Does any chain mix g_strBuffer, local String, g_savedStrBuffer or direct concatenation?
6. Do branch alternatives preserve option-to-choice index mapping?
7. Are appends from loops bounded and ordered identically?

## 7. Compatibility hazards

The compatibility contract is docs/formatter-compatibility-audit.md. Relevant points:

### 7.1 g_strBuffer / g_savedStrBuffer lifetimes

- Legacy SetText/AppendText mutate formatter state and mirror to m_output when configured; consumers commonly read g_strBuffer.
- New UTF-8 APIs return owning Utf8Text and do not automatically update m_output or g_strBuffer.
- Trace each next WordWrap, MeasureText, MeasureTextScaled, DrawHudText, ShowMessageBox, ShowLeaderBox or helper that implicitly reads g_strBuffer.
- Check g_savedStrBuffer around nested town scenes, dialogs and redraws. Save/restore must not resurrect stale CP1251 bytes or overwrite caller output.
- Legacy char* results are formatter-owned and may be invalidated by later calls; copy before retaining. Utf8Text has different lifetime semantics.

### 7.2 OnTextFormatted and language behavior

- PiratesTextFormatter::OnTextFormatted performs Talk-Like-a-Pirate-Day word substitutions/interjections and Canadian-English ", eh?" decoration.
- New FormatUtf8Literal and FormatUtf8 do not invoke this legacy virtual hook.
- Russian does not receive these English-specific decorations, but English US/Canada behavior can change if any consumer uses the new path outside a Russian-only Modern gate.
- Verify language gates at the consumer; project RU focus does not prove every call is RU-only.

### 7.3 Hashing and lookup

- Legacy lookup hashes configured legacy-codepage source bytes with the established signed-byte recurrence. The typed UTF-8 formatter must preserve the CP1251/CP1252 lookup-key contract.
- FormatUtf8Literal has stricter literal constraints and is not interchangeable with token-aware FormatUtf8 for strings containing @ or non-ASCII source text. Confirm hashing semantics before choosing the API.
- Dynamic __VAR values contribute to lookup-key semantics; preserve token order, list index, linked variables and placeholder expansion order.
- Empty translation, missing translation, invalid token, invalid index and invalid encoding are distinct states.

### 7.4 Markup, control bytes and wrapping

- Preserve <A>, <B>, <LB> and other pad glyph tags verbatim; renderer-owned markup, not @ tokens.
- Preserve 0x01 currency markers, explicit newlines, leading spaces, quotes and apostrophes.
- Long narrative lines are wrapped after formatting. Verify UTF-8 byte length is not mistaken for code-point/glyph count downstream.
- Scan dynamic formats for stray @, malformed/trailing token prefixes, embedded NUL/control bytes and already-expanded placeholder forms.

### 7.5 Legacy-only and shared dependencies

- Save-related formatting and serialization boundaries remain legacy-only unless separately scoped and tested.
- Preserve Matching/frozen preprocessor branches and legacy .STR/STBL behavior.
- Do not change formatter core, String/WideString, resources, fonts, text.ini or save formats in Package 3.
- Global refusal/dialogue strings and helper-supplied formats are cross-file encoding dependencies; trace declaration, producer, lifetime and encoding.

## 8. Recommended implementation grouping

Package 2 is complete (PRs #123, #124). Package 3 implementation is now unblocked. Use this existing read-only inventory as the source of truth; do not repeat the 325-operation audit.

1. **3A — bounded independent labels:** TradeScreen labels and Shipwright labels/prompts. Keep prize-ship dialogue out of this group.
2. **3B — TownMenu town-card composition:** description/options/leave plus recruit, governor, merchant and mutiny notifications. Preserve choice order and branch semantics.
3. **3C — TownLeaders + TownGossip helpers:** nearby-colony lists, villain gossip, upgrade/property variants and caller-owned formatter state.
4. **3D — Tavern narrative state machines:** bartender, villain, quest, daughter and reward chains. Group by dialogue state, not line range.
5. **3E — Governor dialogue:** diplomatic lists, war/treaty, standing/reward, daughter and marriage sequences. Last due to branch density and side effects.

Each group must migrate complete chains, retain Matching fallback, explicitly publish UTF-8 output to the required consumer buffer, and add production-linked parity tests.

## 9. Production-linked test plan

Tests must compile and execute production formatter and consumer code. Source grep or synthetic reimplementations are insufficient.

| ID | Test | Production path / fixture | Required assertion |
|---|---|---|---|
| F3-01 | Legacy/UTF-8 parity | Same input and args through legacy SetText/AppendText and typed UTF-8 path | RU output parity; whitelist documented behavior differences |
| F3-02 | Token-kind contract | Real text.ini, every Package 3 token | Correct typed constructor; wrong kind and out-of-range index fail atomically |
| F3-03 | Name metadata | Production NameRecord and UTF-8 name bridge | CITYNAME/SHIPNAME preserve gender; TOP10/NPCNAME/EVILNAME/PCNAME use fixed male semantics |
| F3-04 | Rank/ship/upgrade mapping | Real rank, ship-type, upgrade and linked property lists | Enum offsets and linked permutations match legacy |
| F3-05 | Placeholder reorder/repeat | Real TSV translations with reordered and repeated placeholders | Correct argument association; repeated placeholders work as designed |
| F3-06 | Dynamic branch matrix | All description/options/leave/shareText/trade/gossip/governor variants | Each branch has valid token signature, argument count, order and bounds |
| F3-07 | Append-chain atomicity | Production chain adapter with TownMenu/Tavern/Governor/TownLeaders examples | Failure publishes neither partial chain nor mixed-encoding result |
| F3-08 | No mixed encoding | CP1251 fragment + UTF-8 fragment negative fixture | Mixed append is prevented/rejected |
| F3-09 | RU and EN behavior | RU TSV, English base and English Canada | RU parity; English hook behavior preserved or explicitly accepted |
| F3-10 | Buffer contract | Production g_strBuffer/g_savedStrBuffer consumers | Exact result published before measure/draw; nested save/restore preserves prior contents |
| F3-11 | Markup/control bytes | Pad tags, 0x01, line breaks, leading spaces and quotes | Byte-preserving markup/control output |
| F3-12 | Wrapping and measurement | Production WordWrap, measure and draw paths | Same line count/width for parity fixtures; visual layout separately reviewed |
| F3-13 | Dynamic globals | Actual initialized refusal/dialogue globals | Correct encoding, valid tokens, fallback and no double-formatting |
| F3-14 | Already-formatted fragments | Tavern remark and other prebuilt fragments | Distinguish raw format, expanded output and plain text; no double expansion |
| F3-15 | Choice parity | Town card, leader dialogs, trade and shipwright choices | Text option order aligns with returned choice indices and disabled masks |
| F3-16 | Intermediate consumption | Chains with WordWrap/ShowMessageBox/ShowLeaderBox between calls | Consumers observe same prefix at same point |
| F3-17 | Failure behavior | Invalid token, missing arg, bad metadata/index, malformed UTF-8 | Atomic failure; fallback at whole-chain boundary |

**Runtime/visual gate:** run the Arch/Linux game with representative town types and dialogue states; capture and review clipping, glyphs, wrapping and option layout. Source inspection and unit tests cannot prove visual correctness. CI must include native CTest, Linux build and localization validation.

## 10. Unresolved questions and confidence

| Question | Status | Confidence |
|---|---|---|
| Are all 325 operations runtime-reachable? | Not established; conditional branches/state machines need runtime coverage. | High that source scan alone cannot prove it |
| Which append sites continue caller-owned formatter state? | TownGossip/TownLeaders helper boundaries need caller tracing. | Medium |
| Are global refusal/dialogue strings UTF-8 or legacy bytes? | Definitions and initialization are outside this seven-file scope. | High that unresolved |
| Is Tavern remark raw format, preformatted output or plain text? | Producer and lifetime require tracing. | Medium |
| Are Governor dynamic formats signature-compatible across branches? | Several local format families; branch matrix needed. | Medium |
| Do any consumers require English pirate-day/Canadian decorations? | Hook known; per-consumer dependency needs runtime checks. | Medium |
| Are all g_strBuffer/g_savedStrBuffer consumers paired correctly? | Must be traced per call before migration. | High |
| Are any sites save/persistence boundaries? | None proven by lexical scan; consumers still need checking. | Medium |
| Can dynamic strings be represented as Utf8Text losslessly? | Depends on producer encoding and token contents. | Low–medium |

**Confidence summary:** High for raw counts, line inventory and token-kind definitions at the pinned baseline; medium for dynamic producer families and lexical append-chain groupings; low/medium for runtime reachability, caller-owned state, actual display parity and global encoding without runtime/cross-file tracing.

## 11. Conclusion

Package 3 contains **325 raw formatter operations**: **200 SetText** and **125 AppendText**. The principal migration risks are complete chain ownership, branch-dependent formats, correct list/name/character typing, dialogue choice semantics, and legacy output-buffer side effects.

This audit implements nothing and does not approve isolated AppendText migration. Package 3 work should begin only after Package 2 integration and after unresolved dynamic producers and caller-owned chains are resolved.

## 12. Formatter Package 3C implementation record — PR #135 (historical branch snapshot)

The implementation follows the accepted 68-operation scope at the current post-PR-#134 base \`db945a6713508994d1a7ddaccb57c8e2bacd58e5\`; the original analytical evidence above remains pinned to its stated historical baselines.

| Production source | Accepted operation count | Chain adapter operations | Legacy replay operations |
|---|---:|---:|---:|
| \`src/town/TownLeaders.cpp\` | 58 | 58 | 58 |
| \`src/town/TownGossip.cpp\` | 10 | 10 | 10 |
| **Total** | **68** | **68** | **68** |

All source calls are retained as independent typed-formatter operations. No fragments are concatenated before translation. \`TownUtf8Chain\` stages each complete chain including the caller's WordWrap boundary; any formatting/conversion/capacity failure falls back to the full legacy SetText/AppendText chain. RNG, mission creation, scene transitions, state mutation and message choices are not part of fallback callbacks.

Production-linked tests are registered in \`linux/tests/CMakeLists.txt\` as \`formatter_package_3c_check\`. The target compiles the actual two production TUs and real formatter/StringTable/UTF-8/name/wrapping sources with real Russian \`text.ini\` and \`strings.tsv\`; only narrow scene, audio, MessageBox, city-query and mission boundaries are stubbed. The real TownScene/PirateCaptainEncounter renderer TUs are excluded. Static catalogue and source-scope checks are separate CTest entries.

The Package 3C implementation did not modify the Russian catalogue, fonts, assets, save/P64X formats, global String/WideString semantics, formatter core design, Tavern, Governor, VisitMerchant or DivideLoot. The separate Package 3D change set is recorded below.

**Historical validation note:** no local \`./build.sh\` or CTest execution was claimed in this implementation record. PR #135 subsequently merged after its required Linux/Arch CI passed; see the current ledger in §14 and `docs/testing-baseline.md`.


## 13. Package 3D implementation record — merged PR #136 (historical branch snapshot)

**Implementation branch at the time:** `feat/formatter-package3d-tavern`.  
**Branch base:** fork main synchronized with upstream after merged PR #135; fork sync merge `ec15e0279dabf8720ac09e6dfc79330aa77548ab`.  
**Audit baseline:** `e5c2cc66c9fa67a8c6df719efb137b207a1d45a5`.

The current implementation migrates all 84 original `VisitTavern` formatter calls (55 `SetText` + 29 `AppendText`); no direct legacy formatter calls remain in `VisitTavern`. Two raw newline appends and the English event suffix use `TavernUtf8Chain::AppendRawLiteral` (typed staging in Modern, raw `strcat` in Matching). All 17 `WordWrap` and seven `WordWrapToThreeLines` sites publish atomically through the adapter.

The implementation adds `TavernUtf8Chain.h`, extends `TownUtf8Chain.h` with vector token arguments and three-line wrapping/reset, adds a static source-scope contract in CTest, and registers the new header in `pirates.vcxproj`. The real Linux game target compiles `Tavern.cpp`.

`DescribeLogEvent`, `DescribeNearbyDeliveryMission` and `CreateRaymondoQuest` use optional formatter sinks: text-only operations participate in fallback while event lookup, delivery ship creation/launch, rumour mutation, quest/RNG/log state remains outside callbacks. `CommentAboutDaughterOrUpgradeOrGoods` retains its original short-circuit multiplicity and independent helper-owned output chain. The 37-category audit matrix is only partially covered by 35 registered production-linked Tavern runtime scenarios plus the supplementary static source contract. See `docs/testing-baseline.md` for category-by-category evidence and gaps; no exhaustive gameplay/RNG/UI/visual parity is claimed.

This is the historical implementation record for PR #136. The PR was subsequently merged after CI #844 passed 110/110 native CTest cases, Linux/Arch build and package build. The 37-category matrix remains partial; no exhaustive gameplay/RNG/UI/visual parity is claimed.


## 14. Historical merged implementation ledger — PR #156 (2026-12-28)

**Verified upstream main / PR #156 merge commit:** `ef193d43b0308e8baaab542df0ec6d007a8ceba5`.  
**PR:** [#156 — Integrate pending UTF-8 formatter migrations](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/156).  
**PR head:** `233500473dec95d93f848f7a6d7e8d6044f604cd`.  
**CI:** [#958](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52232507050) — success.  
**Resources submodule:** `9670b872380232611887a65837e1841314b07fe7`.  
**Historical inventory baseline:** `d25baaae555ede05294f90f3c19cca7d2d2b918a`.

| Group | Total | Migrated | Remaining |
|---|---:|---:|---:|
| 3A | 35 | 35 | 0 |
| 3B | 20 | 20 | 0 |
| 3C | 68 | 68 | 0 |
| 3D | 84 | 84 | 0 |
| 3E Governor | 83 | 28 | 55 |
| 3F Exceptional dialogues | 33 | 33 | 0 |
| Separate residuals | 2 | 2 | 0 |
| **Total** | **325** | **270** | **55** |

**Overall Package 3 migration: 270/325 (83.1%).** The 28 migrated Governor operations are C02/O07–O18 (12), C05/O29–O31 (3), C06/O32–O33 (2), C07/O42–O43 (2), C08/O53–O58 (6), and C09/O60–O62 (3). All 55 remaining operations belong to Governor Package 3E.

| Governor group | Operations | Migrated | Remaining |
|---|---|---:|---:|
| C02 | O07–O18 | 12 | 0 |
| C05 | O29–O31 | 3 | 0 |
| C06 | O32–O33 | 2 | 0 |
| C07 | O42–O43 | 2 | 0 |
| C08 | O53–O58 | 6 | 0 |
| C09 | O60–O62 | 3 | 0 |
| Other Governor operations | All other O-ranges | 0 | 55 |
| **Governor total** | **83** | **28** | **55** |

C10/O64–O68 (suitor duel invitation and choices) and C11/O70–O71 (lost-duel response) are the next bounded implementation candidate. Neither has been implemented or counted as migrated. All 55 remaining operations are in Governor Package 3E.

Package 3F is complete: VisitMerchant 3/3, DivideLoot 20/20, and TradeScreen prize-ship panel 10/10. The separate residuals are also complete: TradeScreen fleet-full warning (1) and Shipwright refusal (1).

### PR #156 and CI #958 evidence

PR #156 was squash-merged at `ef193d43b0308e8baaab542df0ec6d007a8ceba5`. CI #958 ran on PR head `233500473dec95d93f848f7a6d7e8d6044f604cd` and passed all jobs: Python/tool tests, localization tests, Russian catalogue validation, Linux/Arch build, native CTest **186/186**, and Arch package build.

Earlier addenda and immutable source-audit records remain historical. Their earlier totals are retained only as dated snapshots; this section is the current ledger. The 37-category Tavern matrix remains partial, and no exhaustive gameplay/RNG or interactive visual-parity result is claimed.


## 15. Historical pre-merge Governor implementation snapshot — PR #162

**PR:** [#162 — Governor C10/C11 UTF-8 migration](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/162). **State at this historical snapshot:** open and not yet merged; PR #162 was subsequently squash-merged. See §16.  
**Base:** `8b63dd835eea1230d0a736b86328392fbcb0ccf4`.  
**Validated implementation code head:** `9ef8f35ddbbf0b3f20967dbc7fdf0d8959592f36`.  
**CI:** [#52238489718](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52238489718) — Python/tool tests, localization, Russian catalogue validation, Linux/Arch build, native CTest **199/199**, and Arch package build all passed.

| Group | Total | Migrated on PR #162 branch | Remaining |
|---|---:|---:|---:|
| 3A | 35 | 35 | 0 |
| 3B | 20 | 20 | 0 |
| 3C | 68 | 68 | 0 |
| 3D | 84 | 84 | 0 |
| 3E Governor | 83 | 35 | 48 |
| 3F Exceptional dialogues | 33 | 33 | 0 |
| Separate residuals | 2 | 2 | 0 |
| **Total** | **325** | **277** | **48** |

Governor's 35 migrated operations are C02/O07–O18 (12), C05/O29–O31 (3), C06/O32–O33 (2), C07/O42–O43 (2), C08/O53–O58 (6), C09/O60–O62 (3), C10/O64–O68 (5), and C11/O70–O71 (2). The seven newly validated operations use the existing `formatter_package_3e_governor_check` production-linked target. The CI run reports **199/199** native tests, including 54 Package 3E cases. The new tests cover C10 fight/refusal, non-Russian and Pirate-Day legacy paths, complete-chain fallback at first/middle/final fragment points, C11 lost-duel behavior, and its failure fallback points.

At the time of this historical snapshot, 277/325 was the validated PR-branch ledger and upstream `main` was still at 270/325. PR #162 has since been merged, making 277/325 the current upstream-main count; see §16. The accepted read-only 83-operation source census remains unchanged. The broader Tavern 37-category matrix and interactive visual parity remain partial and are not implied by this CI result.


## 16. Historical merged-main ledger — PRs #159–#165 (2026-12-28; superseded by §20)

**Verified upstream `main`:** `53d5bc68fcda1315fe76ee6397f0d6e02f8fd8b1`.  
**Status:** all six PRs #159, #161, #162, #163, #164 and #165 are squash-merged. The historical census and source inventory in §§1–11 are unchanged.

### Package 3 current operation ledger

| Scope | Original | Migrated | Remaining |
|---|---:|---:|---:|
| 3A — TradeScreen + Shipwright | 35 | 35 | 0 |
| 3B — TownMenu::VisitTown | 20 | 20 | 0 |
| 3C — TownLeaders + TownGossip | 68 | 68 | 0 |
| 3D — Tavern | 84 | 84 | 0 |
| 3E — Governor | 83 | 35 | 48 |
| 3F — VisitMerchant + DivideLoot + prize-ship panel | 33 | 33 | 0 |
| Separate residuals | 2 | 2 | 0 |
| **Total** | **325** | **277** | **48** |

The 35 migrated Governor operations are C02/O07–O18 (12), C05/O29–O31 (3), C06/O32–O33 (2), C07/O42–O43 (2), C08/O53–O58 (6), C09/O60–O62 (3), C10/O64–O68 (5), and C11/O70–O71 (2). The 48 remaining operations are all in Governor Package 3E.

### Additional consumer migrations outside this census

The following are separate from the historical 325-operation Package 3 denominator:

| PR | Consumer | Operations migrated | Merge commit |
|---|---|---:|---|
| #163 | TreasureMaps | 5 | `abf9e273c3cca352239d3dc37531ceedeb74019b` |
| #164 | MapFeatures | 22 | `a7eb22f8b7518092da14a0beea2e92cfec5b0d94` |
| #165 | EventLog::FormatLogbookEntry | 75 (1 SetText + 74 AppendText) | `53d5bc68fcda1315fe76ee6397f0d6e02f8fd8b1` |
| **Total** | | **102** | |

### Merged PR and CI evidence

| PR | Scope | Squash merge commit | Individual CI |
|---|---|---|---|
| [#159](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/159) | TextFileStream short-read / malformed UTF-16 tests | `c6b5f213458b0ef86dc740e421125342c5d0559a` | [#52236344227](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52236344227) — passed |
| [#161](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/161) | StringTable TSV/hash parser edge tests | `3951a5f91db2c20ff3b2aa6cc1d27090c98b545d` | [#52237543898](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52237543898) — passed |
| [#162](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/162) | Governor C10/C11, 7 operations | `7adafef3c7e5f907a5f9a0537c59b2bc0a0d7bf1` | [#52240695102](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52240695102) — passed |
| [#163](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/163) | TreasureMaps, 5 operations outside Package 3 | `abf9e273c3cca352239d3dc37531ceedeb74019b` | [#52240370296](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52240370296) — passed |
| [#164](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/164) | MapFeatures, 22 operations outside Package 3 | `a7eb22f8b7518092da14a0beea2e92cfec5b0d94` | [#52240974000](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52240974000) — passed after correcting the TOP10 test fixture |
| [#165](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/165) | EventLog, 75 operations outside Package 3 | `53d5bc68fcda1315fe76ee6397f0d6e02f8fd8b1` | [#52243537557](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52243537557) — passed |

All six PRs were squash-merged. Their changed files were disjoint, and the repository has no remaining open PRs as of this update.

PR #164's initial Python run exposed one TOP10 fixture mismatch. The fixture was corrected to use the complete translated source key, including the `__MALE0` placeholder suffix and following literal text. The final PR workflow [#52240974000](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52240974000) passed. No production behavior change or weakened assertion was used to hide that failure.

### Post-merge integrated CI

The final code tree for this addendum is `53d5bc68fcda1315fe76ee6397f0d6e02f8fd8b1`. The post-merge integrated workflow [#52245308801](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52245308801), attempt 2, completed with conclusion `success`: Python/tool tests, localization tests, Russian-catalogue validation, Linux/Arch build and native CTest **199/199** passed. The Arch package-build step was skipped by its explicit workflow condition because the event was `push` to `main`; it runs for pull requests and manual dispatches. No package artifact is claimed from this push run.

The original 325-operation census remains the Package 3 denominator. The additional 102 operations are real migrations but are not retroactively counted as Package 3 work. Production-linked tests and CI do not establish complete interactive gameplay or visual parity; the Tavern 37-category matrix and in-game visual sign-off remain partial.


### G3E-12 implementation branch — O34/O35

Created from task baseline `22b1c4ed917390c92df62c450a1386627a601ce1` and updated to include upstream `cb563b2c593667aa80db4e2a948ce153990b9ac3`, branch `feat/governor-estate-utf8-o34-o35` migrates the two estate-award formatter operations O34/O35. PR #168 has since squash-merged this G3E-12 work. The current merged-main ledger is **279/325 (85.8%)**, with Governor **37/83 migrated and 46 remaining**. Both source fragments and the Russian dynamic catalogue lookups remain independent. CI workflow [#52251295831](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52251295831) passed on 2026-12-28: 409 Python/tool tests, 89 localization tests, Russian catalogue validation, Linux/Arch build, native CTest 208/208 (including all eight G3E-12 runtime scenarios and its source contract), and Arch package build. The separate Actions artifact-upload step was skipped, not passed.


## 18. Consolidated Governor UTF-8 batch — historical proposal (superseded by §19)

**Integration base:** `b8300f47c85350bba4caa21c10bb1d1294d4ff60` (current main after PR #168).  
**Pending scope:** G3E-14 O37/O38/O39, G3E-15 O40/O41, and O63.  
**Already merged:** G3E-12 O34/O35 is part of PR #168 and current main.

| Ledger | Current merged main | After pending batch, if validated |
|---|---:|---:|
| Governor Package 3E | 37/83 | 43/83 |
| Governor remaining | 46 | 40 |
| Package 3 overall | 279/325 | 285/325 |
| Package 3 percentage | 85.8% | 87.7% |

The three groups are combined because they modify the same Governor implementation and production-linked test target. G3E-14 retains nearest-enemy selection and map-route ordering; G3E-15 retains difficulty-dependent ship production and now propagates failed spawn back to the original `fencingMaster` path; O63 remains independent of C09 and owns its own width-48 second-box publication.

The combined ledger is provisional. Do not count O37–O41 or O63 as migrated until the consolidated PR passes Python/tool, localization/catalogue, Linux/Arch build, native CTest and Arch package-build checks on its final head. No interactive visual parity is inferred from these tests.


## 19. Historical Governor UTF-8 batch — PR #172 (2026-12-28; superseded by §20)

**Merged main:** `c8aff93cd611e8286e4a974a0c1007eb5355bde3`.  
**PR:** [#172](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/172), squash-merged.  
**PR head:** `758fb4ef34d4c3244498df1af594fae2bd9ca4cf`.  
**CI:** [#1061](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52331409739) — success.

The six migrated operations are G3E-14 O37/O38/O39, G3E-15 O40/O41 and O63. The PR-level workflow passed Python/tool tests, localization, Russian catalogue validation, Linux/Arch build, native CTest **230/230**, and Arch package build. Artifact upload was skipped. The native suite includes **85 Package 3E tests**.

| Package 3 ledger | Total | Migrated | Remaining |
|---|---:|---:|---:|
| 3A | 35 | 35 | 0 |
| 3B | 20 | 20 | 0 |
| 3C | 68 | 68 | 0 |
| 3D | 84 | 84 | 0 |
| 3E Governor | 83 | 43 | 40 |
| 3F | 33 | 33 | 0 |
| Separate residuals | 2 | 2 | 0 |
| **Total** | **325** | **285** | **40** |

The 102 TreasureMaps, MapFeatures and EventLog operations remain separate from the 325-operation census. This update does not claim interactive in-game visual or complete gameplay parity.

## 20. Current merged-main ledger — PRs #173 and #174 (2026-12-29)

**Verified upstream `main`:** `bc6d9b1d2948c050d81327002d72e47973e87cbe`.  
**Merged documentation PR:** [#173](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/173), squash commit `bd5c1283362a6e19d0a0b7ab5c265f2ebe42eed5`; documentation-only synchronization after PR #172. CI run `52336525543` passed Python/tool, localization/catalogue, Linux/Arch build, native CTest and package-build jobs.  
**Merged implementation PR:** [#174](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/174), squash commit `bc6d9b1d2948c050d81327002d72e47973e87cbe`; Governor opening and rescued-daughter messages O01–O06.  
**PR #174 CI:** [#1075](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52351573897) — success on final PR head.

### Current Package 3 operation ledger

| Scope | Original | Migrated | Remaining |
|---|---:|---:|---:|
| 3A — TradeScreen + Shipwright | 35 | 35 | 0 |
| 3B — TownMenu::VisitTown | 20 | 20 | 0 |
| 3C — TownLeaders + TownGossip | 68 | 68 | 0 |
| 3D — Tavern | 84 | 84 | 0 |
| 3E — Governor | 83 | 49 | 34 |
| 3F — VisitMerchant + DivideLoot + prize-ship panel | 33 | 33 | 0 |
| Separate residuals | 2 | 2 | 0 |
| **Total** | **325** | **291** | **34** |

Governor's 49 migrated operations are C01/O01–O06 (6), C02/O07–O18 (12), C05/O29–O31 (3), C06/O32–O33 (2), C07/O42–O43 (2), C08/O53–O58 (6), C09/O60–O62 plus independent O63 (4), C10/O64–O68 (5), C11/O70–O71 (2), G3E-12 O34/O35 (2), G3E-14 O37/O38/O39 (3), and G3E-15 O40/O41 (2).

### PR #174 implementation and validation

O01, O05 and O06 use separate complete-message owners with typed RANK and PCNAME arguments. O02–O04 remain distinct source fragments and independent lookups inside atomic C01; LOSTCITY is validated against the four-entry production domain. The Russian/non-Pirate-Day path uses typed UTF-8; other locales and Pirate Day retain the legacy formatter hook path. Fallback callbacks replay text formatting and wrapping only.

The final CI run passed: Python/tool tests **414**, localization tests **89**, Russian catalogue validation, Linux/Arch production build, native CTest **246/246**, and Arch package build. The optional Actions artifact-upload step was skipped. The test harness invokes the real `SpeakToLeader` path, captures the actual Governor message-box consumer, scene/presentation order and gameplay snapshots, and compares success/fallback effects. The earlier formatter-only dispatcher was removed after finding B1; the correction and review close-out are recorded in the PR discussion.

No localization/resource changes, gameplay-rule changes, save/P64X changes, global String/WideString redesign, or interactive visual sign-off are claimed. The 102 TreasureMaps, MapFeatures and EventLog operations remain outside the original 325-operation denominator.

### Next bounded Governor implementation scope

C03/C04, O19–O28 (ten operations), are the next task-scoped candidate. The exact event-selection and buffer invariants are in `docs/formatter-package-3e-governor-audit.md` §§5.2–5.3. Keep `DescribeLogEvent(eventIndex, TavernUtf8Chain*)` as the production description helper; do not duplicate its event-type switch or re-run the event selection during fallback. The production implementation PR must add production-linked cases and a focused event-summary implementation record.


## 21. Current merged-main ledger — PR #176; O36 candidate branch (2026-12-29)

**Verified upstream main:** ebd8bb9767d6d44934faae91ae3205a4ab5ef91b.  
**PR #176:** [Governor C03/C04 O19–O28](https://github.com/knightofflamingsword-beep/pirates-archlinux/pull/176), merged at ebd8bb9767d6d44934faae91ae3205a4ab5ef91b.  
**PR #176 CI:** [workflow #1091](https://github.com/knightofflamingsword-beep/pirates-archlinux/actions/runs/52453433264) — success; native CTest 262/262 and Arch package build passed.

### Current Package 3 operation ledger on merged main

| Scope | Original | Migrated | Remaining |
|---|---:|---:|---:|
| 3A — TradeScreen + Shipwright | 35 | 35 | 0 |
| 3B — TownMenu::VisitTown | 20 | 20 | 0 |
| 3C — TownLeaders + TownGossip | 68 | 68 | 0 |
| 3D — Tavern | 84 | 84 | 0 |
| 3E — Governor | 83 | 59 | 24 |
| 3F — VisitMerchant + DivideLoot + prize-ship panel | 33 | 33 | 0 |
| Separate residuals | 2 | 2 | 0 |
| **Total** | **325** | **301** | **24** |

Governor's 59 migrated operations include the ten C03/C04 operations O19–O28 added by PR #176. The historical 325-operation denominator and accepted audit at e5c2cc66c9fa67a8c6df719efb137b207a1d45a5 are unchanged.

### O36 implementation candidate — separate PR branch

O36, the modern-only allegiance pledge, is implemented on branch feat/governor-o36-allegiance-pledge-utf8 from the exact merged-main baseline above. It is not part of merged main and is not included in the 301/325 merged-main count. If its PR is independently reviewed and merged, the candidate ledger would become 302/325 overall and 60/83 for Governor, with 23 Package 3 operations remaining.

The focused implementation record is formatter-package-3e-governor-pledge.md. No visual or complete interactive gameplay parity is inferred from its production-linked tests.
