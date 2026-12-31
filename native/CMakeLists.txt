cmake_minimum_required(VERSION 3.21)
project(ArecsonDJStudio VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia)
find_package(Threads REQUIRED)

include(FetchContent)
set(MA_ENABLE_ONLY_SPECIFIC_BACKENDS ON CACHE BOOL "" FORCE)
if(ANDROID)
  # Android's native low-latency audio backends. Do not enable desktop APIs.
  set(MA_ENABLE_AAUDIO ON CACHE BOOL "" FORCE)
  set(MA_ENABLE_OPENSL ON CACHE BOOL "" FORCE)
else()
  set(MA_ENABLE_WASAPI ON CACHE BOOL "" FORCE)
  set(MA_ENABLE_ALSA ON CACHE BOOL "" FORCE)
  set(MA_ENABLE_PULSEAUDIO ON CACHE BOOL "" FORCE)
  set(MA_ENABLE_JACK OFF CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(miniaudio
  GIT_REPOSITORY https://github.com/mackron/miniaudio.git
  GIT_TAG 877ea4a7c2601c7b0f2a44e83dfac42e6470fea6
  GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(miniaudio)

if(NOT ANDROID)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(RTMIDI QUIET IMPORTED_TARGET rtmidi)
  endif()
endif()

qt_add_executable(arecson-dj
  src/main.cpp
  src/AudioMixerCore.cpp
  src/AudioMixerCore.h
  src/AudioEngine.cpp
  src/AudioEngine.h
  src/miniaudio_impl.cpp
  src/MainWindow.cpp
  src/MainWindow.h
  src/Deck.cpp
  src/Deck.h
  src/MidiManager.cpp
  src/MidiManager.h
)

target_include_directories(arecson-dj PRIVATE ${miniaudio_SOURCE_DIR})
target_link_libraries(arecson-dj PRIVATE Qt6::Widgets Qt6::Multimedia Threads::Threads)

if(TARGET PkgConfig::RTMIDI)
  target_link_libraries(arecson-dj PRIVATE PkgConfig::RTMIDI)
  target_compile_definitions(arecson-dj PRIVATE ARECSON_HAS_RTMIDI=1)
endif()

if(WIN32)
  target_link_libraries(arecson-dj PRIVATE winmm)
endif()

if(ANDROID)
  set_property(TARGET arecson-dj PROPERTY
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
  set_property(TARGET arecson-dj PROPERTY
    QT_ANDROID_APP_NAME "ARECSON DJ STUDIO")
  set_property(TARGET arecson-dj PROPERTY
    QT_ANDROID_MIN_SDK_VERSION 23)
  set_property(TARGET arecson-dj PROPERTY
    QT_ANDROID_TARGET_SDK_VERSION 35)
else()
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
  set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt6widgets6, libqt6multimedia6, libqt6gui6, libqt6core6t64")
  include(CPack)
endif()

include(CTest)
if(BUILD_TESTING AND NOT ANDROID)
  add_executable(audio-mixer-core-tests
    tests/AudioMixerCoreTests.cpp
    src/AudioMixerCore.cpp
    src/AudioMixerCore.h
  )
  target_include_directories(audio-mixer-core-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  add_test(NAME audio-mixer-core-tests COMMAND audio-mixer-core-tests)
endif()
