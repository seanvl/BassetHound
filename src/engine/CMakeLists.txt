# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

# Reading, checking and calculating. It uses no Qt or other library today, so it
# builds by itself: "make engine-test". BUILDING.md says when Qt is allowed here.
cmake_minimum_required(VERSION 3.21)
project(BassetHoundEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(basset_engine STATIC
    afterdose.cpp afterdose.h
    cities.cpp cities.h
    column.cpp column.h
    csv.cpp csv.h
    dates.cpp dates.h
    daylight.cpp daylight.h
    groups.cpp groups.h
    days.cpp days.h
    health.cpp health.h
    importer.cpp importer.h
    entries.cpp entries.h
    json.cpp json.h
    library.cpp library.h
    link.cpp link.h
    medication.cpp medication.h
    memory.cpp memory.h
    names.cpp names.h
    operations.cpp operations.h
    overlap.cpp overlap.h
    pieces.cpp pieces.h
    project.cpp project.h
    recipe.cpp recipe.h
    recordid.cpp recordid.h
    recipefile.cpp recipefile.h
    refresh.cpp refresh.h
    series.cpp series.h
    spans.cpp spans.h
    text.cpp text.h
    weather.cpp weather.h
    words.cpp words.h
    yesno.cpp yesno.h
)
target_include_directories(basset_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    # Without this, letters outside the PC's own code page turn into "?".
    target_compile_options(basset_engine PUBLIC /utf-8)
else()
    target_compile_options(basset_engine PRIVATE -Wall -Wextra -Wconversion -Wno-sign-conversion)
endif()

# Tests run on the computer that builds them, so phones are left out.
include(CTest)
if(NOT BUILD_TESTING OR IOS OR ANDROID)
    return()
endif()
foreach(name afterdose files dates import groups days health medication memory names operations overlap pieces recipe recipefile recordid refresh spans saving link daylight weather yesno)
    add_executable(engine_${name} tests/${name}.cpp tests/check.h tests/helpers.h tests/wholeproject.h)
    target_link_libraries(engine_${name} PRIVATE basset_engine)
    target_compile_definitions(engine_${name} PRIVATE
        SAMPLES="${CMAKE_CURRENT_SOURCE_DIR}/../../samples/"
        CITIES="${CMAKE_CURRENT_SOURCE_DIR}/../../data/cities.txt"
        RECIPES="${CMAKE_CURRENT_SOURCE_DIR}/../../recipes/")
    add_test(NAME engine_${name} COMMAND engine_${name})
endforeach()
