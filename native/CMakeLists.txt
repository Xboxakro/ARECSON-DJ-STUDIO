cmake_minimum_required(VERSION 3.21)
project(ArecsonDJStudio VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(RTMIDI QUIET IMPORTED_TARGET rtmidi)
endif()

qt_add_executable(arecson-dj
  src/main.cpp
  src/MainWindow.cpp
  src/MainWindow.h
  src/Deck.cpp
  src/Deck.h
  src/MidiManager.cpp
  src/MidiManager.h
)

target_link_libraries(arecson-dj PRIVATE Qt6::Widgets Qt6::Multimedia)
if(TARGET PkgConfig::RTMIDI)
  target_link_libraries(arecson-dj PRIVATE PkgConfig::RTMIDI)
  target_compile_definitions(arecson-dj PRIVATE ARECSON_HAS_RTMIDI=1)
endif()

if(WIN32)
  target_link_libraries(arecson-dj PRIVATE winmm)
endif()

install(TARGETS arecson-dj RUNTIME DESTINATION bin)
