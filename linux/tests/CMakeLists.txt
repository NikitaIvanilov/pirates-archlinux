add_executable(pirates_ship_contracts ship_contracts.cpp)
target_include_directories(pirates_ship_contracts PRIVATE ${ROOT}/src)
target_link_libraries(pirates_ship_contracts PRIVATE win_compat)

add_test(NAME binary_contracts.ship_layout COMMAND pirates_ship_contracts)

add_executable(randcheck randcheck.cpp)
target_link_libraries(randcheck PRIVATE win_compat winshim SDL3::SDL3 pthread dl)

# Native winshim checks are part of the default test build when BUILD_TESTING is enabled.
add_executable(pathcheck pathcheck.cpp)
target_link_libraries(pathcheck PRIVATE win_compat winshim SDL3::SDL3 pthread dl)

add_test(NAME winshim.path_and_text COMMAND pathcheck)
add_test(NAME winshim.random COMMAND randcheck)

add_executable(iocheck iocheck.cpp)
target_link_libraries(iocheck PRIVATE win_compat winshim SDL3::SDL3 pthread dl)
add_test(NAME winshim.file_io COMMAND iocheck)

add_executable(synccheck synccheck.cpp)
target_link_libraries(synccheck PRIVATE win_compat winshim SDL3::SDL3 pthread dl)
add_test(NAME winshim.sync_and_time COMMAND synccheck)

add_executable(misccheck misccheck.cpp)
target_link_libraries(misccheck PRIVATE win_compat winshim SDL3::SDL3 pthread dl)
add_test(NAME winshim.misc_shell_com_version_mmio COMMAND misccheck)

# Physical US-layout character translation used by the WASD and Vim custom maps.
add_executable(keycharcheck keycharcheck.cpp)
target_include_directories(keycharcheck PRIVATE ${ROOT}/src)
target_link_libraries(keycharcheck PRIVATE win_compat SDL3::SDL3)
add_test(NAME linux.keycharcheck COMMAND keycharcheck)
set_tests_properties(linux.keycharcheck PROPERTIES LABELS "linux;unit" TIMEOUT 30)

# Microsoft CRT dialect used by the game for config, save and UI text formatting.
add_executable(crtcheck crtcheck.cpp)
target_link_libraries(crtcheck PRIVATE win_compat winshim SDL3::SDL3 pthread dl)
add_test(NAME winshim.microsoft_crt COMMAND crtcheck)
set_tests_properties(winshim.microsoft_crt PROPERTIES LABELS "linux;unit" TIMEOUT 30)

# Production-linked UTF-8 user-text core API.
add_executable(utf8_text_check utf8_text.cpp ${ROOT}/src/core/Utf8.cpp ${ROOT}/src/core/Utf8Text.cpp)
target_include_directories(utf8_text_check PRIVATE ${ROOT}/src)
add_test(NAME core.utf8_text COMMAND utf8_text_check)
set_tests_properties(core.utf8_text PROPERTIES LABELS "linux;unit" TIMEOUT 30)

# String::FormatV must size through the same Microsoft-dialect formatter used to write the bytes.
add_executable(stringformatcheck stringformatcheck.cpp ${ROOT}/src/core/String.cpp)
target_include_directories(stringformatcheck PRIVATE ${ROOT}/src)
target_compile_options(stringformatcheck PRIVATE -ffunction-sections -fdata-sections)
target_link_options(stringformatcheck PRIVATE -Wl,--gc-sections)
target_link_libraries(stringformatcheck PRIVATE win_compat winshim SDL3::SDL3 pthread dl)
add_test(NAME core.string_format COMMAND stringformatcheck)
set_tests_properties(core.string_format PROPERTIES LABELS "linux;unit" TIMEOUT 30)




# Production-linked TownMenu::VisitTown UTF-8 consumer tests. The test target
# compiles the real town-menu consumer, formatter, StringTable, NameRecord
# bridge, UTF-8 text and WordWrap; only engine/render/audio/world boundaries
# are routed through the narrowly scoped test hooks.
add_executable(townmenu_visit_utf8_check
  townmenu_visit_utf8.cpp
  townmenu_visit_stubs.cpp
  utf8_name_lifecycle_stubs.cpp
  ${ROOT}/src/town/TownMenu.cpp
  ${ROOT}/src/core/String.cpp
  ${ROOT}/src/core/Utf8.cpp
  ${ROOT}/src/core/Utf8Text.cpp
  ${ROOT}/src/core/Utf8FormatName.cpp
  ${ROOT}/src/core/TextFormat.cpp
  ${ROOT}/src/core/StringTable.cpp
  ${ROOT}/src/core/IniFile.cpp
  ${ROOT}/src/core/TextFile.cpp
  ${ROOT}/src/core/TextWrap.cpp)
