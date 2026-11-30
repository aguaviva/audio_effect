cmake_minimum_required(VERSION 3.16)
project(audio_effect LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)

if(EMSCRIPTEN)
  option(AUDIO_EFFECT_BUILD_TESTS "Build headless graph unit tests" OFF)
else()
  option(AUDIO_EFFECT_BUILD_TESTS "Build headless graph unit tests" OFF)
  find_package(OpenGL REQUIRED)
  find_package(glfw3 CONFIG QUIET)
endif()
if(NOT EMSCRIPTEN AND NOT glfw3_FOUND)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(GLFW3 REQUIRED glfw3)
  else()
    find_path(GLFW_INCLUDE_DIR GLFW/glfw3.h)
    find_library(GLFW_LIBRARY NAMES glfw glfw3)
    if(NOT GLFW_INCLUDE_DIR OR NOT GLFW_LIBRARY)
      message(FATAL_ERROR "GLFW not found. Install glfw3 / libglfw3-dev.")
    endif()
  endif()
endif()
if(NOT EMSCRIPTEN)
  include(ExternalProject)
  find_package(Threads REQUIRED)
  set(FLUIDSYNTH_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fluidsynth")
  set(FLUIDSYNTH_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/third_party/fluidsynth-build")
  file(MAKE_DIRECTORY "${FLUIDSYNTH_BUILD_DIR}/include")
  set(FLUIDSYNTH_CMAKE_ARGS
    -DBUILD_SHARED_LIBS:BOOL=OFF
    -DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}
    -Denable-alsa:BOOL=OFF
    -Denable-aufile:BOOL=OFF
    -Denable-dbus:BOOL=OFF
    -Denable-jack:BOOL=OFF
    -Denable-ladspa:BOOL=OFF
    -Denable-libsndfile:BOOL=OFF
    -Denable-midishare:BOOL=OFF
    -Denable-native-dls:BOOL=OFF
    -Denable-network:BOOL=OFF
    -Denable-oboe:BOOL=OFF
    -Denable-openmp:BOOL=OFF
    -Denable-opensles:BOOL=OFF
    -Denable-oss:BOOL=OFF
    -Denable-pipewire:BOOL=OFF
    -Denable-pulseaudio:BOOL=OFF
    -Denable-readline:BOOL=OFF
    -Denable-sdl3:BOOL=OFF
    -Denable-signalsmith:BOOL=OFF
    -Denable-systemd:BOOL=OFF)
  if(APPLE)
    list(APPEND FLUIDSYNTH_CMAKE_ARGS
      -Denable-coreaudio:BOOL=OFF
      -Denable-coremidi:BOOL=OFF
      -Denable-framework:BOOL=OFF)
  elseif(WIN32)
    list(APPEND FLUIDSYNTH_CMAKE_ARGS
      -Denable-dsound:BOOL=OFF
      -Denable-wasapi:BOOL=OFF
      -Denable-waveout:BOOL=OFF
      -Denable-winmidi:BOOL=OFF)
  endif()

  if(CMAKE_CONFIGURATION_TYPES)
    if(WIN32)
      set(FLUIDSYNTH_LIBRARY_NAME libfluidsynth-3.lib)
    else()
      set(FLUIDSYNTH_LIBRARY_NAME libfluidsynth.a)
    endif()
    set(FLUIDSYNTH_BUILD_COMMAND
      ${CMAKE_COMMAND} --build <BINARY_DIR> --config $<CONFIG> --target libfluidsynth)
    set(FLUIDSYNTH_LIBRARY
      "${FLUIDSYNTH_BUILD_DIR}/src/$<CONFIG>/${FLUIDSYNTH_LIBRARY_NAME}")
    set(FLUIDSYNTH_BYPRODUCTS)
    foreach(config Debug Release RelWithDebInfo MinSizeRel)
      list(APPEND FLUIDSYNTH_BYPRODUCTS
        "${FLUIDSYNTH_BUILD_DIR}/src/${config}/${FLUIDSYNTH_LIBRARY_NAME}")
    endforeach()
  else()
    if(WIN32)
      set(FLUIDSYNTH_LIBRARY "${FLUIDSYNTH_BUILD_DIR}/src/libfluidsynth-3.lib")
    else()
      set(FLUIDSYNTH_LIBRARY "${FLUIDSYNTH_BUILD_DIR}/src/libfluidsynth.a")
    endif()
    set(FLUIDSYNTH_BUILD_COMMAND
      ${CMAKE_COMMAND} --build <BINARY_DIR> --target libfluidsynth)
    set(FLUIDSYNTH_BYPRODUCTS "${FLUIDSYNTH_LIBRARY}")
  endif()
  ExternalProject_Add(fluidsynth_external
    SOURCE_DIR "${FLUIDSYNTH_SOURCE_DIR}"
    BINARY_DIR "${FLUIDSYNTH_BUILD_DIR}"
    UPDATE_COMMAND ""
    CMAKE_ARGS ${FLUIDSYNTH_CMAKE_ARGS}
    BUILD_COMMAND ${FLUIDSYNTH_BUILD_COMMAND}
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS ${FLUIDSYNTH_BYPRODUCTS}
  )
  add_library(FluidSynth::FluidSynth STATIC IMPORTED GLOBAL)
  set_target_properties(FluidSynth::FluidSynth PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${FLUIDSYNTH_BUILD_DIR}/include;${FLUIDSYNTH_SOURCE_DIR}/include"
    INTERFACE_LINK_LIBRARIES Threads::Threads)
  if(CMAKE_CONFIGURATION_TYPES)
    set_target_properties(FluidSynth::FluidSynth PROPERTIES
      IMPORTED_CONFIGURATIONS "DEBUG;RELEASE;RELWITHDEBINFO;MINSIZEREL"
      IMPORTED_LOCATION_DEBUG "${FLUIDSYNTH_BUILD_DIR}/src/Debug/${FLUIDSYNTH_LIBRARY_NAME}"
      IMPORTED_LOCATION_RELEASE "${FLUIDSYNTH_BUILD_DIR}/src/Release/${FLUIDSYNTH_LIBRARY_NAME}"
      IMPORTED_LOCATION_RELWITHDEBINFO "${FLUIDSYNTH_BUILD_DIR}/src/RelWithDebInfo/${FLUIDSYNTH_LIBRARY_NAME}"
      IMPORTED_LOCATION_MINSIZEREL "${FLUIDSYNTH_BUILD_DIR}/src/MinSizeRel/${FLUIDSYNTH_LIBRARY_NAME}")
  else()
    set_target_properties(FluidSynth::FluidSynth PROPERTIES
      IMPORTED_LOCATION "${FLUIDSYNTH_LIBRARY}")
  endif()
endif()

add_library(imgui STATIC
  third_party/imgui/imgui.cpp
  third_party/imgui/imgui_draw.cpp
  third_party/imgui/imgui_tables.cpp
  third_party/imgui/imgui_widgets.cpp
  third_party/imgui/backends/imgui_impl_glfw.cpp
  third_party/imgui/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC
  third_party/imgui
  third_party/imgui/backends
)
if(EMSCRIPTEN)
  target_compile_options(imgui PRIVATE --use-port=contrib.glfw3)
elseif(TARGET glfw)
  target_link_libraries(imgui PRIVATE glfw)
elseif(TARGET glfw3)
  target_link_libraries(imgui PRIVATE glfw3)
elseif(GLFW3_FOUND)
  target_include_directories(imgui PRIVATE ${GLFW3_INCLUDE_DIRS})
else()
  target_include_directories(imgui PRIVATE ${GLFW_INCLUDE_DIR})
endif()

add_library(imnodes STATIC third_party/imnodes/imnodes.cpp)
target_include_directories(imnodes PUBLIC third_party/imnodes)
target_link_libraries(imnodes PUBLIC imgui)

add_library(miniaudio STATIC third_party/miniaudio/miniaudio.c)
target_include_directories(miniaudio PUBLIC third_party/miniaudio)
target_compile_definitions(miniaudio PUBLIC MA_NO_MP3 MA_NO_FLAC)

add_library(simplemidi STATIC
  third_party/simplemidi/src/midi.cpp
  third_party/simplemidi/src/misc.cpp
  third_party/simplemidi/apps/Player/inst-piano.cpp
)
target_include_directories(simplemidi PUBLIC
  third_party/simplemidi/src
  third_party/simplemidi/apps/Player
)

set(AUDIO_EFFECT_SOURCES
  src/main.cpp
  src/audio/pipeline.cpp
  src/audio/audio_devices.cpp
  src/graph/audio_graph.cpp
  src/graph/graph_io.cpp
  src/graph/graph_processor.cpp
  src/graph/node_registry.cpp
  src/ui/node_editor_ui.cpp
  src/ui/file_picker.cpp
  src/ui/message_box.cpp
  src/ui/piano_roll.cpp
  src/ui/timeline.cpp
  src/dsp/preamp.cpp
  src/dsp/dynamic_high_pass_filter.cpp
  src/dsp/dynamic_low_pass_filter.cpp
  src/dsp/echo_effect.cpp
  src/dsp/guitar_pedals.cpp
  src/dsp/valve_compressor.cpp
  src/dsp/noise_gate.cpp
  src/dsp/eq_three_band.cpp
  src/dsp/simple_reverb.cpp
  src/dsp/agc.cpp
  src/dsp/wav_recorder.cpp
  src/dsp/wav_player.cpp
  src/dsp/wav_generator.cpp
  src/dsp/audio_input.cpp
  src/dsp/audio_output.cpp
  src/dsp/chord_generator.cpp
  src/dsp/gen_midi.cpp
  src/dsp/white_noise.cpp
  src/dsp/transport.cpp
  src/dsp/clip_player.cpp
  src/dsp/midi_sequencer.cpp
  src/audio/sink_clock.cpp
  src/model/tempo_grid.cpp
  src/model/waveform_peaks.cpp
  src/model/container_wav.cpp
  src/model/clip_arrangement_wav.cpp
  src/model/clip_arrangement_midi.cpp
  src/model/clip_clipboard_wav.cpp
  src/model/clip_clipboard_midi.cpp
  src/model/clip_snap.cpp
  src/model/midi_import.cpp
  src/ui/transport_controls.cpp
  src/ui/tempo_controls.cpp
  src/ui/timeline_wav_lane.cpp
  src/ui/timeline_note_lane.cpp
  src/ui/timeline_band_lane.cpp
  src/ui/timeline_group.cpp
  src/ui/clip_lane_editor.cpp
  src/nodes/multi_wav_generator.cpp
  src/graph/legacy_patch.cpp
  src/dsp/dry_wet_mix.cpp
  src/dsp/vu_meter.cpp
  src/dsp/oscilloscope.cpp
  src/dsp/spectrum.cpp
  src/dsp/pitch_detector_module.cpp
  src/dsp/mixer.cpp
)
if(NOT EMSCRIPTEN)
  list(APPEND AUDIO_EFFECT_SOURCES
    src/dsp/midi_clip_player.cpp
    src/ui/midi_clip_lane_editor.cpp
    src/nodes/multi_midi_generator.cpp
  )
endif()

add_executable(audio_effect_gui ${AUDIO_EFFECT_SOURCES})
target_link_libraries(audio_effect_gui PRIVATE imgui imnodes miniaudio simplemidi)
if(NOT EMSCRIPTEN)
  target_link_libraries(audio_effect_gui PRIVATE FluidSynth::FluidSynth)
  add_dependencies(audio_effect_gui fluidsynth_external)
endif()

target_include_directories(audio_effect_gui PRIVATE
  src
  src/graph
  src/dsp
  src/audio
  src/ui
  third_party/imgui-filebrowser
)

if(MSVC)
  target_compile_options(audio_effect_gui PRIVATE /W3)
else()
  target_compile_options(audio_effect_gui PRIVATE -Wall -Wextra)
endif()

if(EMSCRIPTEN)
  # Patches are preloaded under /assets and the working directory is /, so relative paths
  # resolve. WAVs are not bundled: the WAV Player uploads them from the user's machine.
  set(EMSCRIPTEN_FLAGS --use-port=contrib.glfw3)
  target_compile_options(audio_effect_gui PRIVATE ${EMSCRIPTEN_FLAGS})
  target_link_options(audio_effect_gui PRIVATE ${EMSCRIPTEN_FLAGS}
    -sUSE_WEBGL2=1 -sMAX_WEBGL_VERSION=2 -sALLOW_MEMORY_GROWTH=1
    --preload-file ${CMAKE_SOURCE_DIR}/assets/patches@/assets/patches
    --shell-file ${CMAKE_SOURCE_DIR}/third_party/imgui/examples/libs/emscripten/shell_minimal.html)
  set_target_properties(audio_effect_gui PROPERTIES SUFFIX ".html")
  set_source_files_properties(third_party/miniaudio/miniaudio.c PROPERTIES
    COMPILE_OPTIONS -Wno-unused-parameter) # miniaudio's Web Audio backend
elseif(TARGET glfw)
  target_link_libraries(audio_effect_gui PRIVATE OpenGL::GL glfw)
elseif(TARGET glfw3)
  target_link_libraries(audio_effect_gui PRIVATE OpenGL::GL glfw3)
elseif(GLFW3_FOUND)
  target_include_directories(audio_effect_gui PRIVATE ${GLFW3_INCLUDE_DIRS})
  target_link_libraries(audio_effect_gui PRIVATE OpenGL::GL ${GLFW3_LIBRARIES})
else()
  target_include_directories(audio_effect_gui PRIVATE ${GLFW_INCLUDE_DIR})
  target_link_libraries(audio_effect_gui PRIVATE OpenGL::GL ${GLFW_LIBRARY})
endif()

if(WIN32)
  target_link_libraries(audio_effect_gui PRIVATE gdi32 user32 shell32 ole32)
elseif(APPLE)
  find_library(COCOA_LIBRARY Cocoa REQUIRED)
  find_library(IOKIT_LIBRARY IOKit REQUIRED)
  find_library(COREVIDEO_LIBRARY CoreVideo REQUIRED)
  target_link_libraries(audio_effect_gui PRIVATE ${COCOA_LIBRARY} ${IOKIT_LIBRARY} ${COREVIDEO_LIBRARY})
elseif(NOT EMSCRIPTEN)
  # miniaudio loads ALSA/Pulse/JACK via dlopen; only pthread/m/dl are required.
  target_link_libraries(audio_effect_gui PRIVATE Threads::Threads dl m)
endif()

if(AUDIO_EFFECT_BUILD_TESTS)
  set(TEST_SOURCES
    tests/test_main.cpp
    tests/test_node_registry.cpp
    tests/test_chord_catalog.cpp
    tests/test_audio_graph.cpp
    tests/test_graph_io.cpp
    tests/test_graph_processor.cpp
    tests/test_pitch_detector.cpp
    tests/test_new_nodes.cpp
    src/graph/audio_graph.cpp
    src/graph/graph_io.cpp
    src/graph/graph_processor.cpp
    src/graph/node_registry.cpp
    src/dsp/preamp.cpp
    src/dsp/dynamic_high_pass_filter.cpp
    src/dsp/dynamic_low_pass_filter.cpp
    src/dsp/echo_effect.cpp
    src/dsp/guitar_pedals.cpp
    src/dsp/valve_compressor.cpp
    src/dsp/noise_gate.cpp
    src/dsp/eq_three_band.cpp
    src/dsp/simple_reverb.cpp
    src/dsp/agc.cpp
    src/dsp/wav_recorder.cpp
    src/dsp/wav_player.cpp
    src/dsp/wav_generator.cpp
    src/ui/file_picker.cpp
    src/ui/message_box.cpp
    src/ui/piano_roll.cpp
    src/ui/timeline.cpp
    src/dsp/audio_input.cpp
    src/dsp/audio_output.cpp
    src/dsp/chord_generator.cpp
    src/dsp/gen_midi.cpp
    src/dsp/white_noise.cpp
    src/dsp/transport.cpp
    src/dsp/clip_player.cpp
    src/dsp/midi_sequencer.cpp
    src/audio/sink_clock.cpp
    src/model/tempo_grid.cpp
    src/model/waveform_peaks.cpp
    src/model/container_wav.cpp
    src/model/clip_arrangement.cpp
    src/model/clip_clipboard.cpp
    src/model/clip_snap.cpp
    src/model/midi_import.cpp
    src/model/clip_arrangement_midi.cpp
    src/model/clip_clipboard_midi.cpp
    src/ui/transport_controls.cpp
    src/ui/tempo_controls.cpp
    src/ui/timeline_wav_lane.cpp
    src/ui/timeline_note_lane.cpp
    src/ui/timeline_band_lane.cpp
    src/ui/timeline_group.cpp
    src/ui/clip_lane_editor.cpp
    src/nodes/multi_wav_generator.cpp
    src/graph/legacy_patch.cpp
    src/dsp/dry_wet_mix.cpp
    src/dsp/vu_meter.cpp
    src/dsp/oscilloscope.cpp
    src/dsp/spectrum.cpp
    src/dsp/pitch_detector_module.cpp
    src/dsp/mixer.cpp
  )
  if(NOT EMSCRIPTEN)
    list(APPEND TEST_SOURCES
      src/dsp/midi_clip_player.cpp
      src/ui/midi_clip_lane_editor.cpp
      src/nodes/multi_midi_generator.cpp
    )
  endif()
  add_executable(graph_tests ${TEST_SOURCES})
  target_link_libraries(graph_tests PRIVATE imgui imnodes miniaudio simplemidi)
  if(NOT EMSCRIPTEN)
    target_link_libraries(graph_tests PRIVATE FluidSynth::FluidSynth)
    add_dependencies(graph_tests fluidsynth_external)
  endif()
  target_include_directories(graph_tests PRIVATE
    src src/graph src/dsp src/audio tests third_party/imgui-filebrowser)
  if(NOT MSVC)
    target_compile_options(graph_tests PRIVATE -Wall -Wextra)
  endif()
  if(UNIX AND NOT APPLE)
    target_link_libraries(graph_tests PRIVATE Threads::Threads dl m)
  endif()
  enable_testing()
  add_test(NAME graph_tests COMMAND graph_tests)
  set_tests_properties(graph_tests PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()
