file(GLOB COSMIC_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
# Optional extra test sources (work in progress kept outside the repository).
set(COSMIC_EXTRA_TESTS_DIR "" CACHE PATH "Additional folder of test sources compiled into cosmic_tests")
if(COSMIC_EXTRA_TESTS_DIR)
    file(GLOB COSMIC_EXTRA_TEST_SOURCES CONFIGURE_DEPENDS ${COSMIC_EXTRA_TESTS_DIR}/*.cpp)
    list(APPEND COSMIC_TEST_SOURCES ${COSMIC_EXTRA_TEST_SOURCES})
endif()
add_executable(cosmic_tests ${COSMIC_TEST_SOURCES})
# The search of the machine's runs without its program (test_tas_search.cpp: its rounds, its guidance).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Search.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Course.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Output.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Planner.cpp)
# The portfolio of strategies (test_tas_portfolio.cpp: Go-Explore, timing polish, the bandit, branch-and-bound).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Sim.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Bound.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Explore.cpp
                                    ${CMAKE_SOURCE_DIR}/tools/tas/Timing.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Portfolio.cpp
                                    ${CMAKE_SOURCE_DIR}/tools/tas/Phase.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Branch.cpp
                                    ${CMAKE_SOURCE_DIR}/tools/tas/Trajectory.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Memory.cpp
                                    ${CMAKE_SOURCE_DIR}/tools/tas/Director.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Advice.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Map.cpp
                                    ${CMAKE_SOURCE_DIR}/tools/tas/Target.cpp)
# 2.111 (test_tas_rendezvous.cpp: the transposition table, the rendez-vous, the essayeurs' allocation).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Transposition.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Rendezvous.cpp
                                    ${CMAKE_SOURCE_DIR}/tools/tas/Allocation.cpp)
# 2.114 (test_tas_assembly.cpp: the assembly of the best sections).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Assembly.cpp)
# 2.118 (test_tas_wait.cpp: the waits before a mechanism).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Wait.cpp)
# 2.119 (test_tas_arena.cpp: the arenas of a run, the fight controller, its plans in the beam).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Arena.cpp)
# 2.120 (test_tas_platform.cpp: the platforms and the zones' clocks, the boarding planner in the beam).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Platform.cpp)
# 2.123 (test_tas_route.cpp: the route graph of the real physics, its itineraries, the route planner, its plans in the beam).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Route.cpp)
# The TAS's network (test_tas_value*.cpp: the perceptron, the features, the data, the training, the guide of the search).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/tas/Value.cpp ${CMAKE_SOURCE_DIR}/tools/tas/Features.cpp ${CMAKE_SOURCE_DIR}/tools/tas/ValueData.cpp
                                    ${CMAKE_SOURCE_DIR}/tools/tas/ValueGuide.cpp ${CMAKE_SOURCE_DIR}/tools/tas/ValueTrain.cpp)
# 2.150 (test_cosmic_assets.cpp: the command-line tool of the site's assets without its HTTP calls).
target_sources(cosmic_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/cosmic_assets/CosmicAssets.cpp ${CMAKE_SOURCE_DIR}/tools/cosmic_assets/System.cpp)
# Arena heaps (savestates of the machine's search, docs/TAS.md): the tests redirect operator new too.
target_link_libraries(cosmic_tests PRIVATE cosmic_game cosmic_heap_hooks)
if(WIN32)
    target_link_libraries(cosmic_tests PRIVATE ws2_32)  # local socket server of test_online_net.cpp
    if(MSVC)
        # Its PDB, as the game's: the tests' functions named in the stacks (test_crash_debug.cpp).
        target_link_options(cosmic_tests PRIVATE /DEBUG $<$<NOT:$<CONFIG:Debug>>:/OPT:REF> $<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>)
    endif()
elseif(UNIX AND NOT APPLE)
    # The game's functions named in the stacks, as in the game (test_crash_debug.cpp checks it).
    target_link_options(cosmic_tests PRIVATE -rdynamic)
endif()
cosmic_set_warnings(cosmic_tests)
# Over the CI runners' 4 cores (tests/main.cpp, --jobs): in one process the suite outgrew the 6 hours of a job (2.245).
add_test(NAME cosmic_tests COMMAND cosmic_tests --jobs 4 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(cosmic_tests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy")
