cmake_minimum_required(VERSION 3.24)

project(CosmicPlatformer
    VERSION 2.203.0
    DESCRIPTION "Cosmic Platformer - 2D platformer with integrated editors"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Static MSVC runtime: the installed game needs no Visual C++ redistributable.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Every runtime artefact (game, tests, SDL DLLs) lands in one folder so the game can
# be launched directly from the build tree.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
foreach(cfg Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER ${cfg} CFG)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CFG} ${CMAKE_BINARY_DIR}/bin)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${CFG} ${CMAKE_BINARY_DIR}/bin)
endforeach()

option(COSMIC_BUILD_TESTS "Build the unit tests" ON)

include(cmake/Dependencies.cmake)
include(cmake/CompilerWarnings.cmake)

if(MSVC)
    # The symbols of the released game too (docs/PERFORMANCE.md « Les symboles »): the debug information kept
    # in each object of the game (/Z7: no compile PDB shared by parallel compilations), gathered by the linker
    # into CosmicPlatformer.pdb (below), installed next to the game: its crash and hang reports name the
    # functions, their files and lines. The code is the same (optimised; /OPT:REF and /OPT:ICF kept).
    add_compile_options($<$<NOT:$<CONFIG:Debug>>:/Z7>)
endif()

if(MINGW)
    # Self-contained Windows executables with MinGW: no libstdc++ / libgcc / winpthread DLLs
    # (applies to the targets below, not to the SDL libraries configured above).
    add_link_options(-static -static-libgcc -static-libstdc++)
endif()

