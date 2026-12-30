qt_add_executable(test_core test_core.cpp)
target_link_libraries(test_core PRIVATE bassethound_core Qt6::Test)
add_test(NAME core COMMAND test_core)

# Starts the real app without a display and checks that it can draw its window.
add_test(NAME app_draws
    COMMAND bassethound --screenshot ${CMAKE_CURRENT_BINARY_DIR}/window.png)
set_tests_properties(app_draws PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
)
