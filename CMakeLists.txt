cmake_minimum_required(VERSION 3.24)

# Bundle the C/C++ runtime so players do not need the Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(JamGame
    VERSION 0.1.0
    DESCRIPTION "Generic Emerald project"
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

add_executable(JamGame src/main.cpp)
target_link_libraries(JamGame PRIVATE Emerald::Emerald)
emerald_add_shaders(JamGame)
emerald_set_warnings(JamGame)

add_custom_target(JamGameContent ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:JamGame>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/data" "$<TARGET_FILE_DIR:JamGame>/data"
    VERBATIM)
add_dependencies(JamGame JamGameContent)

enable_testing()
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
