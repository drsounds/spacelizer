cmake_minimum_required(VERSION 3.22)
project(Spacelizer VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  # Nothing to install besides the plugin itself.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8 /MP)
endif()

include(cmake/Dependencies.cmake)

# The app has the same file in it already, from iPlug2, and then takes nothing from this one.
add_library(rtmidi STATIC ${sdks}/RTMidi/RtMidi.cpp)
target_include_directories(rtmidi SYSTEM PUBLIC ${sdks}/RTMidi)
if(WIN32)
  target_compile_definitions(rtmidi PRIVATE __WINDOWS_MM__)
  target_link_libraries(rtmidi PUBLIC winmm)
elseif(APPLE)
  target_compile_definitions(rtmidi PRIVATE __MACOSX_CORE__)
  target_link_libraries(rtmidi PUBLIC "-framework CoreMIDI" "-framework CoreAudio" "-framework CoreFoundation")
else()
  target_compile_definitions(rtmidi PRIVATE __LINUX_ALSA__)
  target_link_libraries(rtmidi PUBLIC asound)
endif()

# --- What doesn't need a plugin host: grains and MIDI ports ---

add_library(spacelizer-core STATIC
  src/engine/Cloud.cpp
  src/engine/Harmony.cpp
  src/midi/MidiDevices.cpp
  src/midi/SystemPort.cpp
)
find_package(Threads REQUIRED)
target_link_libraries(spacelizer-core PUBLIC rtmidi Threads::Threads)
if(WIN32)
  target_compile_definitions(spacelizer-core PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
if(MSVC)
  target_compile_options(spacelizer-core PRIVATE /W4)
else()
  target_compile_options(spacelizer-core PRIVATE -Wall -Wextra)
endif()

# --- Tests ---

enable_testing()
foreach(name cloud midi)
  add_executable(${name}-test tests/${name}_test.cpp)
  target_link_libraries(${name}-test PRIVATE spacelizer-core)
  add_test(NAME ${name} COMMAND ${name}-test)
endforeach()

# --- The plugin ---

option(SPACELIZER_PLUGIN "Build the plugin, not only what the tests need" ON)
if(SPACELIZER_PLUGIN)
  set(IPLUG_DEPLOY_PLUGINS OFF CACHE BOOL "Copy built plugins to where hosts look for them")
  include(${IPLUG2_DIR}/iPlug2.cmake)
  find_package(iPlug2 REQUIRED)

  iplug_add_plugin(${PROJECT_NAME}
    FORMATS APP VST3 CLAP
    SOURCES
      config.h
      resources/resource.h
      src/plugin/Params.cpp
      src/plugin/Spacelizer.cpp
      src/ui/Controls.cpp
      src/ui/Editor.cpp
      src/ui/Stage.cpp
    RESOURCES
      resources/fonts/BarlowCondensed-Medium.ttf
      resources/fonts/BarlowCondensed-SemiBold.ttf
    LINK spacelizer-core
  )
  # They share a name, so their import libraries would overwrite each other in a parallel build.
  foreach(format vst3 clap)
    set_target_properties(${PROJECT_NAME}-${format} PROPERTIES ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/${format})
  endforeach()
  if(NOT WIN32)
    # The app's windows and menu elsewhere, for working on the plugin there: those of an example do.
    foreach(file main.rc_mac_dlg main.rc_mac_menu)
      configure_file(${IPLUG2_DIR}/Examples/IPlugMidiEffect/resources/${file} ${CMAKE_BINARY_DIR}/app/resources/${file} COPYONLY)
    endforeach()
    target_include_directories(${PROJECT_NAME}-app PRIVATE ${CMAKE_BINARY_DIR}/app)
  endif()
endif()

# --- What is handed out: cmake --install <build> --prefix <folder> ---

if(SPACELIZER_PLUGIN)
  install(DIRECTORY ${CMAKE_BINARY_DIR}/out/${PROJECT_NAME}.vst3 DESTINATION . USE_SOURCE_PERMISSIONS)
  install(PROGRAMS ${CMAKE_BINARY_DIR}/out/${PROJECT_NAME}.clap DESTINATION .)
  install(PROGRAMS $<TARGET_FILE:${PROJECT_NAME}-app> DESTINATION .)
  install(FILES installer/README.txt DESTINATION .)
  install(FILES ../LICENSE DESTINATION . RENAME LICENSE.txt)
  install(FILES resources/licenses/THIRD-PARTY.txt DESTINATION licenses)
  install(FILES resources/fonts/OFL.txt DESTINATION licenses RENAME BarlowCondensed.txt)
  foreach(pair
      "iPlug2|${IPLUG2_DIR}/LICENSE.txt"
      "NanoVG|${IPLUG2_DIR}/Dependencies/IGraphics/NanoVG/LICENSE.txt"
      "NanoSVG|${IPLUG2_DIR}/Dependencies/IGraphics/NanoSVG/LICENSE.txt"
      "RtAudio|${IPLUG2_DIR}/Dependencies/IPlug/RTAudio/LICENSE"
      "VST3-SDK|${sdks}/VST3_SDK/pluginterfaces/LICENSE.txt"
      "CLAP|${sdks}/CLAP_SDK/LICENSE"
      "CLAP-helpers|${sdks}/CLAP_HELPERS/LICENSE")
    string(REPLACE "|" ";" pair "${pair}")
    list(GET pair 0 name)
    list(GET pair 1 file)
    install(FILES ${file} DESTINATION licenses RENAME ${name}.txt)
  endforeach()
endif()
