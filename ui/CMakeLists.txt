option(DISABLE_SYSTEMD "Disable systemd support" OFF)

if (DISABLE_SYSTEMD)
    add_definitions(-DDISABLE_SYSTEMD)
endif()

set(o2_WITH_KEYCHAIN OFF CACHE BOOL "keychain store" FORCE)
add_subdirectory(o2)

file(GLOB TS_FILES translations/*.ts)

if(FLAVOR STREQUAL "uuitk")
    add_definitions(-DTRANSLATION_FOLDER="./share/harbour-amazfish-ui/translations")
else()
    add_definitions(-DTRANSLATION_FOLDER="${CMAKE_INSTALL_FULL_DATAROOTDIR}/harbour-amazfish-ui/translations")
endif()

list(APPEND RESOURCES amazfish.qrc)
list(APPEND RESOURCES icons.qrc)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/platform-${FLAVOR}.qrc")
    list(APPEND RESOURCES "platform-${FLAVOR}.qrc")
else()
    message(WARNING "Resource file 'platform-${FLAVOR}.qrc' not found. Proceeding without it.")
endif()

set(SOURCES
    ./src/dataproviderfactory.cpp
    ./src/datasource.cpp
    ./src/activitysleepdatasource.cpp
    ./src/sportsdatamodel.cpp
    ./src/sportsmetamodel.cpp
    ./src/paimodel.cpp
    ./src/timeformatter.cpp
    ./src/harbour-amazfish-ui.cpp
    ./src/trackloader.cpp
    ./src/daemoninterface.cpp
)

set(HEADERS
    ./src/dataproviderfactory.h
    ./src/datasource.h
    ./src/activitysleepdatasource.h
    ./src/sportsdatamodel.h
    ./src/sportsmetamodel.h
    ./src/paimodel.h
    ./src/timeformatter.h
    ./src/trackloader.h
    ./src/daemoninterface.h
)

add_executable(harbour-amazfish-ui
  ${SOURCES}
  ${HEADERS}
  ${RESOURCES}
  ${TS_FILES}
)

find_package(Qt${QT_MAJOR} COMPONENTS Gui Widgets Quick Positioning Sql REQUIRED)

target_compile_options(harbour-amazfish-ui PRIVATE -Wall -Wextra -Wpedantic)

if(QT_MAJOR EQUAL 6)
    qt6_add_translation(QM_FILES ${TS_FILES})
else()
    QT5_ADD_TRANSLATION(QM_FILES ${TS_FILES})
endif()
add_custom_target(ui_translations DEPENDS ${QM_FILES})
add_dependencies(harbour-amazfish-ui ui_translations)

if(QT_MAJOR EQUAL 6)
    qt6_create_translation(QT_FILES "${CMAKE_SOURCE_DIR}"
        OPTIONS "-no-obsolete")
else()
    QT5_CREATE_TRANSLATION(QT_FILES "${CMAKE_SOURCE_DIR}"
        OPTIONS "-no-obsolete")
endif()

install(FILES ${QM_FILES}
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/harbour-amazfish-ui/translations")

install(TARGETS harbour-amazfish-ui RUNTIME
        DESTINATION ${CMAKE_INSTALL_BINDIR})

target_include_directories(harbour-amazfish-ui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_compile_definitions(harbour-amazfish-ui
  PRIVATE $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:QT_QML_DEBUG>)

target_link_libraries(harbour-amazfish-ui
  PRIVATE 
  libamazfish libwatchfish qble screenshotsteps
  Qt${QT_MAJOR}::Core Qt${QT_MAJOR}::Widgets Qt${QT_MAJOR}::Quick Qt${QT_MAJOR}::Positioning Qt${QT_MAJOR}::Sql
  o2
  ${SAILFISH_LDFLAGS}
)

if(FLAVOR STREQUAL "silica")
    target_include_directories(harbour-amazfish-ui PRIVATE
        $<BUILD_INTERFACE:
        ${SAILFISH_INCLUDE_DIRS}
        >)
endif()

install(FILES "harbour-amazfish-ui.desktop"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/applications")


if(FLAVOR STREQUAL "uuitk")

install(FILES "icons/172x172-ubports/harbour-amazfish-ui.png"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/172x172/apps")

else()

install(FILES "icons/108x108/harbour-amazfish-ui.png"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/108x108/apps")


install(FILES "icons/172x172/harbour-amazfish-ui.png"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/172x172/apps")

install(FILES "icons/128x128/harbour-amazfish-ui.png"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/128x128/apps")

install(FILES "icons/86x86/harbour-amazfish-ui.png"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/86x86/apps")

install(FILES "icons/scalable/harbour-amazfish-ui.svg"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps")

endif()

install(FILES "harbour-amazfish-ui.appdata.xml"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/metainfo")

file(WRITE "${CMAKE_BINARY_DIR}/QtCreatorDeployment.txt"
    "${CMAKE_INSTALL_PREFIX}\n${CMAKE_BINARY_DIR}/harbour-amazfish-ui:bin\n")
