cmake_minimum_required(VERSION 3.19)
project(keymap_ui_prototype LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Svg)

add_executable(keymap_ui_prototype
    main.cpp
    resources.qrc
    buttoninputbox.cpp
    buttoninputbox.hpp
    gamepaddiagram.cpp
    gamepaddiagram.hpp
)

target_include_directories(keymap_ui_prototype PRIVATE ../../src)
target_link_libraries(keymap_ui_prototype PRIVATE Qt6::Core Qt6::Widgets Qt6::Svg)