# ----------------------------------------------------------------------------- engine
file(GLOB_RECURSE COSMIC_ENGINE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/engine/*.cpp ${CMAKE_SOURCE_DIR}/engine/*.h)
add_library(cosmic_engine STATIC ${COSMIC_ENGINE_SOURCES})
# The version is a header written here (cmake/CosmicVersion.h.in), included by the files that need it: a new
# version recompiles those files only. A file that uses COSMIC_VERSION_STRING includes "CosmicVersion.h".
configure_file(${CMAKE_SOURCE_DIR}/cmake/CosmicVersion.h.in ${CMAKE_BINARY_DIR}/generated/CosmicVersion.h @ONLY)
target_include_directories(cosmic_engine PUBLIC ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(cosmic_engine PUBLIC
    SDL3::SDL3 SDL3_image::SDL3_image SDL3_ttf::SDL3_ttf SDL3_mixer::SDL3_mixer
    nlohmann_json::nlohmann_json cosmic_miniz)
target_compile_definitions(cosmic_engine PUBLIC
    COSMIC_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
cosmic_set_warnings(cosmic_engine)
if(WIN32)
    # Crash reports: the stack's names and the minidump (engine/core/CrashGuard.cpp, Windows only).
    target_link_libraries(cosmic_engine PUBLIC dbghelp)
elseif(UNIX)
    # Crash and hang reports: dladdr, and the throw hook's dlsym (engine/core/StackTrace.cpp, ThrowHook.cpp).
    target_link_libraries(cosmic_engine PUBLIC ${CMAKE_DL_LIBS})
endif()

# The commit of this build, written in every report (engine/core/ReportExtras.cpp, docs/PERFORMANCE.md): read
# when the project is configured (the CI configures each build afresh).
set(COSMIC_BUILD_COMMIT "inconnu")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short=12 HEAD
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} OUTPUT_VARIABLE _cosmic_commit
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE _cosmic_commit_rc)
    if(_cosmic_commit_rc EQUAL 0 AND _cosmic_commit)
        set(COSMIC_BUILD_COMMIT "${_cosmic_commit}")
    endif()
endif()
set_source_files_properties(${CMAKE_SOURCE_DIR}/engine/core/ReportExtras.cpp ${CMAKE_SOURCE_DIR}/engine/core/Diagnostics.cpp
    PROPERTIES COMPILE_DEFINITIONS "COSMIC_BUILD_COMMIT=\"${COSMIC_BUILD_COMMIT}\"")

# ------------------------------------------------------------------------------- game
# Gameplay, UI, editors, packaging and saves.
file(GLOB_RECURSE COSMIC_GAME_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/game/*.cpp ${CMAKE_SOURCE_DIR}/game/*.h
    ${CMAKE_SOURCE_DIR}/ui/*.cpp ${CMAKE_SOURCE_DIR}/ui/*.h
    ${CMAKE_SOURCE_DIR}/editors/*.cpp ${CMAKE_SOURCE_DIR}/editors/*.h
    ${CMAKE_SOURCE_DIR}/packaging/*.cpp ${CMAKE_SOURCE_DIR}/packaging/*.h
    ${CMAKE_SOURCE_DIR}/saves/*.cpp ${CMAKE_SOURCE_DIR}/saves/*.h)
add_library(cosmic_game STATIC ${COSMIC_GAME_SOURCES})
target_link_libraries(cosmic_game PUBLIC cosmic_engine)
cosmic_set_warnings(cosmic_game)

# Cosmic Online HTTP client: WinHTTP (part of Windows, no DLL to ship) or libcurl elsewhere.
# Without it the game still builds and runs; the online screens report that the network
# is not available in this build.
option(COSMIC_ONLINE_HTTP "Build the HTTP client of Cosmic Online" ON)
if(WIN32)
    target_link_libraries(cosmic_game PUBLIC crypt32)  # DPAPI protection of the saved session
endif()
if(COSMIC_ONLINE_HTTP)
    if(WIN32)
        target_compile_definitions(cosmic_game PRIVATE COSMIC_HTTP_WINHTTP)
        target_link_libraries(cosmic_game PUBLIC winhttp)
    else()
        find_package(CURL)
        if(CURL_FOUND)
            target_compile_definitions(cosmic_game PRIVATE COSMIC_HTTP_CURL)
            target_link_libraries(cosmic_game PUBLIC CURL::libcurl)
        else()
            message(WARNING "libcurl introuvable : Cosmic Online est compilé sans client HTTP (installez libcurl4-openssl-dev).")
        endif()
    endif()
endif()

# ------------------------------------------------------------- machine's runs (TAS)
# The programs that keep savestates of the simulation (the offline search and the tests) build
# each run in an arena heap: they replace operator new with tools/tas/HeapHooks.cpp (docs/TAS.md).
# The game never links it.
add_library(cosmic_heap_hooks OBJECT ${CMAKE_SOURCE_DIR}/tools/tas/HeapHooks.cpp)
target_link_libraries(cosmic_heap_hooks PRIVATE cosmic_engine)
cosmic_set_warnings(cosmic_heap_hooks)

# cosmic_tas: the search of the machine's runs. Installed next to the game (cmake/Install.cmake):
# the game launches it as a child process on an administrator's computer (ADMINISTRATION › TAS,
# docs/TAS.md); it never runs on a player's computer by itself.
option(COSMIC_BUILD_TAS "Build cosmic_tas, the search of the machine's runs" ON)
if(COSMIC_BUILD_TAS)
    file(GLOB COSMIC_TAS_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tools/tas/*.cpp ${CMAKE_SOURCE_DIR}/tools/tas/*.h)
    list(FILTER COSMIC_TAS_SOURCES EXCLUDE REGEX "HeapHooks\\.cpp$")
    find_package(Threads REQUIRED)
    add_executable(cosmic_tas ${COSMIC_TAS_SOURCES})
    target_link_libraries(cosmic_tas PRIVATE cosmic_game cosmic_heap_hooks Threads::Threads)
    cosmic_set_warnings(cosmic_tas)
    set_target_properties(cosmic_tas PROPERTIES INSTALL_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH OFF)
endif()

# ------------------------------------------------------- cosmic-assets (the site's assets)
# 2.150 (docs/online/API_KEYS.md): the command-line tool of the management site's assets, with an API key
# (login, list, get, template, propose, comment). Installed next to the game (cmake/Install.cmake) and copied on its
# own by the CI next to the installer, for the site's download (R2 tools/cosmic-assets/<version>/cosmic-assets.exe,
# docs/online/SITE.md). Only the game's HTTP client and nlohmann/json: no SDL, no other dependency.
option(COSMIC_BUILD_ASSETS_TOOL "Build cosmic-assets, the command-line tool of the site's assets" ON)
if(COSMIC_BUILD_ASSETS_TOOL)
    # Its default server: the game's (data/online/config.json, its "environment"); installed with the game, the tool
    # reads that file itself.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/data/online/config.json)
    file(READ ${CMAKE_SOURCE_DIR}/data/online/config.json _cosmic_online_config)
    set(_cosmic_assets_server "")
    string(JSON _cosmic_online_env ERROR_VARIABLE _cosmic_json_error GET "${_cosmic_online_config}" environment)
    if(NOT _cosmic_json_error)
        string(JSON _cosmic_assets_server ERROR_VARIABLE _cosmic_json_error GET "${_cosmic_online_config}" servers ${_cosmic_online_env})
        if(_cosmic_json_error)
            set(_cosmic_assets_server "")
        endif()
    endif()
    add_executable(cosmic-assets
        ${CMAKE_SOURCE_DIR}/tools/cosmic_assets/main.cpp
        ${CMAKE_SOURCE_DIR}/tools/cosmic_assets/CosmicAssets.cpp
        ${CMAKE_SOURCE_DIR}/tools/cosmic_assets/System.cpp
        ${CMAKE_SOURCE_DIR}/game/online/HttpTransport.cpp
        ${CMAKE_SOURCE_DIR}/game/online/HttpTransportCurl.cpp
        ${CMAKE_SOURCE_DIR}/game/online/HttpTransportWinHttp.cpp
        ${CMAKE_SOURCE_DIR}/game/online/HttpTransportNone.cpp)
    target_include_directories(cosmic-assets PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/generated)
    target_link_libraries(cosmic-assets PRIVATE nlohmann_json::nlohmann_json)
    target_compile_definitions(cosmic-assets PRIVATE
        COSMIC_ASSETS_DEFAULT_SERVER="${_cosmic_assets_server}"
        COSMIC_ASSETS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    cosmic_set_warnings(cosmic-assets)
    if(WIN32)
        target_link_libraries(cosmic-assets PRIVATE crypt32 shell32)  # DPAPI (the kept key), CommandLineToArgvW
    endif()
    if(COSMIC_ONLINE_HTTP)
        if(WIN32)
            target_compile_definitions(cosmic-assets PRIVATE COSMIC_HTTP_WINHTTP)
            target_link_libraries(cosmic-assets PRIVATE winhttp)
        elseif(CURL_FOUND)
            target_compile_definitions(cosmic-assets PRIVATE COSMIC_HTTP_CURL)
            target_link_libraries(cosmic-assets PRIVATE CURL::libcurl)
        endif()
    endif()
endif()

# ------------------------------------------------------------------------- executable
set(COSMIC_EXE_SOURCES main.cpp)
if(WIN32)
    list(APPEND COSMIC_EXE_SOURCES installer/CosmicPlatformer.rc)
endif()
add_executable(CosmicPlatformer WIN32 ${COSMIC_EXE_SOURCES})
target_link_libraries(CosmicPlatformer PRIVATE cosmic_game)
cosmic_set_warnings(CosmicPlatformer)
# The installed game finds its shared libraries next to the executable.
set_target_properties(CosmicPlatformer PROPERTIES INSTALL_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH OFF)
if(MSVC)
    # Its PDB (see the compile options at the top), in every configuration; installed with it (cmake/Install.cmake).
    target_link_options(CosmicPlatformer PRIVATE /DEBUG:FULL $<$<NOT:$<CONFIG:Debug>>:/OPT:REF> $<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>)
elseif(UNIX AND NOT APPLE)
    # Its own functions named in the stacks of the reports (dladdr reads the dynamic symbol table).
    target_link_options(CosmicPlatformer PRIVATE -rdynamic)
endif()

# Note: from the build tree the game finds assets/ and data/ through COSMIC_SOURCE_DIR;
# installed, they sit next to the executable (see engine/core/Paths.cpp).

# ------------------------------------------------------------------------------ tests
if(COSMIC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ---------------------------------------------------------------------------- install
include(cmake/Install.cmake)
