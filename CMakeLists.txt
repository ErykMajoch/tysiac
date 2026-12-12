cmake_minimum_required(VERSION 3.25)
project(tysiac LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

if(MSVC)
    set(TYSIAC_WARNINGS /W4 /permissive-)
else()
    set(TYSIAC_WARNINGS -Wall -Wextra -Wpedantic)
endif()

add_library(tysiac_core STATIC
    core/src/deal.cpp
    core/src/game.cpp
    core/src/hand.cpp
    core/src/version.cpp
)
target_include_directories(tysiac_core PUBLIC core/include)
target_compile_options(tysiac_core PRIVATE ${TYSIAC_WARNINGS})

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
    tests/card_test.cpp
    tests/deal_test.cpp
    tests/game_test.cpp
    tests/hand_test.cpp
    tests/rng_test.cpp
    tests/version_test.cpp
)
target_link_libraries(tysiac_tests PRIVATE tysiac_core Catch2::Catch2WithMain)
target_compile_options(tysiac_tests PRIVATE ${TYSIAC_WARNINGS})
catch_discover_tests(tysiac_tests)
