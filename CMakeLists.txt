cmake_minimum_required(VERSION 3.24)

# Bundle the C/C++ runtime so players do not need the Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(ReluctantNecromancer
    VERSION 0.1.0
    DESCRIPTION "The Reluctant Necromancer"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()
if(NOT DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()

# Keep existing in-tree games out of this project.
set(EMERALD_BUILD_GAMES OFF CACHE BOOL "Build Emerald's in-tree games" FORCE)
set(EMERALD_BUILD_SANDBOX OFF CACHE BOOL "Build Emerald's sandbox" FORCE)
set(EMERALD_BUILD_EXAMPLES OFF CACHE BOOL "Build Emerald's examples" FORCE)
set(EMERALD_BUILD_TESTS OFF CACHE BOOL "Build Emerald's tests" FORCE)

include(FetchContent)
FetchContent_Declare(Emerald
    GIT_REPOSITORY https://github.com/Ridejock/Emerald.git
    GIT_TAG        0c7530b40cc4f6746c82bdea2abffc31b7125c70)
FetchContent_MakeAvailable(Emerald)

# Headless simulation: no Emerald, no window, no GPU. JSON stays in Data.cpp.
add_library(ReluctantNecromancerSim STATIC
    src/Sim/Campaign.cpp
    src/Sim/Data.cpp
    src/Sim/Hash.cpp
    src/Sim/Sim.cpp)
target_include_directories(ReluctantNecromancerSim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(ReluctantNecromancerSim PRIVATE nlohmann_json::nlohmann_json)
emerald_set_warnings(ReluctantNecromancerSim)

# Presentation effects: observes sim snapshots, never writes sim state. JSON stays in EffectsData.cpp
# and TerrainData.cpp.
add_library(ReluctantNecromancerFx STATIC
    src/Fx/Effects.cpp
    src/Fx/EffectsData.cpp
    src/Fx/PlayerSprite.cpp
    src/Fx/PlayerSpriteData.cpp
    src/Fx/SpriteAtlas.cpp
    src/Fx/UnitSprite.cpp
    src/Fx/UnitSpriteData.cpp
    src/Fx/Terrain.cpp
    src/Fx/TerrainData.cpp)
target_include_directories(ReluctantNecromancerFx PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(ReluctantNecromancerFx PUBLIC ReluctantNecromancerSim)
target_link_libraries(ReluctantNecromancerFx PRIVATE nlohmann_json::nlohmann_json)
emerald_set_warnings(ReluctantNecromancerFx)

add_executable(ReluctantNecromancer src/main.cpp src/Ui/Tutorial.cpp src/Ui/TutorialData.cpp
               src/Ui/TutorialDraw.cpp)
target_link_libraries(ReluctantNecromancer PRIVATE Emerald::Emerald ReluctantNecromancerSim
                      ReluctantNecromancerFx nlohmann_json::nlohmann_json)
emerald_add_shaders(ReluctantNecromancer)
emerald_set_warnings(ReluctantNecromancer)

add_custom_target(ReluctantNecromancerContent ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:ReluctantNecromancer>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/data" "$<TARGET_FILE_DIR:ReluctantNecromancer>/data"
    VERBATIM)
add_dependencies(ReluctantNecromancer ReluctantNecromancerContent)

enable_testing()

add_executable(ReluctantNecromancerTests
    tests/TestMain.cpp
    tests/SimTests.cpp
    tests/PresenceTests.cpp
    tests/SweepTests.cpp
    tests/GroundTests.cpp
    tests/SeveranceTests.cpp
    tests/BossDefeatTests.cpp
    tests/EffectsTests.cpp
    tests/PlayerSpriteTests.cpp
    tests/PlayerHitDeathTests.cpp
    tests/UnitSpriteTests.cpp
    tests/TerrainTests.cpp
    tests/TutorialTests.cpp
    tests/CampaignSoakTests.cpp
    tests/M2BotTableTests.cpp
    tests/ArcherAttackTests.cpp
    src/Ui/Tutorial.cpp
    src/Ui/TutorialData.cpp)
target_link_libraries(ReluctantNecromancerTests PRIVATE ReluctantNecromancerSim ReluctantNecromancerFx
                      nlohmann_json::nlohmann_json)
target_compile_definitions(ReluctantNecromancerTests PRIVATE
    RN_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    RN_ROOT_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
emerald_set_warnings(ReluctantNecromancerTests)
add_test(NAME ReluctantNecromancerTests COMMAND ReluctantNecromancerTests)

add_test(NAME SimHasNoTerrainIncludes
    COMMAND ${CMAKE_COMMAND}
            -DSIM_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/Sim
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckSimNoTerrain.cmake)

include(cmake/Packaging.cmake)

# Package and check the archive whenever CTest runs (including CI).
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    set(checker_args "")
    if(NOT WIN32)
        list(APPEND checker_args --linux)
    endif()
    add_test(NAME CreateReleasePackage
        COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}" --config "$<CONFIG>" --target package)
    add_test(NAME CheckReleasePackage
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_package.py"
                ${checker_args} "${CMAKE_BINARY_DIR}/${PROJECT_NAME}-${PROJECT_VERSION}-${package_platform}.zip")
    set_tests_properties(CreateReleasePackage PROPERTIES FIXTURES_SETUP ReleasePackage)
    set_tests_properties(CheckReleasePackage PROPERTIES FIXTURES_REQUIRED ReleasePackage)
endif()
