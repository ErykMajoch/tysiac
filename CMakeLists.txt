cmake_minimum_required(VERSION 3.25)
project(tysiac LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

if(MSVC)
    set(TYSIAC_WARNINGS /W4 /permissive-)
else()
    set(TYSIAC_WARNINGS -Wall -Wextra -Wpedantic)
endif()

add_library(tysiac_core STATIC
    core/src/bot.cpp
    core/src/deal.cpp
    core/src/game.cpp
    core/src/hand.cpp
    core/src/match.cpp
    core/src/observation.cpp
    core/src/record.cpp
    core/src/version.cpp
)
target_include_directories(tysiac_core PUBLIC core/include)
target_compile_options(tysiac_core PRIVATE ${TYSIAC_WARNINGS})

FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    SYSTEM
)
FetchContent_MakeAvailable(json)
target_link_libraries(tysiac_core PRIVATE nlohmann_json::nlohmann_json)

if(SKBUILD)
    set_target_properties(tysiac_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    find_package(Python 3.14 COMPONENTS Interpreter Development.Module REQUIRED)
    FetchContent_Declare(pybind11
        GIT_REPOSITORY https://github.com/pybind/pybind11.git
        GIT_TAG v3.1.0
        GIT_SHALLOW TRUE
        SYSTEM
    )
    FetchContent_MakeAvailable(pybind11)
    pybind11_add_module(_core bindings/module.cpp)
    target_link_libraries(_core PRIVATE tysiac_core)
    target_compile_options(_core PRIVATE ${TYSIAC_WARNINGS})
    install(TARGETS _core DESTINATION tysiac)
    return()
endif()

add_executable(tysiac-cli cli/main.cpp)
target_link_libraries(tysiac-cli PRIVATE tysiac_core)
target_compile_options(tysiac-cli PRIVATE ${TYSIAC_WARNINGS})

add_executable(tysiac-match match/main.cpp)
target_link_libraries(tysiac-match PRIVATE tysiac_core)
target_compile_options(tysiac-match PRIVATE ${TYSIAC_WARNINGS})

add_executable(tysiac-bench bench/main.cpp)
target_link_libraries(tysiac-bench PRIVATE tysiac_core)
target_compile_options(tysiac-bench PRIVATE ${TYSIAC_WARNINGS})

FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE
    SYSTEM
)
FetchContent_MakeAvailable(Catch2)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)

enable_testing()

add_executable(tysiac_tests
    tests/action_test.cpp
    tests/bot_test.cpp
    tests/card_test.cpp
    tests/deal_test.cpp
    tests/game_test.cpp
    tests/golden_test.cpp
    tests/hand_test.cpp
    tests/match_test.cpp
    tests/observation_test.cpp
    tests/record_test.cpp
    tests/rng_test.cpp
    tests/version_test.cpp
)
target_link_libraries(tysiac_tests PRIVATE tysiac_core Catch2::Catch2WithMain)
target_compile_options(tysiac_tests PRIVATE ${TYSIAC_WARNINGS})
target_compile_definitions(tysiac_tests PRIVATE
    TYSIAC_RECORDS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/records"
)
catch_discover_tests(tysiac_tests)

add_executable(tysiac-fuzz tests/fuzz.cpp)
target_link_libraries(tysiac-fuzz PRIVATE tysiac_core)
target_compile_options(tysiac-fuzz PRIVATE ${TYSIAC_WARNINGS})
add_test(NAME fuzz COMMAND tysiac-fuzz 1000)
