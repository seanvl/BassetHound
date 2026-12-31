# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

# My data, in an SQLite database. Apple's systems come with SQLite, and Linux has a
# package for it. BUILDING.md has its name.
find_package(SQLite3 3.24 REQUIRED)

add_library(basset_store STATIC store.cpp store.h)
target_include_directories(basset_store PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(basset_store PUBLIC basset_engine PRIVATE SQLite::SQLite3)
if(NOT MSVC)
    target_compile_options(basset_store PRIVATE -Wall -Wextra)
endif()

# The tests stop the app halfway and fill the disk, in ways that only Linux and Mac have.
include(CTest)
if(BUILD_TESTING AND NOT IOS AND NOT ANDROID AND NOT WIN32)
    add_executable(store_test tests/store.cpp)
    target_link_libraries(store_test PRIVATE basset_store SQLite::SQLite3)
    target_include_directories(store_test PRIVATE ../engine/tests)
    add_test(NAME store COMMAND store_test)
endif()
