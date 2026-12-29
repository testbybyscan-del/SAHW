cmake_minimum_required(VERSION 3.16)

project(SAHW VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 5.15 COMPONENTS Core Gui Qml Quick Multimedia REQUIRED)

include(CTest)

add_executable(sahw
    main.cpp
    src/gameengine.cpp
    src/gameengine.h
    src/scenepainter.cpp
    src/scenepainter.h
    src/scene3ditem.cpp
    src/scene3ditem.h
    src/world.h
    resources.qrc
)

target_include_directories(sahw PRIVATE src)
target_link_libraries(sahw PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Qml
    Qt5::Quick
    Qt5::Multimedia
)

if(BUILD_TESTING)
    find_package(Qt5 5.15 COMPONENTS Test REQUIRED)

    add_executable(test_gameengine
        tests/test_gameengine.cpp
        src/gameengine.cpp
        src/gameengine.h
        src/world.h
    )
    target_include_directories(test_gameengine PRIVATE src)
    target_link_libraries(test_gameengine PRIVATE
        Qt5::Core
        Qt5::Gui
        Qt5::Multimedia
        Qt5::Test
    )
    add_test(NAME gameengine COMMAND test_gameengine)
endif()
