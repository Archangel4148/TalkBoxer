cmake_minimum_required(VERSION 3.22)

# A release tag passes -DTALKBOX_VERSION=1.2.3. Local builds stay on 0.1.0.
set(TALKBOX_VERSION "0.1.0" CACHE STRING "Version embedded in talkbox-ui")

project(talkbox
    VERSION ${TALKBOX_VERSION}
    DESCRIPTION "Talkbox controller bridge and instrument host"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

option(TALKBOX_BUILD_UI "Build the Talkbox window. The first configure fetches JUCE." ON)

# Portable core. No JUCE, serial, or audio backends, so the protocol and
# routing tests run on a machine that does not have the talkbox attached.
add_library(talkbox-core
    src/talkbox/src/MidiEvent.cpp
    src/talkbox/src/FirmwareProtocolParser.cpp
    src/talkbox/src/MidiRouter.cpp
    src/talkbox/src/MidiSafety.cpp
    src/talkbox/src/MidiSession.cpp
    src/talkbox/src/Esp32Pump.cpp
    src/talkbox/src/ShortMessage.cpp
    src/talkbox/src/KeyboardFeed.cpp
    src/talkbox/src/InstrumentQueue.cpp)
target_link_libraries(talkbox-core PUBLIC Threads::Threads)
target_include_directories(talkbox-core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/talkbox/include)
target_compile_features(talkbox-core PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(talkbox-core PRIVATE /W4 /permissive-)
else()
    target_compile_options(talkbox-core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(talkbox-decode tools/decode/main.cpp)
target_link_libraries(talkbox-decode PRIVATE talkbox-core)
if(MSVC)
    target_compile_options(talkbox-decode PRIVATE /W4 /permissive-)
else()
    target_compile_options(talkbox-decode PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(talkbox-host
    src/host/SerialPort.cpp
    src/host/MidiDevices.cpp)
target_link_libraries(talkbox-host PUBLIC talkbox-core)
if(WIN32)
    target_link_libraries(talkbox-host PUBLIC winmm)
else()
    find_package(ALSA REQUIRED)
    target_link_libraries(talkbox-host PUBLIC ALSA::ALSA)
endif()
target_include_directories(talkbox-host
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/host)
if(MSVC)
    target_compile_options(talkbox-host PRIVATE /W4 /permissive-)
else()
    target_compile_options(talkbox-host PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(talkbox-tests
    tests/main.cpp
    tests/parser_tests.cpp
    tests/router_tests.cpp
    tests/safety_tests.cpp
    tests/format_tests.cpp
    tests/session_tests.cpp
    tests/pump_tests.cpp
    tests/short_message_tests.cpp
    tests/keyboard_feed_tests.cpp
    tests/single_port_tests.cpp
    tests/queue_tests.cpp)
target_link_libraries(talkbox-tests PRIVATE talkbox-core)
target_include_directories(talkbox-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
if(MSVC)
    target_compile_options(talkbox-tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(talkbox-tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(talkbox tools/bridge/main.cpp)
target_link_libraries(talkbox PRIVATE talkbox-host)
if(MSVC)
    target_compile_options(talkbox PRIVATE /W4 /permissive-)
else()
    target_compile_options(talkbox PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(talkbox-host-tests
    tests/main.cpp
    tests/serial_port_tests.cpp
    tests/midi_port_tests.cpp)
target_link_libraries(talkbox-host-tests PRIVATE talkbox-host)
target_include_directories(talkbox-host-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
if(MSVC)
    target_compile_options(talkbox-host-tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(talkbox-host-tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME talkbox-tests COMMAND talkbox-tests)
add_test(NAME talkbox-host-tests COMMAND talkbox-host-tests)

if(TALKBOX_BUILD_UI)
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.8
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)

    # OUTPUT_NAME stays talkbox-ui so it does not collide with the console
    # talkbox executable on a case-insensitive Windows disk. The title bar
    # still says TalkBoxer.
    juce_add_gui_app(talkbox-ui
        PRODUCT_NAME "TalkBoxer"
        VERSION ${PROJECT_VERSION}
        COMPANY_NAME "TalkBoxer"
        BUNDLE_ID app.talkbox
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/icons/talkbox.png"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE)
    juce_add_binary_data(talkbox-ui-assets SOURCES src/ui/icons/talkbox.png)
    set_target_properties(talkbox-ui PROPERTIES OUTPUT_NAME "talkbox-ui")

    target_sources(talkbox-ui PRIVATE
        src/ui/AppIcon.cpp
        src/ui/Main.cpp
        src/ui/MainComponent.cpp
        src/ui/BridgeController.cpp
        src/ui/TalkboxLookAndFeel.cpp
        src/ui/Palette.cpp
        src/ui/UserSettings.cpp
        src/ui/Widgets.cpp
        src/ui/Tabs.cpp
        src/ui/SettingsPage.cpp
        src/ui/InstrumentHost.cpp)
    target_include_directories(talkbox-ui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/ui)
    target_compile_definitions(talkbox-ui PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_VST=0
        JUCE_PLUGINHOST_AU=0
        JUCE_PLUGINHOST_LV2=0
        JUCE_ASIO=0
        JUCE_JACK=0)
    if(WIN32)
        target_compile_definitions(talkbox-ui PRIVATE
            JUCE_WASAPI=1
            JUCE_WASAPI_EXCLUSIVE=0
            JUCE_DIRECTSOUND=0
            JUCE_ALSA=0)
    else()
        target_compile_definitions(talkbox-ui PRIVATE
            JUCE_ALSA=1
            JUCE_WASAPI=0)
    endif()
    target_link_libraries(talkbox-ui PRIVATE
        talkbox-host
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_devices
        juce::juce_gui_basics
        juce::juce_recommended_config_flags
        talkbox-ui-assets)
    if(MSVC)
        target_compile_options(talkbox-ui PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(talkbox-ui PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()
