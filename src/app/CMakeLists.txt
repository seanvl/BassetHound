qt_add_executable(bassethound
    main.cpp
)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(bassethound
    URI BassetHound
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        Main.qml
        qml/ActionMenu.qml
        qml/AnswerBars.qml
        qml/AnswerPanel.qml
        qml/AskDialog.qml
        qml/Badge.qml
        qml/Card.qml
        qml/CheckPage.qml
        qml/ChartHeader.qml
        qml/ChartHelp.qml
        qml/ChartPage.qml
        qml/ChartPanel.qml
        qml/Chevron.qml
        qml/Choice.qml
        qml/ChoiceSheet.qml
        qml/ChoosePage.qml
        qml/DataButtons.qml
        qml/DateCard.qml
        qml/DoseChoice.qml
        qml/PreviewColumn.qml
        qml/ColumnCard.qml
        qml/Comparison.qml
        qml/CountDialog.qml
        qml/EditDialog.qml
        qml/EntriesPage.qml
        qml/EntryRow.qml
        qml/GoToSheet.qml
        qml/EntryDialog.qml
        qml/EntryInput.qml
        qml/ErrorText.qml
        qml/Field.qml
        qml/Fold.qml
        qml/GroupBar.qml
        qml/GroupCut.qml
        qml/GroupDays.qml
        qml/GroupsDialog.qml
        qml/GroupsEditor.qml
        qml/HealthSaving.qml
        qml/ImportNotice.qml
        qml/ImportPage.qml
        qml/Knob.qml
        qml/LayerDialog.qml
        qml/LayerRow.qml
        qml/LayerRows.qml
        qml/LogPage.qml
        qml/LogTile.qml
        qml/LogThing.qml
        qml/LogWhen.qml
        qml/LongField.qml
        qml/ManageDetails.qml
        qml/ManagePage.qml
        qml/ManageRow.qml
        qml/ManageSeveral.qml
        qml/ManageSource.qml
        qml/MedicationAnswer.qml
        qml/MemoryAnswer.qml
        qml/MemoryForm.qml
        qml/MemoryPage.qml
        qml/MemoryRows.qml
        qml/MemoryTag.qml
        qml/DeleteDataDialog.qml
        qml/MyDataPage.qml
        qml/NewThingCard.qml
        qml/OfferedCard.qml
        qml/PickFrom.qml
        qml/BottomBar.qml
        qml/RecipeRow.qml
        qml/PageTop.qml
        qml/ImportChoice.qml
        qml/HealthCard.qml
        qml/Page.qml
        qml/ProblemDialog.qml
        qml/ProjectRow.qml
        qml/ProjectsPage.qml
        qml/PushButton.qml
        qml/RecipeEditor.qml
        qml/RecipeGuide.qml
        qml/RecipesPage.qml
        qml/Search.qml
        qml/Segments.qml
        qml/ShareBar.qml
        qml/Sheet.qml
        qml/SpanInput.qml
        qml/SwitchRow.qml
        qml/Theme.qml
        qml/Tick.qml
        qml/TickBox.qml
        qml/TidyPage.qml
        qml/Title.qml
        qml/Words.qml
        qml/WizardAnswers.qml
        qml/WizardOption.qml
        qml/WizardPage.qml
        qml/Verdict.qml
        qml/YesNoGroups.qml
        qml/YesNoLegend.qml
        qml/YesNoPanel.qml
        qml/YesNoRows.qml
        qml/YesRuleEditor.qml
    SOURCES
        answertext.cpp answertext.h
        appmodel.cpp appmodel.h
        chartlayer.cpp chartlayer.h
        chartsettings.cpp chartsettings.h
        checkmodel.cpp checkmodel.h
        columnsmodel.cpp columnsmodel.h
        convert.h
        chartlist.cpp chartlist.h
        datalist.cpp datalist.h
        groupsmodel.cpp groupsmodel.h
        healthfile.cpp healthfile.h
        healthreader.h
        healthsaver.cpp healthsaver.h
        healthwriter.h
        importfile.cpp importfile.h
        importtext.cpp importtext.h
        layerlist.cpp layerlist.h
        keyboard.cpp keyboard.h
        layertext.cpp layertext.h
        entrylist.cpp entrylist.h
        loglist.cpp loglist.h
        logmodel.cpp logmodel.h
        longlist.cpp longlist.h
        measurechart.cpp measurechart.h
        medicationtext.cpp medicationtext.h
        memorymodel.cpp memorymodel.h
        memorytext.cpp memorytext.h
        mydatalist.cpp mydatalist.h
        picklist.cpp picklist.h
        mydatamodel.cpp mydatamodel.h
        projectlist.cpp projectlist.h
        projectstore.cpp projectstore.h
        recipefolder.cpp recipefolder.h
        recipes.cpp recipes.h
        recipesmodel.cpp recipesmodel.h
        recipetext.cpp recipetext.h
        sketch.cpp sketch.h
        stripes.cpp stripes.h
        tidymodel.cpp tidymodel.h
        trackpad.cpp trackpad.h
        weatherlookup.cpp weatherlookup.h
        windowedges.h
        wizardmodel.cpp wizardmodel.h
        yesnochart.cpp yesnochart.h
        yesnomodel.cpp yesnomodel.h
        yesnotext.cpp yesnotext.h
)