target_include_directories(townmenu_visit_utf8_check PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(townmenu_visit_utf8_check PRIVATE
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_TOWNMENU_VISIT_TESTING PIRATES_DIVIDE_LOOT_TESTING
  PIRATES_TOWNMENU_REAL_FORMATTER PIRATES_TOWNMENU_REAL_WORDWRAP
  PIRATES_TEST_SOURCE_DIR="${ROOT}")
target_compile_options(townmenu_visit_utf8_check PRIVATE
  -ffunction-sections -fdata-sections -fno-rtti -fexceptions
  -Wno-everything -Werror=non-pod-varargs)
target_link_options(townmenu_visit_utf8_check PRIVATE -Wl,--gc-sections)
target_link_libraries(townmenu_visit_utf8_check PRIVATE
  win_compat winshim SDL3::SDL3 pthread dl)

foreach(case_name IN ITEMS
    town_types
    wealth_variants
    pirate_haven
    choice_remapping
    divide_masks
    leave_text
    recruit_notification
    governor_notification
    merchant_notification
    mutiny_singular
    mutiny_multiple
    notification_failure_fallback
    real_russian_catalogue
    non_russian_legacy_path
    at_sea_side_effects
    divide_loot_production_morale_fix_enabled
    divide_loot_production_morale_fix_disabled
    divide_loot_production_new_voyage_rng)
  add_test(NAME game.formatter_package_3b.visit_town.${case_name}
    COMMAND townmenu_visit_utf8_check ${case_name})
  set_tests_properties(game.formatter_package_3b.visit_town.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;game"
    TIMEOUT 60)
endforeach()

foreach(case_name IN ITEMS
    merchant_refusal_russian_literals
    merchant_refusal_utf8_failure
    merchant_refusal_copy_failure
    merchant_refusal_non_russian
    merchant_refusal_pirate_day
    merchant_refusal_wrapped_boundary)
  add_test(NAME game.formatter_package_3f.visit_merchant.${case_name}
    COMMAND townmenu_visit_utf8_check ${case_name})
  set_tests_properties(game.formatter_package_3f.visit_merchant.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3f;merchant;production"
    TIMEOUT 60)
endforeach()


# Compile the production VisitTown translation unit without PIRATES_MODERN.
# The test wrapper supplies Miles 6 type aliases for the legacy header branch; the
# production audio header remains untouched by this VisitTown PR.
add_library(townmenu_visit_legacy_compile OBJECT townmenu_visit_legacy_compile.cpp)
target_include_directories(townmenu_visit_legacy_compile PRIVATE
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(townmenu_visit_legacy_compile PRIVATE PIRATES_BUGFIX)
target_compile_options(townmenu_visit_legacy_compile PRIVATE
  -fno-rtti -fexceptions -Wno-everything -Werror=non-pod-varargs)
target_link_libraries(townmenu_visit_legacy_compile PRIVATE win_compat)


# Strict UTF-8 parsing and Unicode-aware Pedia title helpers.
add_executable(pedia_utf8_check pedia_utf8.cpp ${ROOT}/src/core/Utf8.cpp ${ROOT}/src/core/Utf8Text.cpp)
target_include_directories(pedia_utf8_check PRIVATE ${ROOT}/src)
add_test(NAME pedia.utf8_text COMMAND pedia_utf8_check)
set_tests_properties(pedia.utf8_text PROPERTIES LABELS "linux;unit" TIMEOUT 30)


# Bounded, failure-atomic UTF-8 C-buffer adapters used by formatter consumers.
add_executable(utf8_format_buffer_check utf8_format_buffer.cpp
  ${ROOT}/src/core/Utf8.cpp ${ROOT}/src/core/Utf8Text.cpp)
target_include_directories(utf8_format_buffer_check PRIVATE ${ROOT}/src)
target_compile_definitions(utf8_format_buffer_check PRIVATE PIRATES_MODERN)
add_test(NAME core.utf8_format_buffer COMMAND utf8_format_buffer_check)
set_tests_properties(core.utf8_format_buffer PROPERTIES LABELS "linux;unit" TIMEOUT 30)

find_package(Python3 COMPONENTS Interpreter REQUIRED)

# Source contract for the narrowly scoped VisitMerchant refusal migration.
add_test(NAME game.formatter_package_3f.visit_merchant.source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3f_merchant_refusal.py)
set_tests_properties(game.formatter_package_3f.visit_merchant.source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3f;merchant;source"
  TIMEOUT 30)

# Production-linked typed UTF-8 token formatter regression test.
add_test(NAME core.textformatter_utf8_tokens
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_textformatter_utf8_tokens.py)
set_tests_properties(core.textformatter_utf8_tokens PROPERTIES
  LABELS "linux;unit" TIMEOUT 240)


# Production-linked UTF-8 name lifecycle tests. Each case is a separate process,
# so production globals and the static UTF-8 store start from a clean state.
add_executable(utf8_name_lifecycle_check
  utf8_name_lifecycle.cpp
  utf8_name_lifecycle_support.cpp
  utf8_name_lifecycle_stubs.cpp
  ${ROOT}/src/core/String.cpp
  ${ROOT}/src/core/Utf8.cpp
  ${ROOT}/src/core/Utf8Text.cpp
  ${ROOT}/src/core/Utf8NamesCodec.cpp
  ${ROOT}/src/game/Utf8NamesStore.cpp
  ${ROOT}/src/game/Utf8Names.cpp
  ${ROOT}/src/game/P64XSaveExtension.cpp
  ${ROOT}/src/game/GameState.cpp
  ${ROOT}/src/game/NameTables.cpp
  ${ROOT}/src/game/SaveGame.cpp
  ${ROOT}/src/game/ShipSpawn.cpp
  ${ROOT}/src/game/CityEconomy.cpp
  ${ROOT}/src/sailing/ShipNavigation.cpp)
target_include_directories(utf8_name_lifecycle_check PRIVATE
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(utf8_name_lifecycle_check PRIVATE PIRATES_MODERN PIRATES_BUGFIX)
target_compile_options(utf8_name_lifecycle_check PRIVATE
  -ffunction-sections -fdata-sections -fno-rtti -fexceptions
  -Wno-everything -Werror=non-pod-varargs)
target_link_options(utf8_name_lifecycle_check PRIVATE -Wl,--gc-sections)
target_link_libraries(utf8_name_lifecycle_check PRIVATE win_compat winshim SDL3::SDL3 pthread dl)

foreach(case_name IN ITEMS
    quick_start
    signup_reconciliation
    fleet_capture_remove
    flagship_promotion
    save_load_roundtrip
    failed_save_preparation
    failed_reset
    r4_collision_remove
    r4_collision_flagship)
  add_test(NAME game.utf8_name_lifecycle.${case_name}
    COMMAND utf8_name_lifecycle_check ${case_name})
  set_tests_properties(game.utf8_name_lifecycle.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;save"
    TIMEOUT 60)
endforeach()

# Production-linked UTF-8 migration coverage for the six IntroScene narrative captions.
add_test(NAME game.formatter_package_4a.intro_caption_formatter
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_intro_scene_formatter.py)
set_tests_properties(game.formatter_package_4a.intro_caption_formatter PROPERTIES
  LABELS "linux;unit;utf8;formatter"
  TIMEOUT 240)


# Production-linked TradeScreen / Shipwright UTF-8 formatter consumer tests.
# The consumer .cpp files and formatter/text stack are real production sources; only
# input, drawing, sound and asset boundaries are supplied by the headless fixture.
add_executable(formatter_package_3a_check
  formatter_package_3a.cpp
  formatter_package_3a_test_support.cpp
  utf8_name_lifecycle_support.cpp
  utf8_name_lifecycle_stubs.cpp
  ${ROOT}/src/town/TradeScreen.cpp
  ${ROOT}/src/town/Shipwright.cpp
  ${ROOT}/src/core/FileStream.cpp
  ${ROOT}/src/core/IniFile.cpp
  ${ROOT}/src/core/TextFile.cpp
  ${ROOT}/src/core/String.cpp
  ${ROOT}/src/core/Utf8.cpp
  ${ROOT}/src/core/Utf8Text.cpp
  ${ROOT}/src/core/TextFormat.cpp
  ${ROOT}/src/core/StringTable.cpp
  ${ROOT}/src/core/Utf8FormatName.cpp
  ${ROOT}/src/core/TextWrap.cpp
  ${ROOT}/src/game/GameState.cpp
  ${ROOT}/src/game/CrewAllocation.cpp)
target_include_directories(formatter_package_3a_check PRIVATE
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(formatter_package_3a_check PRIVATE
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_FORMATTER_PACKAGE_3A_TEST
  PIRATES_TRADE_SCREEN_PRIZE_PANEL_TESTING PIRATES_LEGACY_CODEPAGE=1251
  PIRATES_PACKAGE3A_RU_TEXT_INI=\"${ROOT}/localization/ru/text.ini\"
  PIRATES_PACKAGE3A_RU_STRINGS_TSV=\"${ROOT}/localization/ru/strings.tsv\")
target_compile_options(formatter_package_3a_check PRIVATE
  -ffunction-sections -fdata-sections -fno-rtti -fexceptions
  -Wno-everything -Werror=non-pod-varargs)
target_link_options(formatter_package_3a_check PRIVATE -Wl,--gc-sections)
target_link_libraries(formatter_package_3a_check PRIVATE
  win_compat winshim SDL3::SDL3 pthread dl)

foreach(case_name IN ITEMS
    trade_merchant_draw
    trade_loot_draw
    trade_fleet_full_warning_russian
    trade_fleet_full_warning_nonfull
    trade_fleet_full_warning_prize_offered
    trade_fleet_full_warning_merchant
    trade_fleet_full_warning_non_russian
    trade_fleet_full_warning_pirate_day
    trade_prize_panel_crew_sufficient
    trade_prize_panel_crew_shortfall
    trade_prize_panel_damage_and_upgrades
    trade_prize_panel_with_upgrades
    trade_prize_panel_whole_chain_fallback
    trade_prize_panel_pirate_day_legacy
    trade_prize_panel_warning_requires_keep
    trade_prize_panel_no_prize_gate
    trade_tooltips
    shipwright_standard
    shipwright_owned_upgrade
    shipwright_unaffordable_cost
    shipwright_unaffordable_atomic
    shipwright_sale_both
    shipwright_sale_cargo_only
    shipwright_sale_crew_only
    shipwright_numeric_legacy_fallback
    shipwright_sale_legacy_fallback
    name_metadata
    utf8_wrap_truncate
    legacy_behavior)
  add_test(NAME game.formatter_package_3a.${case_name}
    COMMAND formatter_package_3a_check ${case_name})
  set_tests_properties(game.formatter_package_3a.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3a"
    TIMEOUT 60)
endforeach()


# Production-linked UTF-8 formatter coverage for the real TownLeaders,
# TownGossip, and Governor translation units. Scene/render TUs stay outside:
# only the narrow Package 3C scene, MessageBox, audio and mission seams are stubbed.
add_executable(formatter_package_3c_check
  formatter_package_3c.cpp
  formatter_package_3c_test_support.cpp
  formatter_package_3a_test_support.cpp
  utf8_name_lifecycle_support.cpp
  utf8_name_lifecycle_stubs.cpp
  ${ROOT}/src/town/TownLeaders.cpp
  ${ROOT}/src/town/TownGossip.cpp
  ${ROOT}/src/town/Governor.cpp
  ${ROOT}/src/core/FileStream.cpp
  ${ROOT}/src/core/IniFile.cpp
  ${ROOT}/src/core/TextFile.cpp
  ${ROOT}/src/core/String.cpp
  ${ROOT}/src/core/Utf8.cpp
  ${ROOT}/src/core/Utf8Text.cpp
  ${ROOT}/src/core/TextFormat.cpp
  ${ROOT}/src/core/StringTable.cpp
  ${ROOT}/src/core/Utf8FormatName.cpp
  ${ROOT}/src/core/TextWrap.cpp
  ${ROOT}/src/game/GameState.cpp
  ${ROOT}/src/game/CrewAllocation.cpp)
target_include_directories(formatter_package_3c_check PRIVATE
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(formatter_package_3c_check PRIVATE
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_FORMATTER_PACKAGE_3A_TEST
  PIRATES_FORMATTER_PACKAGE_3C_TEST PIRATES_GOVERNOR_LETTER_TESTING PIRATES_LEGACY_CODEPAGE=1251
  PIRATES_PACKAGE3A_RU_TEXT_INI=\"${ROOT}/localization/ru/text.ini\"
  PIRATES_PACKAGE3A_RU_STRINGS_TSV=\"${ROOT}/localization/ru/strings.tsv\")
target_compile_options(formatter_package_3c_check PRIVATE
  -ffunction-sections -fdata-sections -fno-rtti -fexceptions
  -Wno-everything -Werror=non-pod-varargs)
target_link_options(formatter_package_3c_check PRIVATE -Wl,--gc-sections -Wl,--wrap=PiratesRand)
target_link_libraries(formatter_package_3c_check PRIVATE
  win_compat winshim SDL3::SDL3 pthread dl)

foreach(case_name IN ITEMS
    typed_catalogue_keys
    chain_whole_fallback
    gossip_villain_a
    gossip_villain_b
    gossip_no_match_buffer
    gossip_goods_prices
    gossip_upgrade_set_append
    gossip_daughter_branches
    L1_indian_no_help
    L2_indian_no_risk
    L3_indian_cruel
    L4_pirate_hunter_refusal
    L5_haven_plunder_refusal
    L6_active_pirate_captain_control
    L7_abbot_no_help
    pirate_captain_cooldown
    mayor_governor_delivery
    abbot_amnesty)
  add_test(NAME game.formatter_package_3c.${case_name}
    COMMAND formatter_package_3c_check ${case_name})
  set_tests_properties(game.formatter_package_3c.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3c"
    TIMEOUT 60)
endforeach()

# Package 3E-A: run the real Governor.cpp Letter of Marque chain with the
# production UTF-8 formatter and the repository's Russian localization files.
foreach(case_name IN ITEMS
    governor_letter_negative_favor
    governor_letter_positive_favor
    governor_letter_zero_cost
    governor_letter_cost_clamp
    governor_letter_whole_legacy_fallback
    governor_letter_non_russian_legacy_path)
  add_test(NAME game.formatter_package_3e.${case_name}
    COMMAND formatter_package_3c_check ${case_name})
  set_tests_properties(game.formatter_package_3e.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3c.catalogue_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3c_catalogue.py)
set_tests_properties(game.formatter_package_3c.catalogue_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3c;catalogue"
  TIMEOUT 60)

add_test(NAME game.formatter_package_3c.source_scope_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3c_source_contract.py)
set_tests_properties(game.formatter_package_3c.source_scope_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3c;catalogue"
  TIMEOUT 60)

# Static scope guard for the Tavern migration. The native integration target below
# compiles and executes real Tavern.cpp with real formatter/RU resources and narrow
# headless seams. Thirty-six focused scenarios cover the typed chains, delivery paths,
# scene leave, hostile-haven refusal, intro variants, bartender remarks/refusal, villain outcomes,
# traveler offers, all barmaid rumour types, recruit bands and villain travel cases. The broader
# 37-category audit matrix remains partial; focused cases do not establish exhaustive gameplay/RNG or visual parity.
add_test(NAME game.formatter_package_3d.source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3d_source_contract.py)
set_tests_properties(game.formatter_package_3d.source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3d;source"
  TIMEOUT 30)

# Production-linked helper/chain checks for the Tavern migration. This target
# exercises the real TavernUtf8Chain, TextFormatter, WordWrap, EventLog and
# delivery-mission producer with loose RU resources and only narrow headless seams.
add_executable(formatter_package_3d_chain_check
  formatter_package_3d_chain_check.cpp
  formatter_package_3d_chain_test_support.cpp
  formatter_package_3d_scene_test_support.cpp
  formatter_package_3a_test_support.cpp
  utf8_name_lifecycle_support.cpp
  utf8_name_lifecycle_stubs.cpp
  ${ROOT}/src/town/Tavern.cpp
  ${ROOT}/src/game/EventLog.cpp
  ${ROOT}/src/quest/Missions.cpp
  ${ROOT}/src/core/FileStream.cpp
  ${ROOT}/src/core/IniFile.cpp
  ${ROOT}/src/core/TextFile.cpp
  ${ROOT}/src/core/String.cpp
  ${ROOT}/src/core/Utf8.cpp
  ${ROOT}/src/core/Utf8Text.cpp
  ${ROOT}/src/core/TextFormat.cpp
  ${ROOT}/src/core/StringTable.cpp
  ${ROOT}/src/core/Utf8FormatName.cpp
  ${ROOT}/src/core/Utf8NamesCodec.cpp
  ${ROOT}/src/core/TextWrap.cpp
  ${ROOT}/src/game/Utf8NamesStore.cpp
  ${ROOT}/src/game/Utf8Names.cpp)
target_include_directories(formatter_package_3d_chain_check PRIVATE
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(formatter_package_3d_chain_check PRIVATE
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_FORMATTER_PACKAGE_3A_TEST
  PIRATES_TAVERN_UTF8_TEST PIRATES_LEGACY_CODEPAGE=1251
  PIRATES_PACKAGE3A_RU_TEXT_INI=\"${ROOT}/localization/ru/text.ini\"
  PIRATES_PACKAGE3A_RU_STRINGS_TSV=\"${ROOT}/localization/ru/strings.tsv\")
target_compile_options(formatter_package_3d_chain_check PRIVATE
  -ffunction-sections -fdata-sections -fno-rtti -fexceptions
  -Wno-everything -Werror=non-pod-varargs)
target_link_options(formatter_package_3d_chain_check PRIVATE -Wl,--gc-sections)
target_link_libraries(formatter_package_3d_chain_check PRIVATE
  win_compat winshim SDL3::SDL3 pthread dl)

foreach(case_name IN ITEMS
    typed_names_and_raw_separators
    event_log_sink
    delivery_mission_sink
    delivery_type_matrix
    raw_token_like_literal
    three_line_wrap_publication
    delivery_side_effects_not_replayed
    legacy_language_replay
    visit_tavern_leave
    hostile_pirate_haven_refusal
    visit_tavern_intro_matrix
    bartender_city_remark_matrix
    bartender_annoying_captain_refusal
    bartender_gossip_helper_short_circuit_matrix
    barmaid_guard_apology
    villain_duel_daughter_rescue
    villain_duel_prison_loss
    barmaid_guard_challenge_win_loss
    traveler_map_offer_matrix
    traveler_map_insufficient_gold
    traveler_item_offer_matrix
    traveler_news_offer_matrix
    traveler_family_offer_decline
    traveler_family_offer_accept
    traveler_family_active_quest_suppresses_offer
    barmaid_promotion_and_empty_rumour_retry
    barmaid_rumour_specialist
    barmaid_rumour_notoriety
    barmaid_rumour_treasure_fleet
    barmaid_rumour_top_pirate
    barmaid_rumour_bounty
    barmaid_rumour_quiet
    barmaid_rumour_rich_ship
    recruit_offer_matrix
    bartender_villain_name_matrix
    bartender_villain_travel_matrix)
  add_test(NAME game.formatter_package_3d.chain.${case_name}
    COMMAND formatter_package_3d_chain_check ${case_name})
  set_tests_properties(game.formatter_package_3d.chain.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3d;production"
    TIMEOUT 60)
endforeach()



# Focused production-linked coverage for Governor promotion chain C06 (O32-O33).
# The real Governor promotion owner is linked; unrelated Governor dialogue paths are discarded
# by section GC while the formatter, StringTable, EventLog and wrapping remain production code.
add_executable(formatter_package_3e_governor_check
  formatter_package_3e_governor.cpp
  formatter_package_3a_test_support.cpp
  utf8_name_lifecycle_support.cpp
  utf8_name_lifecycle_stubs.cpp
  ${ROOT}/src/town/Governor.cpp
  ${ROOT}/src/quest/DeliveryMissions.cpp
  ${ROOT}/src/quest/Missions.cpp
  ${ROOT}/src/core/FileStream.cpp
  ${ROOT}/src/core/IniFile.cpp
  ${ROOT}/src/core/TextFile.cpp
  ${ROOT}/src/core/String.cpp
  ${ROOT}/src/core/Utf8.cpp
  ${ROOT}/src/core/Utf8Text.cpp
  ${ROOT}/src/core/TextFormat.cpp
  ${ROOT}/src/core/StringTable.cpp
  ${ROOT}/src/core/Utf8FormatName.cpp
  ${ROOT}/src/core/TextWrap.cpp
  ${ROOT}/src/game/EventLog.cpp
  ${ROOT}/src/game/ShipSpawn.cpp
  ${ROOT}/src/game/CityEconomy.cpp
  ${ROOT}/src/sailing/ShipNavigation.cpp)
target_include_directories(formatter_package_3e_governor_check PRIVATE
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(formatter_package_3e_governor_check PRIVATE
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_FORMATTER_PACKAGE_3A_TEST
  PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING PIRATES_TAVERN_UTF8_TEST
  PIRATES_LEGACY_CODEPAGE=1251
  PIRATES_PACKAGE3A_RU_TEXT_INI=\"${ROOT}/localization/ru/text.ini\"
  PIRATES_PACKAGE3A_RU_STRINGS_TSV=\"${ROOT}/localization/ru/strings.tsv\")
target_compile_options(formatter_package_3e_governor_check PRIVATE
  -ffunction-sections -fdata-sections -fno-rtti -fexceptions
  -Wno-everything -Werror=non-pod-varargs)
target_link_options(formatter_package_3e_governor_check PRIVATE -Wl,--gc-sections)
target_link_libraries(formatter_package_3e_governor_check PRIVATE
  win_compat winshim SDL3::SDL3 pthread dl)

foreach(case_name IN ITEMS
    russian_raw_chain
    russian_chain_output
    typed_token_domains
    first_fragment_fallback
    second_fragment_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor"
    TIMEOUT 60)
endforeach()

foreach(case_name IN ITEMS
    c07_russian_output
    c07_non_russian_legacy
    c07_pirate_day_legacy
    c07_first_fragment_fallback
    c07_second_fragment_fallback
    c07_condition_and_choice)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor"
    TIMEOUT 60)
endforeach()

foreach(case_name IN ITEMS
    c08_inventory_0
    c08_inventory_1
    c08_inventory_2
    c08_keep_choice
    c08_non_russian_legacy
    c08_pirate_day_legacy
    c08_first_fragment_fallback
    c08_late_fragment_fallback
    c08_copy_capacity_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_promotion.py)
set_tests_properties(game.formatter_package_3e.governor.source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor"
  TIMEOUT 60)

add_test(NAME game.formatter_package_3e.governor.c07_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_fencing.py)
set_tests_properties(game.formatter_package_3e.governor.c07_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor"
  TIMEOUT 60)

foreach(case_name IN ITEMS
    o59_russian_gift_reply
    o59_non_russian_legacy
    o59_pirate_day_legacy
    o59_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.o59_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_o59.py)
set_tests_properties(game.formatter_package_3e.governor.o59_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source"
  TIMEOUT 30)

# G3E O72/O73: production-linked proposal prompt and accepted-reply scenarios.
foreach(case_name IN ITEMS
    g3e_o72_o73_russian_ask
    g3e_o72_o73_decline
    g3e_o72_o73_non_russian_legacy
    g3e_o72_o73_pirate_day_legacy
    g3e_o72_fallback
    g3e_o73_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.o72_o73_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_proposal.py)
set_tests_properties(game.formatter_package_3e.governor.o72_o73_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source"
  TIMEOUT 30)

foreach(case_name IN ITEMS
    o74_russian_wedding_pronouncement
    o74_non_russian_legacy
    o74_pirate_day_legacy
    o74_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.o74_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_o74.py)
set_tests_properties(game.formatter_package_3e.governor.o74_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source"
  TIMEOUT 30)


add_test(NAME game.formatter_package_3e.governor.c08_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_c08.py)
set_tests_properties(game.formatter_package_3e.governor.c08_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor"
  TIMEOUT 60)

foreach(case_name IN ITEMS
    c02_diplomacy_parity
    c02_atomic_fallback
    c02_english_run_on
    c02_capacity_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.c02_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_c02.py)
set_tests_properties(game.formatter_package_3e.governor.c02_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor"
  TIMEOUT 60)



foreach(case_name IN ITEMS
    c09_russian_output
    c09_non_russian_legacy
    c09_pirate_day_legacy
    c09_first_fragment_fallback
    c09_middle_fragment_fallback
    c09_last_fragment_fallback
    c09_o63_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.c09_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_c09.py)
set_tests_properties(game.formatter_package_3e.governor.c09_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor"
  TIMEOUT 60)

foreach(case_name IN ITEMS
    c10_russian_fight_choice
    c10_russian_refusal_choice
    c10_non_russian_legacy
    c10_pirate_day_legacy
    c10_first_fragment_fallback
    c10_middle_fragment_fallback
    c10_last_fragment_fallback
    c11_russian_loss
    c11_non_russian_legacy
    c11_pirate_day_legacy
    c11_first_fragment_fallback
    c11_last_fragment_fallback
    o69_russian_label
    o69_non_russian_legacy
    o69_pirate_day_legacy
    o69_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.c10_c11_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_c10_c11.py)
set_tests_properties(game.formatter_package_3e.governor.c10_c11_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source"
  TIMEOUT 60)

foreach(case_name IN ITEMS
    c12_o34_first_grant
    c12_o35_estate_increase
    c12_non_positive_standing
    c12_non_russian_legacy
    c12_pirate_day_legacy
    c12_atomic_fallback
    c12_reset_favor_enabled
    c12_reset_favor_disabled)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.c12_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_estate.py)
set_tests_properties(game.formatter_package_3e.governor.c12_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source"
  TIMEOUT 60)

# G3E-14: real Governor formatter, NameRecord bridge, and route consumer boundary.
foreach(case_name IN ITEMS
    g3e14_russian_short_29
    g3e14_russian_long_30
    g3e14_no_enemy
    g3e14_equal_distance_tie
    g3e14_port_flags
    g3e14_rank_map_reach_gates
    g3e14_non_russian_legacy
    g3e14_pirate_day_legacy
    g3e14_short_notice_fallback
    g3e14_long_notice_fallback
    g3e14_route_label_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production;g3e14"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.g3e14_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_g3e14.py)
set_tests_properties(game.formatter_package_3e.governor.g3e14_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source"
  TIMEOUT 60)

# G3E-15: production-linked O40/O41 blocker notices. ShipSpawn.cpp, UTF-8
# formatter, names, string table and WordWrap stay real; only engine boundaries are stubbed.
foreach(case_name IN ITEMS
    g3e15_russian_text
    g3e15_difficulty_boundaries
    g3e15_trader_class_coverage
    g3e15_spawn_failure
    g3e15_non_russian_legacy
    g3e15_pirate_day_legacy
    g3e15_o40_fallback_parity
    g3e15_o41_fallback_parity)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.g3e15_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_g3e15.py)
set_tests_properties(game.formatter_package_3e.governor.g3e15_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source"
  TIMEOUT 60)


# G3E Task 3: production-linked O77-O82 diplomatic mission text chains.
# The production Governor formatter helper, typed NameRecord bridge, Russian
# catalogue and WordWrap remain real; failure points cover both alternatives.
foreach(case_name IN ITEMS
    g3e_o77_o82_c12_russian
    g3e_o77_o82_c13_russian
    g3e_o77_o82_c12_non_russian_legacy
    g3e_o77_o82_c13_non_russian_legacy
    g3e_o77_o82_c12_pirate_day_legacy
    g3e_o77_o82_c13_pirate_day_legacy
    g3e_o77_o82_c12_first_fallback
    g3e_o77_o82_c12_middle_fallback
    g3e_o77_o82_c12_arrival_fallback
    g3e_o77_o82_c12_choices_fallback
    g3e_o77_o82_c13_first_fallback
    g3e_o77_o82_c13_middle_fallback
    g3e_o77_o82_c13_arrival_fallback
    g3e_o77_o82_c13_choices_fallback)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.g3e_o77_o82_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_o77_o82.py)
set_tests_properties(game.formatter_package_3e.governor.g3e_o77_o82_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source"
  TIMEOUT 60)


# G3E-Opening: production-linked O01-O06 coverage. The existing Governor target
# executes the real opening helpers, formatter/StringTable, WordWrap and the
# ShowGovernorBox consumer seam; Python source contract protects branch ordering.
foreach(case_name IN ITEMS
    g3e_open_o01_russian
    g3e_open_c01_russian
    g3e_open_c01_below_limit
    g3e_open_c01_at_limit
    g3e_open_o05_marital_guard
    g3e_open_o06_russian
    g3e_open_o01_fallback
    g3e_open_c01_first_fallback
    g3e_open_c01_middle_fallback
    g3e_open_c01_last_fallback
    g3e_open_o05_fallback
    g3e_open_o06_fallback
    g3e_open_non_russian_legacy
    g3e_open_pirate_day_legacy
    g3e_open_no_duplicate_effects
    g3e_summary_selection
    g3e_c03_run_on_window
    g3e_c03_rank_branches
    g3e_c03_standing_rank_boundaries
    g3e_c03_russian_eventlog_fixed_descriptions
    g3e_c03_empty_and_c04_gate
    g3e_c04_leadin_variants
    g3e_c04_duplicate_warning
    g3e_c03_first_fallback
    g3e_c03_middle_fallback
    g3e_c03_last_fallback
    g3e_c04_first_fallback
    g3e_c04_middle_fallback
    g3e_c04_last_fallback
    g3e_summary_russian_and_legacy
    g3e_o36_russian_accept
    g3e_o36_russian_decline
    g3e_o36_non_russian_legacy
    g3e_o36_pirate_day_legacy
    g3e_o36_feature_disabled
    g3e_o36_current_allegiance_ineligible
    g3e_o36_no_rank_ineligible
    g3e_o36_higher_rank_ineligible
    g3e_o36_higher_favor_ineligible
    g3e_o36_whole_message_fallback
    g3e_o36_equality_boundary)
  add_test(NAME game.formatter_package_3e.governor.${case_name}
    COMMAND formatter_package_3e_governor_check ${case_name})
  set_tests_properties(game.formatter_package_3e.governor.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3e;governor;production;g3e-opening"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3e.governor.g3e_open_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_opening.py)
set_tests_properties(game.formatter_package_3e.governor.g3e_open_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source;g3e-opening"
  TIMEOUT 30)

add_test(NAME game.formatter_package_3e.governor.g3e_event_summary_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_event_summaries.py)
set_tests_properties(game.formatter_package_3e.governor.g3e_event_summary_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source;g3e-event-summaries"
  TIMEOUT 30)

add_test(NAME game.formatter_package_3e.governor.g3e_o36_source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_pledge.py)
set_tests_properties(game.formatter_package_3e.governor.g3e_o36_source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor;source;g3e-o36"
  TIMEOUT 30)

# Dedicated non-Headless production-linked coverage for Shipwright's pirate-haven refusal.
# Do not define PIRATES_FORMATTER_PACKAGE_3A_TEST here: the target must compile the real Run() guard.
add_executable(formatter_package_3c_shipwright_refusal_check
  shipwright_refusal.cpp
  shipwright_refusal_test_support.cpp
  utf8_name_lifecycle_stubs.cpp
  ${ROOT}/src/town/Shipwright.cpp
  ${ROOT}/src/game/Challenge.cpp
  ${ROOT}/src/core/IniFile.cpp
  ${ROOT}/src/core/TextFile.cpp
  ${ROOT}/src/core/String.cpp
  ${ROOT}/src/core/Utf8.cpp
  ${ROOT}/src/core/Utf8Text.cpp
  ${ROOT}/src/core/TextFormat.cpp
  ${ROOT}/src/core/StringTable.cpp
  ${ROOT}/src/core/TextWrap.cpp)
target_include_directories(formatter_package_3c_shipwright_refusal_check PRIVATE
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(formatter_package_3c_shipwright_refusal_check PRIVATE
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_SHIPWRIGHT_REFUSAL_TESTING
  PIRATES_TOWNMENU_REAL_FORMATTER PIRATES_TOWNMENU_REAL_WORDWRAP
  PIRATES_LEGACY_CODEPAGE=1251 PIRATES_TEST_SOURCE_DIR="${ROOT}")
target_compile_options(formatter_package_3c_shipwright_refusal_check PRIVATE
  -ffunction-sections -fdata-sections -fno-rtti -fexceptions
  -Wno-everything -Werror=non-pod-varargs)
target_link_options(formatter_package_3c_shipwright_refusal_check PRIVATE -Wl,--gc-sections)
target_link_libraries(formatter_package_3c_shipwright_refusal_check PRIVATE
  win_compat winshim SDL3::SDL3 pthread dl)

foreach(case_name IN ITEMS
    pirate_hunter_priority
    captain_grudge
    no_refusal
    relations_disabled
    wrong_city_nation
    russian_utf8_fallback
    legacy_pirate_day
    legacy_non_russian
    utf8_format_failure
    utf8_buffer_copy_failure)
  add_test(NAME game.formatter_package_3c.shipwright_refusal.${case_name}
    COMMAND formatter_package_3c_shipwright_refusal_check ${case_name})
  set_tests_properties(game.formatter_package_3c.shipwright_refusal.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;formatter;package3c;shipwright"
    TIMEOUT 60)
endforeach()

add_test(NAME game.formatter_package_3c.shipwright_refusal.source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_shipwright_pirate_haven_refusal.py)
set_tests_properties(game.formatter_package_3c.shipwright_refusal.source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3c;shipwright;source"
  TIMEOUT 30)

# Production formatter-adapter and source-contract coverage for LandBattleSetup HUD labels.
add_test(NAME game.land_battle_setup.utf8_labels
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_land_battle_setup_utf8.py)
set_tests_properties(game.land_battle_setup.utf8_labels PROPERTIES
  LABELS "linux;unit;utf8;formatter;game"
  TIMEOUT 240)

# Production adapter and source-contract coverage for LandingParty dig-result messages.
add_test(NAME game.landing_party.dig_result_utf8
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_landing_party_dig_utf8.py)
set_tests_properties(game.landing_party.dig_result_utf8 PROPERTIES
  LABELS "linux;unit;utf8;formatter;game;landing-party"
  TIMEOUT 240)
