cmake_minimum_required(VERSION 3.21)

project(RobinBrowser
    VERSION 0.1.0
    DESCRIPTION "Robin Browser — internetni o'zingiz boshqarasiz"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Debug — ishlab chiqish rejimi (standart). Release faqat ruxsat bilan paketlanadi.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Yig'ish turi" FORCE)
endif()

option(ROBIN_BUILD_GUI   "Qt WebEngine oynasini yig'ish (OFF bo'lsa faqat tarix yadrosi)" ON)
option(ROBIN_BUILD_TESTS "Sinovlarni yig'ish" ON)

if(MSVC)
    # Manba fayllar UTF-8 (o', g' va boshqa belgilar uchun)
    add_compile_options(/utf-8 /W4 /permissive- /Zc:__cplusplus)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX UNICODE _UNICODE)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# 1. Tarix yadrosi — sof C++20, Qt kerak emas
# ---------------------------------------------------------------------------
add_library(robin_core STATIC
    src/core/HistoryModel.h
    src/core/HistoryModel.cpp
    src/core/HistorySync.h
    src/core/HistorySync.cpp
    src/core/SleepPolicy.h
    src/core/SleepPolicy.cpp
    src/core/LiveRules.h
    src/core/LiveRules.cpp
    src/core/SiteRules.h
    src/core/SiteRules.cpp
    src/core/DictRules.h
    src/core/DictRules.cpp
    src/core/CaptureRules.h
    src/core/CaptureRules.cpp
    src/core/KidsRules.h
    src/core/KidsRules.cpp
)
target_include_directories(robin_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/core)

if(ROBIN_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/core)
endif()

# ---------------------------------------------------------------------------
# 2. Brauzer oynasi — Qt 6 Widgets + WebEngine
# ---------------------------------------------------------------------------
if(ROBIN_BUILD_GUI)
    add_subdirectory(src)
    if(ROBIN_BUILD_TESTS)
        add_subdirectory(tests/gui)
        add_subdirectory(tests/perf)
    endif()
else()
    message(STATUS "Robin: ROBIN_BUILD_GUI=OFF — Qt qidirilmaydi, faqat tarix yadrosi yig'iladi.")
endif()
