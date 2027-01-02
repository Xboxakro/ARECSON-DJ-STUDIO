cmake_minimum_required(VERSION 3.21)
project(ArecsonDJStudio VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia Network)
find_package(Threads REQUIRED)

include(FetchContent)
set(MA_ENABLE_ONLY_SPECIFIC_BACKENDS ON CACHE BOOL "" FORCE)
set(MA_ENABLE_WASAPI ON CACHE BOOL "" FORCE)
set(MA_ENABLE_ALSA ON CACHE BOOL "" FORCE)
set(MA_ENABLE_PULSEAUDIO ON CACHE BOOL "" FORCE)
set(MA_ENABLE_JACK OFF CACHE BOOL "" FORCE)
FetchContent_Declare(miniaudio
  GIT_REPOSITORY https://github.com/mackron/miniaudio.git
  GIT_TAG 877ea4a7c2601c7b0f2a44e83dfac42e6470fea6
  GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(miniaudio)
# RtMidi is used on Linux. Windows uses the native WinMM backend below,
# avoiding a prebuilt RtMidi package silently taking precedence over WinMM.
if(NOT WIN32)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(RTMIDI QUIET IMPORTED_TARGET rtmidi)
  endif()
endif()

qt_add_executable(arecson-dj
  src/main.cpp
  src/AudioMixerCore.cpp
  src/AudioMixerCore.h
  src/AcidSynthCore.cpp
  src/AcidSynthCore.h
  src/AudioEngine.cpp
  src/AudioEngine.h
  src/miniaudio_impl.cpp
  src/MainWindow.cpp
  src/MainWindow.h
  src/WaveformWidget.cpp
  src/WaveformWidget.h
  src/Deck.cpp
  src/Deck.h
  src/MidiManager.cpp
  src/MidiManager.h
  resources/guide.qrc
  resources/branding.qrc
  resources/midi.qrc
)

target_include_directories(arecson-dj PRIVATE ${miniaudio_SOURCE_DIR})
target_link_libraries(arecson-dj PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::Network Threads::Threads)
if(TARGET PkgConfig::RTMIDI)
  target_link_libraries(arecson-dj PRIVATE PkgConfig::RTMIDI)
  target_compile_definitions(arecson-dj PRIVATE ARECSON_HAS_RTMIDI=1)
endif()

if(WIN32)
  # MidiManager uses the native Windows Multimedia MIDI API on Windows.
  target_link_libraries(arecson-dj PRIVATE winmm)
endif()

install(TARGETS arecson-dj
  RUNTIME DESTINATION bin
  BUNDLE DESTINATION .
)

include(InstallRequiredSystemLibraries)
set(CPACK_PACKAGE_NAME "arecson-dj-studio")
set(CPACK_PACKAGE_VENDOR "ARECSON")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Native DJ software for ARECSON and Numark Party Mix Live")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_CONTACT "ARECSON")
set(CPACK_GENERATOR "DEB")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "ARECSON")
set(CPACK_DEBIAN_PACKAGE_SECTION "sound")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_GENERATE_SHLIBS ON)
include(CPack)

include(CTest)
if(BUILD_TESTING)
  add_executable(audio-mixer-core-tests
    tests/AudioMixerCoreTests.cpp
    src/AudioMixerCore.cpp
    src/AudioMixerCore.h
    src/AcidSynthCore.cpp
    src/AcidSynthCore.h
  )
  target_include_directories(audio-mixer-core-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  add_test(NAME audio-mixer-core-tests COMMAND audio-mixer-core-tests)
endif()
