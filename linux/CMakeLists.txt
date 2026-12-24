# Native x86-64 Linux build. The supported target is Arch Linux.
cmake_minimum_required(VERSION 3.25)
project(pirates64 C CXX)

include(CTest)

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

find_package(SDL3 CONFIG REQUIRED)
find_package(PkgConfig REQUIRED)

set(DEPS /usr CACHE PATH "System dependency prefix")
set(WINE_INCLUDE /usr/include/wine/windows CACHE PATH "Wine Windows SDK headers")
set(DXVK_PREFIX "${CMAKE_BINARY_DIR}" CACHE PATH "Prefix where the DXVK Native SDL3 library was installed")
set(PIRATES_LEGACY_CODEPAGE "1251" CACHE STRING "Legacy name encoding (1251 for Russian assets, 1252 for Western assets)")
set_property(CACHE PIRATES_LEGACY_CODEPAGE PROPERTY STRINGS 1251 1252)
if(NOT PIRATES_LEGACY_CODEPAGE STREQUAL "1251" AND NOT PIRATES_LEGACY_CODEPAGE STREQUAL "1252")
  message(FATAL_ERROR "PIRATES_LEGACY_CODEPAGE must be 1251 or 1252")
endif()

find_library(DXVK_D3D9_LIBRARY NAMES dxvk_d3d9 PATHS "${DXVK_PREFIX}/lib" NO_DEFAULT_PATH)
if(NOT DXVK_D3D9_LIBRARY)
  message(FATAL_ERROR "libdxvk_d3d9.so not found in ${DXVK_PREFIX}/lib. Run ./build.sh first.")
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/sources.cmake)
list(TRANSFORM GAMEBRYO_INCLUDE_DIRS PREPEND ${ROOT}/)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(PIRATES_ASAN "Build with AddressSanitizer" OFF)
if(PIRATES_ASAN)
  add_compile_options(-fsanitize=address -fsanitize-recover=address -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address)
endif()

# Windows types used by the reconstructed game are compile-time compatibility headers only.
add_library(win_compat INTERFACE)
target_include_directories(win_compat INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/compat/include
  ${ROOT}/build/casefix)
target_include_directories(win_compat SYSTEM INTERFACE
  ${WINE_INCLUDE}
  ${DEPS}/include)
target_compile_definitions(win_compat INTERFACE
  WIN32 _WINDOWS _DX9 NDEBUG PIRATES_LINUX
  PIRATES_LEGACY_CODEPAGE=${PIRATES_LEGACY_CODEPAGE}
  WINE_UNICODE_NATIVE "__vectorcall=")
target_compile_options(win_compat INTERFACE
  -include ${CMAKE_CURRENT_SOURCE_DIR}/compat/pirates_linux.h
  -fdeclspec -fshort-wchar -fno-strict-aliasing -fwrapv
  -fno-delete-null-pointer-checks
  -mavx2 -mfma -ffast-math -fno-finite-math-only)

set(PIRATES_PLATFORM_ID linux)
set(PIRATES_PLATFORM_LABEL Linux)
include(${CMAKE_CURRENT_SOURCE_DIR}/common.cmake)
pirates_add_libraries()

# The NameRecord formatter bridge is Modern/Linux-only and is kept out of the Windows project manifest.
target_sources(pirates64 PRIVATE ${ROOT}/src/core/Utf8FormatName.cpp)


target_link_libraries(pirates64 PRIVATE win_compat
  -Wl,--start-group ${ENGINE_LIBS} winshim d3dx miles bink -Wl,--end-group
  SDL3::SDL3 ${DXVK_D3D9_LIBRARY} pthread dl m
  -static-libstdc++ -static-libgcc)
set_target_properties(pirates64 PROPERTIES BUILD_RPATH "\$ORIGIN/lib" INSTALL_RPATH "\$ORIGIN/lib")


# Compile the unchanged legacy name-table loader path without PIRATES_MODERN.
# This catches accidental Modern-only dependencies or Matching regressions in NameTables.cpp.
if(BUILD_TESTING)
  add_library(name_tables_matching_compile OBJECT ${ROOT}/src/game/NameTables.cpp)
  target_include_directories(name_tables_matching_compile PRIVATE
    ${ROOT}/src
    ${CMAKE_CURRENT_BINARY_DIR}/generated
    ${GAMEBRYO_INCLUDE_DIRS}
    ${CMAKE_CURRENT_LIST_DIR}/miles/include
    ${CMAKE_CURRENT_LIST_DIR}/bink/include)
  target_compile_definitions(name_tables_matching_compile PRIVATE PIRATES_BUGFIX)
  target_compile_options(name_tables_matching_compile PRIVATE
    -fno-rtti -fexceptions -Wno-everything -Werror=non-pod-varargs)
  target_link_libraries(name_tables_matching_compile PRIVATE win_compat)
endif()

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
