# Data and calculations. Uses Qt Core only: no screens, no platform code.
add_library(bassethound_core STATIC
    csv.cpp csv.h
    dailyseries.cpp dailyseries.h
    dataset.cpp dataset.h
    importer.cpp importer.h
    project.cpp project.h
    when.cpp when.h
)
target_link_libraries(bassethound_core PUBLIC Qt6::Core)
target_include_directories(bassethound_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
