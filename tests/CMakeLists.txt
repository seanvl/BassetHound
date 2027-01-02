# The engine has its own tests, in src/engine/tests.

# What the screens do, without the screens.
set(app ${PROJECT_SOURCE_DIR}/src/app)
add_library(app_models STATIC
    ${app}/answertext.cpp ${app}/answertext.h
    ${app}/appmodel.cpp ${app}/appmodel.h
    ${app}/chartlayer.cpp ${app}/chartlayer.h
    ${app}/chartsettings.cpp ${app}/chartsettings.h
    ${app}/checkmodel.cpp ${app}/checkmodel.h
    ${app}/columnsmodel.cpp ${app}/columnsmodel.h
    ${app}/groupsmodel.cpp ${app}/groupsmodel.h
    ${app}/healthreader_none.cpp ${app}/healthreader.h
    ${app}/healthsaver.cpp ${app}/healthsaver.h ${app}/healthwriter.h
    ${app}/importfile.cpp ${app}/importfile.h
    ${app}/importtext.cpp ${app}/importtext.h
    ${app}/chartlist.cpp ${app}/chartlist.h
    ${app}/datalist.cpp ${app}/datalist.h
    ${app}/layerlist.cpp ${app}/layerlist.h
    ${app}/layertext.cpp ${app}/layertext.h
    ${app}/entrylist.cpp ${app}/entrylist.h
    ${app}/loglist.cpp ${app}/loglist.h
    ${app}/logmodel.cpp ${app}/logmodel.h
    ${app}/longlist.cpp ${app}/longlist.h
    ${app}/medicationtext.cpp ${app}/medicationtext.h
    ${app}/memorymodel.cpp ${app}/memorymodel.h
    ${app}/memorytext.cpp ${app}/memorytext.h
    ${app}/mydatalist.cpp ${app}/mydatalist.h
    ${app}/picklist.cpp ${app}/picklist.h
    ${app}/mydatamodel.cpp ${app}/mydatamodel.h
    ${app}/projectlist.cpp ${app}/projectlist.h
    ${app}/projectstore.cpp ${app}/projectstore.h
    ${app}/recipefolder.cpp ${app}/recipefolder.h
    ${app}/recipes.cpp ${app}/recipes.h
    ${app}/recipesmodel.cpp ${app}/recipesmodel.h
    ${app}/recipetext.cpp ${app}/recipetext.h
    ${app}/tidymodel.cpp ${app}/tidymodel.h
    ${app}/weatherlookup.cpp ${app}/weatherlookup.h
    ${app}/wizardmodel.cpp ${app}/wizardmodel.h
    ${app}/yesnomodel.cpp ${app}/yesnomodel.h
    ${app}/yesnotext.cpp ${app}/yesnotext.h
)
target_include_directories(app_models PUBLIC ${app})
# For projects that are easier to write as text.
target_include_directories(app_models PUBLIC ${PROJECT_SOURCE_DIR}/src/engine/tests)
target_link_libraries(app_models PUBLIC basset_engine basset_store Qt6::Network Qt6::Qml)
# Only for opening a folder. The tests need no screen.
target_link_libraries(app_models PRIVATE Qt6::Gui)
foreach(name chartsettings datalist mydata projects import recipes layers log medication memory yesno groups wizard)
    qt_add_executable(test_${name} test_${name}.cpp helpers.h)
    target_link_libraries(test_${name} PRIVATE app_models Qt6::Test)
    qt_add_resources(test_${name} cities
        PREFIX /data
        BASE ${PROJECT_SOURCE_DIR}/data
        FILES ${PROJECT_SOURCE_DIR}/data/cities.txt
    )
    qt_add_resources(test_${name} samples
        PREFIX /samples
        BASE ${PROJECT_SOURCE_DIR}/samples
        FILES ${PROJECT_SOURCE_DIR}/samples/mood-and-sleep.csv
    )
    qt_add_resources(test_${name} recipes
        PREFIX /recipes
        BASE ${PROJECT_SOURCE_DIR}/recipes
        FILES ${PROJECT_SOURCE_DIR}/recipes/apple-health.json ${PROJECT_SOURCE_DIR}/recipes/guide.txt
    )
    add_test(NAME app_${name} COMMAND test_${name})
