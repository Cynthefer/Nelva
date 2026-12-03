cmake_minimum_required(VERSION 3.16)
project(Nelva VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include_directories(${CMAKE_SOURCE_DIR}/include)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PIPEWIRE REQUIRED libpipewire-0.3)

add_executable(nelva
    src/main.cpp
    src/MainWindow.cpp
    include/MainWindow.h
    src/TimelineWidget.cpp
    include/TimelineWidget.h
    src/AudioEngine.cpp
    include/AudioEngine.h
)

target_include_directories(nelva PRIVATE ${PIPEWIRE_INCLUDE_DIRS})
target_link_libraries(nelva PRIVATE 
    Qt6::Core Qt6::Gui Qt6::Widgets 
    ${PIPEWIRE_LIBRARIES}
)