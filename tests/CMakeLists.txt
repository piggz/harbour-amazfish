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

# With xvfb-run the app draws with OpenGL (Mesa llvmpipe); the offscreen platform skips shader effects.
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