endforeach()

# Scrolling needs a real window with a page in it.
qt_add_executable(test_trackpad test_trackpad.cpp ${app}/trackpad.cpp ${app}/trackpad.h)
target_include_directories(test_trackpad PRIVATE ${app})
target_link_libraries(test_trackpad PRIVATE Qt6::Quick Qt6::Test)
add_test(NAME app_trackpad COMMAND test_trackpad)
set_tests_properties(app_trackpad PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# Starts the real app without a display and checks that each screen draws. A
# mistake in a screen's QML makes the app print a warning, which fails the test.
# So does making room for a keyboard.
qt_add_executable(test_keyboard test_keyboard.cpp ${app}/keyboard.cpp ${app}/keyboard.h)
target_include_directories(test_keyboard PRIVATE ${app})
target_link_libraries(test_keyboard PRIVATE Qt6::Quick Qt6::Test)
add_test(NAME app_keyboard COMMAND test_keyboard)
set_tests_properties(app_keyboard PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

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
        FAIL_REGULAR_EXPRESSION "qrc:/;Could not;QML;Unable;There is no"
    )
endfunction()
add_screen_test(start)
add_screen_test(chart --sample)
add_screen_test(daylight --sample --layers daylight --size 1200x760)
add_screen_test(daylight_phone --sample --layers daylight --size 390x844)
# Made-up weather, so that no test asks NASA.
set(weather --weather ${CMAKE_CURRENT_SOURCE_DIR}/made-up-weather.json)
add_screen_test(weather --sample ${weather} --layers rain,temperature --size 1200x900)
add_screen_test(weather_phone --sample ${weather} --layers temperature --size 390x844)
add_screen_test(weather_failed --sample --weather ${samples}/house-log.csv --layers temperature --size 390x844)
add_screen_test(data --sample --edit)
add_screen_test(tidy --import ${samples}/house-log.csv)
add_screen_test(tidy_ipad --import ${samples}/house-log.csv --size 1180x820)
add_screen_test(tidy_many_ipad --import ${samples}/home-sensors.csv --press "Kitchen noise|Choose from all 41" --size 1180x820)
add_screen_test(tidy_unanswered --import ${samples}/two-dates.csv --press "Looks right, import it" --size 1180x820)
add_screen_test(tidy_differs --import ${samples}/house-log.csv --accept --then ${samples}/house-log-later.csv --press "Looks right, import it" --size 1180x820)
add_screen_test(tidy_many_phone --import ${samples}/home-sensors.csv --size 390x1200 --theme dark)
add_screen_test(two_dates --import ${samples}/two-dates.csv)
add_screen_test(two_dates_phone --import ${samples}/two-dates.csv --size 390x844)
add_screen_test(amounts --import ${samples}/spending.csv --size 900x1500)
add_screen_test(amounts_phone --import ${samples}/spending.csv --size 390x2200 --theme dark)
add_screen_test(numbers --import ${samples}/house-log.csv --accept)
add_screen_test(same_again --import ${samples}/house-log.csv --accept --then ${samples}/house-log.csv)
add_screen_test(later --import ${samples}/house-log.csv --accept --then ${samples}/house-log-later.csv)
add_screen_test(later_phone --import ${samples}/house-log.csv --accept --then ${samples}/house-log-later.csv --size 390x844)
# After an import: what to show, the chart with it, and the list on the chart.
set(second --import ${samples}/mood-and-sleep.csv --accept --then)
add_screen_test(choose ${second} ${samples}/house-log.csv --until choose --size 1200x900)
add_screen_test(choose_many_phone ${second} ${samples}/home-sensors.csv --until choose --size 390x844)
add_screen_test(tidy_again ${second} ${samples}/mood-and-sleep.csv --size 1180x820)
add_screen_test(choose_too_many_phone ${second} ${samples}/home-sensors.csv --until choose --press "Kitchen|Kitchen noise|Kitchen light" --size 390x844)
add_screen_test(chosen ${second} ${samples}/house-log.csv --until chart --size 1200x900)
add_screen_test(chosen_phone ${second} ${samples}/house-log.csv --until chart --size 390x844)
add_screen_test(your_data ${second} ${samples}/house-log.csv --until chart --list --size 1200x900)
add_screen_test(dots ${second} ${samples}/house-log.csv --until chart --dots --list --size 1200x900)
add_screen_test(your_data_phone ${second} ${samples}/home-sensors.csv --until chart --list --size 390x844)
# Everything as yes or no, and logging by hand.
set(rows ${second} ${samples}/house-log.csv --until chart)
add_screen_test(yes_no ${rows} --yes-no alike --size 1200x1100)
add_screen_test(yes_no_weather --sample ${weather} --layers cloud,daylight --yes-no alike --size 1210x834 --theme dark)
add_screen_test(yes_no_phone ${rows} --yes-no alike --size 390x1400)
add_screen_test(yes_no_dates ${rows} --yes-no dates --size 1200x900 --theme dark)
add_screen_test(yes_no_rule --sample --layers daylight --yes-no daylight --size 1200x900)
add_screen_test(yes_no_mood_phone --sample --layers daylight --yes-no main --size 390x1400)
add_screen_test(yes_no_alone --sample --yes-no alike --size 390x1100)
# The sizes of an iPad and an iPhone, with what a tap opens.
set(alike --sample ${weather} --layers daylight,cloud --yes-no alike)
add_screen_test(yes_no_ipad ${alike} --size 1210x834 --theme dark)
add_screen_test(yes_no_ipad_days ${alike} --pick 1 --size 1210x834)
add_screen_test(yes_no_upright ${alike} --size 834x1210 --theme dark)
add_screen_test(yes_no_iphone ${alike} --size 390x844 --theme dark)
add_screen_test(yes_no_iphone_days ${alike} --pick 2 --size 390x1900)
add_screen_test(yes_no_small ${alike} --size 320x568)
# On its side, where names and rules have little room.
add_screen_test(yes_no_iphone_wide --sample ${weather} --layers temperature,cloud,daylight --yes-no alike --size 844x700 --theme dark)
add_screen_test(yes_no_iphone_wide_few --sample ${weather} --layers temperature,daylight --yes-no alike --size 740x700)
add_screen_test(yes_no_iphone_wide_dates --sample ${weather} --layers temperature,daylight --yes-no dates --size 740x700)
add_screen_test(yes_no_iphone_long --sample ${weather} --layers temperature,cloud,daylight --yes-no alike --size 390x1400)
add_screen_test(yes_no_dates_phone --sample ${weather} --layers daylight,cloud --yes-no dates --size 390x1300)
add_screen_test(yes_no_help ${alike} --unfold help --size 390x844)
add_screen_test(chart_full --sample ${weather} --layers rain --days 30 --size 1210x834 --theme dark)
add_screen_test(chart_compact --sample ${weather} --layers rain --days 30 --compact --size 1210x834)
add_screen_test(chart_compact_phone --sample --days 7 --compact --size 390x844 --theme dark)
add_screen_test(chart_compact_small --sample --days 7 --compact --size 320x568)
add_screen_test(chart_help --sample --unfold help --size 1210x834)
add_screen_test(weather_failed_ipad --sample --weather ${samples}/house-log.csv --layers temperature --size 1210x834)
# Moods in the user's own groups.
add_screen_test(groups --sample --layers daylight --groups chart --size 1200x900)
add_screen_test(groups_phone --sample --groups chart --size 390x844)
add_screen_test(groups_edit --sample --groups edit --size 900x1100)
add_screen_test(groups_edit_phone --sample --groups edit --size 390x844 --theme dark)
add_screen_test(log_first --new --log= --size 390x844)
add_screen_test(log --new --log Mood=yes,Coffee=no --size 900x1100)
set(many --health ${CMAKE_CURRENT_SOURCE_DIR}/health/many.json --bring-in --ask usual,usual,usual,usual,usual,usual --until chart)
add_screen_test(log_ipad ${many} --log= --size 1210x834 --theme dark)
add_screen_test(log_ipad_upright ${many} --log= --size 834x1210)
add_screen_test(log_phone ${many} --log= --press Everything --size 390x1300)
add_screen_test(log_small ${many} --log= --size 320x568)
add_screen_test(log_agreed ${many} --log= --press "Neutral|Add it here" --size 390x844)
add_screen_test(log_when ${many} --log= --press Now --size 390x844)
set(activities --import ${samples}/activities.csv --accept)
add_screen_test(log_choices ${activities} --log-into Activity --press "Add it here|All" --size 390x844)
add_screen_test(log_chosen ${activities} --log-into Activity --press "Add it here|All|Yoga" --size 390x844)
add_screen_test(log_usual ${activities} --log= --press "Choose|Activity|Done|Running|Add it here" --size 1210x834 --theme dark)
add_screen_test(log_many --sample --log Mood=5 --size 390x1500)
add_screen_test(log_new --new --log= --log-into new --size 390x1100)
add_screen_test(log_level --import ${samples}/mood-and-sleep.csv --accept --log-into Mood --size 390x844)
add_screen_test(log_taps --new --log Mood=yes,Coffee=no --log-into tap --size 390x844 --theme dark)
add_screen_test(chart_phone --sample --size 390x1100)
add_screen_test(logged_chart --new --log Mood=yes,Coffee=no --yes-no alike --size 390x1100)
add_screen_test(log_amount --new --log Coffee=1,Coffee=2 --size 390x844)
set(weight --import ${samples}/weight.csv --accept --entries)
add_screen_test(entries_decades ${weight} --size 390x844 --theme dark)
add_screen_test(entries_decades_ipad ${weight} --size 1210x834 --theme dark)
add_screen_test(entries_go_to ${weight} --press "Go to|2010s|2017" --size 390x844 --theme dark)
add_screen_test(entries_gone_to ${weight} --press "Go to|2010s|2017|May" --size 390x844 --theme dark)
add_screen_test(entries_many ${many} --entries --size 1210x834 --theme dark)
add_screen_test(entries_small ${many} --entries --size 320x568)
add_screen_test(entries_upright ${activities} --entries --press "Go to" --size 834x1210)
add_screen_test(entries --sample --log Mood=5 --entries --size 390x844)
# Medications: the goal first, then taken or not and each dose.
set(doses --import ${samples}/medication.csv)
add_screen_test(goal ${doses} --size 900x1900)
add_screen_test(goal_phone ${doses} --size 390x2600)
add_screen_test(doses_taken ${doses} --accept --size 1200x1500)
add_screen_test(doses_each ${doses} --goal 2 --accept --doses each --size 1200x1700)
add_screen_test(doses_together_phone ${doses} --goal 5 --accept --doses together --size 390x2200 --theme dark)
add_screen_test(doses_open ${doses} --accept --unfold all --size 1210x1700)
add_screen_test(doses_open_phone ${doses} --accept --unfold all --compact --size 390x2400)
add_screen_test(doses_yes_no_each ${doses} --accept --doses each --yes-no alike --size 1210x900 --theme dark)
add_screen_test(doses_yes_no_each_phone ${doses} --accept --doses each --yes-no alike --size 390x1400)
add_screen_test(doses_yes_no ${doses} --accept --yes-no alike --size 1200x1100)
set(after --import ${samples}/mood-after-dose.csv --accept)
add_screen_test(doses_after ${after} --size 1200x2000)
add_screen_test(doses_after_phone ${after} --size 390x2900 --theme dark)
add_screen_test(doses_log ${doses} --accept --log "Medication B=skipped" --size 800x1400)
set(medications --health ${CMAKE_CURRENT_SOURCE_DIR}/health/many.json)
# From memory: under the chart, its own screens, and the one answer that counts it.
set(memory --sample --memory "I have been sleeping well,2025-11-10,2025-12-10,,Sleep|A calm time at work,2025-12-01,2025-12-20,open")
# This one can be counted, because it isn't about something with records.
set(counted --sample --memory "I was less busy,2025-08-15,2025-10-10|A calm time at work,2025-12-01,2025-12-20")
add_screen_test(memory ${memory} --size 1200x1100)
add_screen_test(memory_phone ${memory} --size 390x1400 --theme dark)
add_screen_test(memory_dates ${memory} --layers daylight --yes-no dates --size 1200x1100)
add_screen_test(memory_alike_phone ${memory} --layers daylight --yes-no alike --size 390x1800)
add_screen_test(memory_form ${memory} --memory-step form --size 390x1200)
add_screen_test(memory_one ${memory} --memory-step one --size 390x844)
add_screen_test(memory_question ${counted} --memory-step question --size 390x1000)
add_screen_test(memory_form_ipad ${memory} --memory-step form --size 1210x834 --theme dark)
add_screen_test(memory_form_many ${medications} --bring-in --ask usual,usual,usual --until chart --memory "I slept well,2026-10-01,2026-10-20" --memory-step form --press "Choose from all" --size 390x844)
add_screen_test(memory_one_ipad ${memory} --memory-step one --size 1210x834)
add_screen_test(memory_question_ipad ${counted} --memory-step question --size 1210x834)
add_screen_test(memory_answer ${counted} --memory-step count --size 1200x1100)
add_screen_test(memory_answer_phone ${counted} --memory-step count --size 390x844 --theme dark)
add_screen_test(memory_log ${memory} --log= --size 390x1400)
add_screen_test(memory_manage ${memory} --edit --size 900x1100)
add_screen_test(memory_my_data ${memory} --my-data --size 390x1100)
# The questions of an import, one at a time, and the answers on the chart.
set(everything --health ${CMAKE_CURRENT_SOURCE_DIR}/health/all-kinds.json --bring-in)
add_screen_test(ask_goal ${everything} --ask= --size 390x844)
add_screen_test(ask_good ${everything} --ask usual --size 1210x834)
add_screen_test(ask_groups_phone ${everything} --ask usual,=groups --size 390x1900 --theme dark)
add_screen_test(ask_kinds_phone ${everything} --ask usual,usual --size 390x844)
add_screen_test(ask_done ${everything} --ask usual,usual,usual --until chart --size 1210x834)
add_screen_test(ask_done_answers ${everything} --ask usual,usual,usual --until chart --unfold answers --size 390x844)
add_screen_test(ask_done_phone ${everything} --ask usual,groups,daily --until chart --size 390x1400)
# Many medications to choose from, before and after an import, and the ways to bring data in.
add_screen_test(ask_medication ${medications} --bring-in --ask= --press "Whether a med" --size 1210x834 --theme dark)
add_screen_test(ask_medication_phone ${medications} --bring-in --ask= --press "Whether a med" --size 390x844)
add_screen_test(ask_groups ${everything} --ask usual,=groups --size 1210x1000)
add_screen_test(ask_many --import ${samples}/home-sensors.csv --ask= --press "What goes with some" --size 1210x834)
add_screen_test(import_start ${medications} --new --size 1210x834)
add_screen_test(import_start_phone ${medications} --new --press Medications --size 390x844 --theme dark)
add_screen_test(import_no_health --new --size 1210x834)
add_screen_test(import_no_health_phone --new --size 390x844)
add_screen_test(import_known_file --import ${samples}/house-log.csv --accept --import-page --size 1210x834 --theme dark)
add_screen_test(import_known_health ${medications} --bring-in --ask usual,usual,usual --until chart --import-page --size 1210x834)
# The screen for managing data, with a long list of medications.
set(many --health ${CMAKE_CURRENT_SOURCE_DIR}/health/many.json --bring-in --ask usual,usual,usual,usual,usual,usual --until chart --edit)
add_screen_test(manage_ipad ${many} --size 1210x834 --theme dark)
add_screen_test(manage_upright ${many} --thing Norvadine --turn "archived,archived/A to B" --size 834x1210)
add_screen_test(manage_phone ${many} --size 390x844 --theme dark)
add_screen_test(manage_phone_closed ${many} --turn "measures,current,archived" --size 390x844)
add_screen_test(manage_phone_one ${many} --thing Norvadine --size 390x1000)
add_screen_test(manage_phone_find ${many} --search ol --size 390x844)
add_screen_test(manage_small ${many} --thing Mood --size 320x568)
add_screen_test(manage_nothing_found ${many} --search zzz --size 320x568 --theme dark)
set(list --health ${CMAKE_CURRENT_SOURCE_DIR}/health/many.json --bring-in --ask usual,usual,usual,usual,usual,usual --until chart --list)
add_screen_test(panel_ipad ${list} --size 1210x834 --theme dark)
add_screen_test(panel_upright ${list} --size 834x1210)
add_screen_test(panel_phone ${list} --size 390x844 --theme dark)
add_screen_test(panel_small ${list} --size 320x568)
add_screen_test(panel_wide_phone ${list} --size 844x390)
add_screen_test(panel_search ${list} --search nor --size 390x844)
set(mine --health ${CMAKE_CURRENT_SOURCE_DIR}/health/many.json --bring-in --ask usual,usual,usual,usual,usual,usual --until chart --my-data)
add_screen_test(mine_ipad ${mine} --turn "archived,archived/A to C" --size 1210x834 --theme dark)
add_screen_test(mine_upright ${mine} --size 834x1210)
add_screen_test(mine_phone ${mine} --size 390x844 --theme dark)
add_screen_test(mine_small ${mine} --size 320x568)
add_screen_test(mine_one ${mine} --thing Norvadine --size 390x844)
add_screen_test(mine_search ${mine} --search nor --size 1000x700)
add_screen_test(several_ipad ${many} --several current,measures --size 1210x834 --theme dark)
add_screen_test(several_upright ${many} --several current --size 834x1210)
add_screen_test(several_phone ${many} --several current,measures --size 390x844)
add_screen_test(several_small ${many} --several current,measures --size 320x568 --theme dark)
add_screen_test(several_none ${many} --several= --size 390x844)
add_screen_test(manage_file --import ${samples}/home-sensors.csv --accept --edit --size 1210x834)
add_screen_test(ask_date_phone --import ${samples}/two-dates.csv --ask= --size 390x844)
add_screen_test(ask_many_phone --import ${samples}/home-sensors.csv --ask= --size 390x844)
add_screen_test(ask_many_choose_phone --import ${samples}/home-sensors.csv --ask usual --size 390x844)
add_screen_test(ask_repeats_phone --import ${samples}/spending.csv --ask= --size 390x844)
add_screen_test(ask_changed_phone --import ${samples}/house-log.csv --accept --then ${samples}/house-log-later.csv --ask= --size 390x844)
add_screen_test(ask_nothing_new --import ${samples}/house-log.csv --accept --then ${samples}/house-log.csv --ask= --size 390x844)
add_screen_test(mistakes --import ${samples}/mood-with-mistakes.csv --size 390x844)
add_screen_test(unclear --import ${samples}/unclear-dates.csv --size 390x844)

# Made-up projects that are written as text, such as a long list of them from
# tools/make_projects.py. This turns them into My data for the app.
qt_add_executable(make_data make_data.cpp)
target_link_libraries(make_data PRIVATE app_models)
qt_add_resources(make_data recipes
    PREFIX /recipes
    BASE ${PROJECT_SOURCE_DIR}/recipes
    FILES ${PROJECT_SOURCE_DIR}/recipes/apple-health.json ${PROJECT_SOURCE_DIR}/recipes/guide.txt
)
function(add_data_test name from)
    add_screen_test(${name} ${ARGN})
    add_test(NAME make_${name} COMMAND make_data
        ${CMAKE_CURRENT_SOURCE_DIR}/${from} ${CMAKE_CURRENT_BINARY_DIR}/data-${name})
    set_tests_properties(make_${name} PROPERTIES FIXTURES_SETUP ${name} DEPENDS clear_${name})
endfunction()
# A made-up mood from Apple Health, shown as yes or no.
add_data_test(health_over_time health --open health --over-time --size 1210x834)
add_data_test(health_over_time_phone health --open health --over-time --size 390x1000 --theme dark)
add_data_test(health_yes_no health --open health --size 390x1100)
add_data_test(health_log health --open health --log= --size 390x1000)
add_data_test(health_warning health --open health --log-into Mood --size 390x844)
add_data_test(health_entries health --open health --entries --size 390x844)
add_data_test(health_correct health --open health --entries --press Pleasant --size 390x844)
set(records --health ${CMAKE_CURRENT_SOURCE_DIR}/health/records.json)
add_data_test(health_check health --open health ${records} --check --size 390x1200)
add_data_test(health_check_ipad health --open health ${records} --check --size 1180x820)
add_data_test(health_import health --open health ${records} --import-page --size 390x1000)
# Saving moods there too. The app writes in a copy of the made-up records.
configure_file(health/records.json health-copy.json COPYONLY)
set(copy --health ${CMAKE_CURRENT_BINARY_DIR}/health-copy.json)
add_data_test(health_offer health --open health ${copy} --save-health off --log-into Mood --size 390x844)
add_data_test(health_saves health --open health ${copy} --save-health on --log Mood=Pleasant --log-into Mood --size 390x844)
add_data_test(health_saved health --open health ${copy} --save-health on --log Mood=Pleasant --entries --size 390x844)
add_data_test(health_switch health --open health ${copy} --save-health off --edit --size 390x1400)
set_tests_properties(screen_health_offer screen_health_saves screen_health_saved screen_health_switch PROPERTIES RESOURCE_LOCK health_copy)
# Recipes: the list with a faulty one, what one would change, and after choosing it.
foreach(name list look used edit guide)
    configure_file(recipes/nights.json "recipes-${name}/My recipes/nights.json" COPYONLY)
    configure_file(recipes/faulty.json "recipes-${name}/My recipes/faulty.json" COPYONLY)
    set(recipes_${name} --recipes-folder ${CMAKE_CURRENT_BINARY_DIR}/recipes-${name})
endforeach()
add_data_test(recipes health --open health ${recipes_list} --recipes list --size 900x1300)
add_data_test(recipes_phone health --open health ${recipes_list} --recipes list --size 390x1700 --theme dark)
add_data_test(recipes_ipad health --open health ${recipes_list} --recipes list --size 1210x834 --theme dark)
set_tests_properties(screen_recipes screen_recipes_phone screen_recipes_ipad PROPERTIES RESOURCE_LOCK recipes_list)
add_data_test(recipes_look health --open health ${recipes_look} --recipes "Nights from 8 PM" --size 390x1300)
add_data_test(recipes_used health --open health ${recipes_used} --recipes "=Nights from 8 PM" --size 900x1300)
add_data_test(recipes_edit health --open health ${recipes_edit} --recipes "~Nights from 8 PM" --size 390x2900)
add_data_test(recipes_look_ipad health --open health ${recipes_look} --recipes "Nights from 8 PM" --size 1210x834)
add_data_test(recipes_edit_ipad health --open health ${recipes_edit} --recipes "~Nights from 8 PM" --size 1210x834 --theme dark)
add_data_test(recipes_guide_ipad health --open health ${recipes_guide} --recipes guide --size 1210x834)
add_data_test(recipes_guide health --open health ${recipes_guide} --recipes guide --size 390x2600)
set_tests_properties(screen_recipes_look screen_recipes_look_ipad PROPERTIES RESOURCE_LOCK recipes_look)
set_tests_properties(screen_recipes_edit screen_recipes_edit_ipad PROPERTIES RESOURCE_LOCK recipes_edit)
set_tests_properties(screen_recipes_guide screen_recipes_guide_ipad PROPERTIES RESOURCE_LOCK recipes_guide)
add_data_test(span_new health --open health --log-into span --size 390x844)
add_data_test(span_logged health --open health --log-into Trip,2025-12-01,2025-12-08 --yes-no dates --size 390x1000)
add_data_test(span_over_time health --open health --log-into Trip,2025-12-01,2025-12-08 --over-time --size 1210x900)
add_data_test(health_manage health --open health --edit --size 390x2400)
# My data: what a new project can choose from, all of it, and deleting some.
add_data_test(offered health --new --size 900x1300)
add_data_test(offered_phone health --new --size 390x1500 --theme dark)
add_data_test(my_data health --my-data --size 900x900)
add_data_test(my_data_phone projects --my-data --size 390x844)
add_data_test(delete_data health --my-data --delete Mood --size 900x900)
add_data_test(delete_data_phone health --open health --edit --delete Mood --size 390x844 --theme dark)
add_data_test(list projects --size 1210x834 --theme dark)
add_data_test(list_upright projects --press "•••" --size 834x1210)
add_data_test(list_phone projects --size 390x844)
add_screen_test(list_empty --size 1210x834)
add_screen_test(list_empty_phone --size 320x568 --theme dark)
add_data_test(search_phone projects --search groceries --size 390x844)

# The windows over a page: each on an iPad or an iPhone, with the main button at the right.
set(own --import ${samples}/mood-and-sleep.csv --accept)
add_data_test(window_project projects --press "•••|Edit" --size 1180x820)
add_data_test(window_project_delete projects --press "•••|Delete" --size 390x844)
add_data_test(window_new_phone projects --press "+ New" --size 390x844 --theme dark)
add_screen_test(window_entry ${weight} --press "7" --size 390x844)
add_screen_test(window_entry_delete ${weight} --press "7|Delete this entry" --size 1180x820)
add_screen_test(window_city ${second} ${samples}/house-log.csv --until choose --press "noise|Temperature" --size 1180x820)
add_screen_test(window_problem --import ${samples}/mood-with-mistakes.csv --size 1180x820 --theme dark)
add_screen_test(window_help ${own} --edit --press "?" --size 1180x820)
add_screen_test(window_chart_help ${own} --press "?" --size 390x844)
add_screen_test(window_groups_low --sample --groups edit --size 844x390)
add_data_test(window_source health --open health --edit --press "•••" --size 1180x820)
add_data_test(window_data health --my-data --press Mood --size 390x844)

# A made-up keyboard, drawn in gray. Everything needed has to be in the rest of the window.
set(docked --size 390x844 --keyboard 0,508,390,336)
set(docked_low --size 844x390 --keyboard 0,190,844,200)
set(docked_ipad --size 820x1180 --keyboard 0,780,820,400)
add_screen_test(keyboard_new --press "New project" ${docked})
add_screen_test(keyboard_new_low --press "New project" --type Desc ${docked_low} --theme dark)
add_screen_test(keyboard_new_ipad --press "New project" ${docked_ipad})
add_screen_test(keyboard_gone --press "New project" --size 390x844 --keyboard 0,508,390,336+close)
add_screen_test(keyboard_floats --press "New project" --size 820x1180 --keyboard 440,760,320,260)
add_screen_test(keyboard_bar --press "New project" --size 820x1180 --keyboard 0,1111,820,69)
add_screen_test(keyboard_small --press "New project" --type Desc --size 320x568 --keyboard 0,315,320,253)
add_screen_test(keyboard_log ${medications} --bring-in --ask usual,usual,usual --until chart --log= --press Everything --type Find ${docked})
add_screen_test(keyboard_note --new --log= --log-into new --press "A note" --type Note ${docked})
add_screen_test(keyboard_log_low --new --log= --log-into new --press "A number" --type Unit ${docked_low})
add_screen_test(keyboard_entry ${weight} --press 7 --type Date ${docked})
add_screen_test(keyboard_memory ${memory} --memory-step form --type To ${docked} --theme dark)
add_screen_test(keyboard_list ${list} --type Find ${docked})
add_screen_test(keyboard_list_ipad ${list} --type Find ${docked_ipad})
add_screen_test(keyboard_choose ${second} ${samples}/home-sensors.csv --until choose --type Find ${docked})
add_screen_test(keyboard_manage ${many} --type Find ${docked})
add_screen_test(keyboard_yes --sample ${weather} --layers daylight --yes-no main --type "Name for no" ${docked_ipad})
add_data_test(keyboard_delete health --my-data --delete Mood --type "To go on" ${docked})
add_data_test(keyboard_delete_low health --my-data --delete Mood --type "To go on" ${docked_low})
add_data_test(keyboard_recipe health --open health ${recipes_edit} --recipes "~Nights from 8 PM" --type Name ${docked})
