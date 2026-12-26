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
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_TOWNMENU_VISIT_TESTING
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
    at_sea_side_effects)
  add_test(NAME game.formatter_package_3b.visit_town.${case_name}
    COMMAND townmenu_visit_utf8_check ${case_name})
  set_tests_properties(game.formatter_package_3b.visit_town.${case_name} PROPERTIES
    LABELS "linux;unit;utf8;game"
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

# Production-linked typed UTF-8 token formatter regression test.
find_package(Python3 COMPONENTS Interpreter REQUIRED)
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
  ${ROOT}/src/game/ShipSpawn.cpp)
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
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_FORMATTER_PACKAGE_3A_TEST PIRATES_LEGACY_CODEPAGE=1251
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


# Production-linked UTF-8 formatter coverage for the real TownLeaders and
# TownGossip translation units. Scene/render TUs stay outside this target:
# only the narrow Package 3C scene, MessageBox, audio and mission seams are stubbed.
add_executable(formatter_package_3c_check
  formatter_package_3c.cpp
  formatter_package_3c_test_support.cpp
  formatter_package_3a_test_support.cpp
  utf8_name_lifecycle_support.cpp
  utf8_name_lifecycle_stubs.cpp
  ${ROOT}/src/town/TownLeaders.cpp
  ${ROOT}/src/town/TownGossip.cpp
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
  PIRATES_FORMATTER_PACKAGE_3C_TEST PIRATES_LEGACY_CODEPAGE=1251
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


# Focused production-linked coverage for Governor promotion chain C06 (O32-O33).
# The real Governor translation unit is linked, but linker section GC retains only
# the exercised production chain seam; formatter, StringTable and wrapping remain real.
add_executable(formatter_package_3e_governor_check
  formatter_package_3e_governor.cpp
  formatter_package_3a_test_support.cpp
  utf8_name_lifecycle_support.cpp
  utf8_name_lifecycle_stubs.cpp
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
  ${ROOT}/src/game/EventLog.cpp)
target_include_directories(formatter_package_3e_governor_check PRIVATE
  ${ROOT}/src
  ${CMAKE_BINARY_DIR}/generated
  ${GAMEBRYO_INCLUDE_DIRS}
  ${CMAKE_CURRENT_LIST_DIR}
  ${CMAKE_CURRENT_LIST_DIR}/../miles/include
  ${CMAKE_CURRENT_LIST_DIR}/../bink/include)
target_compile_definitions(formatter_package_3e_governor_check PRIVATE
  PIRATES_MODERN PIRATES_BUGFIX PIRATES_FORMATTER_PACKAGE_3A_TEST
  PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING PIRATES_LEGACY_CODEPAGE=1251
  PIRATES_PACKAGE3A_RU_TEXT_INI=\"${ROOT}/localization/ru/text.ini\"
  PIRATES_PACKAGE3A_RU_STRINGS_TSV=\"${ROOT}/localization/ru/strings.tsv\")
target_compile_options(formatter_package_3e_governor_check PRIVATE
  -ffunction-sections -fdata-sections -fno-rtti -fexceptions
  -Wno-everything -Werror=non-pod-varargs)
target_link_options(formatter_package_3e_governor_check PRIVATE -Wl,--gc-sections -Wl,--wrap=QueuePlaySound2D -Wl,--wrap=ShowMessageBox)
target_link_libraries(formatter_package_3e_governor_check PRIVATE
  win_compat winshim SDL3::SDL3 pthread dl)

foreach(case_name IN ITEMS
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

add_test(NAME game.formatter_package_3e.governor.source_contract
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/tests/test_formatter_package_3e_governor_promotion.py)
set_tests_properties(game.formatter_package_3e.governor.source_contract PROPERTIES
  LABELS "linux;unit;utf8;formatter;package3e;governor"
  TIMEOUT 60)
