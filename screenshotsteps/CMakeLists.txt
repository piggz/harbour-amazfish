# Runs UI test steps from a file in a running Qt Quick app, see screenshotsteps.h.
add_library(screenshotsteps STATIC screenshotsteps.cpp screenshotsteps.h)

find_package(Qt${QT_MAJOR} REQUIRED COMPONENTS Quick)

target_include_directories(screenshotsteps PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(screenshotsteps PUBLIC Qt${QT_MAJOR}::Quick)