# The made-up example that opens with one click.
qt_add_resources(bassethound samples
    PREFIX /samples
    BASE ${PROJECT_SOURCE_DIR}/samples
    FILES ${PROJECT_SOURCE_DIR}/samples/mood-and-sleep.csv
)
qt_add_resources(bassethound cities
    PREFIX /data
    BASE ${PROJECT_SOURCE_DIR}/data
    FILES ${PROJECT_SOURCE_DIR}/data/cities.txt
)
# How data from each source is read.
qt_add_resources(bassethound recipes
    PREFIX /recipes
    BASE ${PROJECT_SOURCE_DIR}/recipes
    FILES ${PROJECT_SOURCE_DIR}/recipes/apple-health.json ${PROJECT_SOURCE_DIR}/recipes/guide.txt
)

target_include_directories(bassethound PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(bassethound PRIVATE BASSETHOUND_VERSION="${PROJECT_VERSION}")
target_link_libraries(bassethound PRIVATE basset_engine basset_store Qt6::Gui Qt6::Network Qt6::Quick)

# The health app of the device, where there is one the app can read.
if(IOS)
    enable_language(OBJCXX)
    target_sources(bassethound PRIVATE ios/healthreader.mm ios/healthwriter.mm ios/keyboardwatch.mm)
    set_source_files_properties(ios/healthreader.mm ios/healthwriter.mm ios/keyboardwatch.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_link_libraries(bassethound PRIVATE "-framework HealthKit" "-framework UIKit")
else()
    target_sources(bassethound PRIVATE healthreader_none.cpp)
endif()

# Settings each platform needs. Apple-only settings belong inside this block.
if(APPLE)
    # An app you install on your own iPhone has an ID of its own, so that Apple keeps
    # this one free for the App Store.
    set(BASSETHOUND_ID io.github.seanvl.bassethound CACHE STRING "The app's ID on Apple devices")
    set_target_properties(bassethound PROPERTIES
        MACOSX_BUNDLE ON
        MACOSX_BUNDLE_BUNDLE_NAME "Basset Hound"
        MACOSX_BUNDLE_GUI_IDENTIFIER ${BASSETHOUND_ID}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER ${BASSETHOUND_ID}
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2" # iPhone and iPad
    )
    if(IOS)
        # A version for TestFlight needs a higher number than the one before.
        set(BASSETHOUND_BUILD ${PROJECT_VERSION} CACHE STRING "The number of this build on Apple devices")
        set(icons ${CMAKE_CURRENT_SOURCE_DIR}/ios/Assets.xcassets)
        target_sources(bassethound PRIVATE ${icons})
        set_source_files_properties(${icons} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        # Qt fills in this Info.plist, and Xcode adds the INFOPLIST_KEY lines to it.
        set_target_properties(bassethound PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist.in
            # Xcode takes both numbers from here, and leaves them out if they are missing.
            XCODE_ATTRIBUTE_MARKETING_VERSION ${PROJECT_VERSION}
            XCODE_ATTRIBUTE_CURRENT_PROJECT_VERSION ${BASSETHOUND_BUILD}
            XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
            XCODE_GENERATE_SCHEME ON
            # Only the app goes into an archive, and not the libraries it is made of.
            XCODE_ATTRIBUTE_INSTALL_PATH "$(LOCAL_APPS_DIR)"
            XCODE_ATTRIBUTE_SKIP_INSTALL NO
            XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
            XCODE_ATTRIBUTE_CODE_SIGN_ENTITLEMENTS ${CMAKE_CURRENT_SOURCE_DIR}/ios/BassetHound.entitlements
            XCODE_ATTRIBUTE_GENERATE_INFOPLIST_FILE YES
            XCODE_ATTRIBUTE_INFOPLIST_KEY_NSHealthUpdateUsageDescription
                "Basset Hound can save the moods you log in it to Apple Health, if you turn that on. Health may sync them through iCloud, and apps you allow in Health can read them."
            XCODE_ATTRIBUTE_INFOPLIST_KEY_NSHealthShareUsageDescription
                "Basset Hound shows your mood, sleep, steps and medications on a chart, next to your other records. It does not send what it reads anywhere."
        )
    endif()
elseif(WIN32)
    set_target_properties(bassethound PROPERTIES WIN32_EXECUTABLE ON)
endif()

include(GNUInstallDirs)
install(TARGETS bassethound
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
