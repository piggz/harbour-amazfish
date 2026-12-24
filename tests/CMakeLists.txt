find_package(Qt${QT_MAJOR} REQUIRED COMPONENTS Test QuickTest Qml Quick Positioning Sql)

# C++ unit tests
add_executable(tst_typeconversion cpp/tst_typeconversion.cpp ${CMAKE_SOURCE_DIR}/daemon/src/typeconversion.cpp)
target_include_directories(tst_typeconversion PRIVATE ${CMAKE_SOURCE_DIR}/daemon/src)
target_link_libraries(tst_typeconversion PRIVATE Qt${QT_MAJOR}::Core Qt${QT_MAJOR}::Test)
add_test(NAME tst_typeconversion COMMAND tst_typeconversion)

# QML tests: the components are loaded from the same resources as in the app.
add_executable(tst_qml qml/tst_qml.cpp ${CMAKE_SOURCE_DIR}/ui/platform-${FLAVOR}.qrc ${CMAKE_SOURCE_DIR}/ui/icons.qrc
    ${CMAKE_SOURCE_DIR}/ui/src/datasource.cpp ${CMAKE_SOURCE_DIR}/ui/src/trackloader.cpp
    ${CMAKE_SOURCE_DIR}/ui/src/timeformatter.cpp)
target_compile_definitions(tst_qml PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml" FLAVOR="${FLAVOR}")
target_include_directories(tst_qml PRIVATE ${CMAKE_SOURCE_DIR}/ui/src)
target_link_libraries(tst_qml PRIVATE libamazfish Qt${QT_MAJOR}::Qml Qt${QT_MAJOR}::QuickTest Qt${QT_MAJOR}::Positioning
    Qt${QT_MAJOR}::Sql)
add_test(NAME tst_qml COMMAND tst_qml)

# UI screenshots: the daemon and the app start without a screen, the app opens every page and saves it to
# screenshots/NAME.png. A QML error on any page fails the test. Build with -DDEMO_DEVICE=ON for a connected watch.
# With xvfb-run the app draws with OpenGL (Mesa llvmpipe); the offscreen platform skips shader effects.
find_program(DBUS_RUN_SESSION dbus-run-session)
find_program(XVFB_RUN xvfb-run)
if(XVFB_RUN)
    set(SCREENSHOT_DISPLAY ${XVFB_RUN} -a -s "-screen 0 1440x900x24")
    set(SCREENSHOT_PLATFORM xcb)
else()
    set(SCREENSHOT_DISPLAY "")
    set(SCREENSHOT_PLATFORM offscreen)
endif()

# The screenshot steps on a small QML window: every step passes; a failed expect and a waitfor timeout give exit code 1.
add_executable(tst_steps steps/steps-app.cpp)
target_link_libraries(tst_steps PRIVATE screenshotsteps)
foreach(STEPS steps-pass steps-expect-fails steps-waitfor-fails)
    add_test(NAME tst_${STEPS} COMMAND ${SCREENSHOT_DISPLAY} $<TARGET_FILE:tst_steps>
        ${CMAKE_CURRENT_SOURCE_DIR}/steps/steps.qml)
    set_tests_properties(tst_${STEPS} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "QT_QPA_PLATFORM=${SCREENSHOT_PLATFORM};AMAZFISH_SCREENSHOT_STEPS=${CMAKE_CURRENT_SOURCE_DIR}/steps/${STEPS}.steps;AMAZFISH_SCREENSHOT_DIR=${CMAKE_CURRENT_BINARY_DIR}/steps-shots")
endforeach()
set_tests_properties(tst_steps-expect-fails tst_steps-waitfor-fails PROPERTIES WILL_FAIL TRUE)
add_test(NAME tst_steps-shot-saved COMMAND ${CMAKE_COMMAND} -E md5sum ${CMAKE_CURRENT_BINARY_DIR}/steps-shots/form.png)
set_tests_properties(tst_steps-shot-saved PROPERTIES DEPENDS tst_steps-pass)

if(DBUS_RUN_SESSION)
    # With the KDE desktop style and the Breeze color schemes, the pages look as on Plasma, in light and dark.
    set(SCREENSHOT_THEMES light)
    set(SCREENSHOT_STYLE "")
    if(FLAVOR STREQUAL "kirigami" AND EXISTS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_QML}/org/kde/desktop/qmldir"
        AND EXISTS "/usr/share/color-schemes/BreezeDark.colors")
        set(SCREENSHOT_THEMES light dark)
        set(SCREENSHOT_STYLE "QT_QUICK_CONTROLS_STYLE=org.kde.desktop;")
    endif()
    foreach(THEME ${SCREENSHOT_THEMES})
        if(THEME STREQUAL "dark")
            set(SCREENSHOT_TEST ui_screenshots_dark)
            set(SCREENSHOT_DIR screenshots-dark)
            set(SCREENSHOT_SCHEME BreezeDark)
        else()
            set(SCREENSHOT_TEST ui_screenshots)
            set(SCREENSHOT_DIR screenshots)
            set(SCREENSHOT_SCHEME BreezeLight)
        endif()
        add_test(NAME ${SCREENSHOT_TEST} COMMAND ${SCREENSHOT_DISPLAY} ${DBUS_RUN_SESSION} --
            ${CMAKE_CURRENT_SOURCE_DIR}/run-with-daemon.sh $<TARGET_FILE:harbour-amazfishd> $<TARGET_FILE:harbour-amazfish-ui>)
        set_tests_properties(${SCREENSHOT_TEST} PROPERTIES
            TIMEOUT 180
            ENVIRONMENT "QT_QPA_PLATFORM=${SCREENSHOT_PLATFORM};QSG_RENDER_LOOP=basic;LC_ALL=en_US.UTF-8;${SCREENSHOT_STYLE}AMAZFISH_COLOR_SCHEME=${SCREENSHOT_SCHEME};HOME=${CMAKE_CURRENT_BINARY_DIR}/home;AMAZFISH_SCREENSHOT_STEPS=${CMAKE_CURRENT_SOURCE_DIR}/screenshots.steps;AMAZFISH_SCREENSHOT_DIR=${CMAKE_CURRENT_BINARY_DIR}/${SCREENSHOT_DIR}"
            FAIL_REGULAR_EXPRESSION "is not installed;is not a type;unavailable;ReferenceError;TypeError;Screenshot steps:")
    endforeach()
endif()
