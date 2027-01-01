# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.

cmake_minimum_required(VERSION 3.21)
project(BassetHound VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Free Qt only, used under the LGPL. Do not add modules that are GPL-only in
# free Qt, such as Qt Graphs, Qt Charts or Qt Data Visualization.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Network Qml Quick)
qt_standard_project_setup()

if(NOT MSVC)
    add_compile_options(-Wall -Wextra)
endif()

set(CMAKE_XCODE_ATTRIBUTE_SKIP_INSTALL YES) # src/app says otherwise for the app
add_subdirectory(src/engine)
add_subdirectory(src/store)
add_subdirectory(src/app)

# Tests run on the computer that builds them, so phones are left out.
include(CTest)
if(BUILD_TESTING AND NOT IOS AND NOT ANDROID)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
