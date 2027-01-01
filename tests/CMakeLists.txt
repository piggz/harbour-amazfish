find_package(Qt${QT_MAJOR} REQUIRED COMPONENTS Test QuickTest Qml Quick Positioning Sql)

# C++ unit tests
add_executable(tst_typeconversion cpp/tst_typeconversion.cpp ${CMAKE_SOURCE_DIR}/daemon/src/typeconversion.cpp)
target_include_directories(tst_typeconversion PRIVATE ${CMAKE_SOURCE_DIR}/daemon/src)
target_link_libraries(tst_typeconversion PRIVATE Qt${QT_MAJOR}::Core Qt${QT_MAJOR}::Test)
add_test(NAME tst_typeconversion COMMAND tst_typeconversion)

find_package(Qt${QT_MAJOR} REQUIRED COMPONENTS Network DBus Xml)
find_package(ZLIB REQUIRED)
add_executable(tst_bangleappinstaller cpp/tst_bangleappinstaller.cpp
    ${CMAKE_SOURCE_DIR}/daemon/src/devices/abstractfirmwareinfo.cpp
    ${CMAKE_SOURCE_DIR}/daemon/src/devices/bangleappinfo.cpp
    ${CMAKE_SOURCE_DIR}/daemon/src/devices/bangleappinstaller.cpp
    ${CMAKE_SOURCE_DIR}/daemon/src/devices/banglefirmwareinfo.cpp)
target_include_directories(tst_bangleappinstaller PRIVATE ${CMAKE_SOURCE_DIR}/daemon/src
    ${CMAKE_SOURCE_DIR}/daemon/src/devices ${CMAKE_SOURCE_DIR})
target_link_libraries(tst_bangleappinstaller PRIVATE Qt${QT_MAJOR}::Core Qt${QT_MAJOR}::Network Qt${QT_MAJOR}::DBus
    Qt${QT_MAJOR}::Xml Qt${QT_MAJOR}::Test ZLIB::ZLIB)
# small zips shaped like the firmware packages of espruino.com
target_compile_definitions(tst_bangleappinstaller PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/cpp/data")
add_test(NAME tst_bangleappinstaller COMMAND tst_bangleappinstaller)

# QML tests: the components are loaded from the same resources as in the app.
add_executable(tst_qml qml/tst_qml.cpp ${CMAKE_SOURCE_DIR}/ui/platform-${FLAVOR}.qrc ${CMAKE_SOURCE_DIR}/ui/icons.qrc
    ${CMAKE_SOURCE_DIR}/ui/src/datasource.cpp ${CMAKE_SOURCE_DIR}/ui/src/trackloader.cpp
    ${CMAKE_SOURCE_DIR}/ui/src/timeformatter.cpp)
target_compile_definitions(tst_qml PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml" FLAVOR="${FLAVOR}")
target_include_directories(tst_qml PRIVATE ${CMAKE_SOURCE_DIR}/ui/src)
target_link_libraries(tst_qml PRIVATE libamazfish Qt${QT_MAJOR}::Qml Qt${QT_MAJOR}::QuickTest Qt${QT_MAJOR}::Positioning
    Qt${QT_MAJOR}::Sql)
add_test(NAME tst_qml COMMAND tst_qml)
