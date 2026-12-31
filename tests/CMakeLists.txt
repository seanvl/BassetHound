# The engine has its own tests, in src/engine/tests.
qt_add_executable(test_app test_app.cpp
    ${PROJECT_SOURCE_DIR}/src/app/appmodel.cpp ${PROJECT_SOURCE_DIR}/src/app/appmodel.h
    ${PROJECT_SOURCE_DIR}/src/app/columnsmodel.cpp ${PROJECT_SOURCE_DIR}/src/app/columnsmodel.h
    ${PROJECT_SOURCE_DIR}/src/app/projectstore.cpp ${PROJECT_SOURCE_DIR}/src/app/projectstore.h
)
qt_add_resources(test_app cities
    PREFIX /data
    BASE ${PROJECT_SOURCE_DIR}/data
    FILES ${PROJECT_SOURCE_DIR}/data/cities.txt
)
target_include_directories(test_app PRIVATE ${PROJECT_SOURCE_DIR}/src/app)
target_link_libraries(test_app PRIVATE basset_engine Qt6::Qml Qt6::Test)
qt_add_resources(test_app samples
    PREFIX /samples
    BASE ${PROJECT_SOURCE_DIR}/samples
    FILES ${PROJECT_SOURCE_DIR}/samples/mood-and-sleep.csv
)
add_test(NAME app COMMAND test_app)

# Starts the real app without a display and checks that each screen draws. A
# mistake in a screen's QML makes the app print a warning, which fails the test.
set(samples ${PROJECT_SOURCE_DIR}/samples)
function(add_screen_test name)
    set(data ${CMAKE_CURRENT_BINARY_DIR}/data-${name})
    add_test(NAME clear_${name} COMMAND ${CMAKE_COMMAND} -E rm -rf ${data})
    add_test(NAME screen_${name}
        COMMAND bassethound --data ${data} ${ARGN} --screenshot ${CMAKE_CURRENT_BINARY_DIR}/${name}.png)
    set_tests_properties(clear_${name} PROPERTIES FIXTURES_SETUP ${name})
    set_tests_properties(screen_${name} PROPERTIES
        FIXTURES_REQUIRED ${name}
        TIMEOUT 60
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
        FAIL_REGULAR_EXPRESSION "qrc:/;Could not;QML;Unable"
    )
endfunction()
add_screen_test(start)
add_screen_test(chart --sample)
add_screen_test(daylight --sample --daylight --size 1200x760)
add_screen_test(daylight_phone --sample --daylight --size 390x844)
add_screen_test(data --sample --edit)
add_screen_test(tidy --import ${samples}/house-log.csv)
add_screen_test(numbers --import ${samples}/house-log.csv --accept)
add_screen_test(same_again --import ${samples}/house-log.csv --accept --then ${samples}/house-log.csv)
add_screen_test(later --import ${samples}/house-log.csv --accept --then ${samples}/house-log-later.csv)
add_screen_test(later_phone --import ${samples}/house-log.csv --accept --then ${samples}/house-log-later.csv --size 390x844)
add_screen_test(mistakes --import ${samples}/mood-with-mistakes.csv --size 390x844)
add_screen_test(unclear --import ${samples}/unclear-dates.csv --size 390x844)
