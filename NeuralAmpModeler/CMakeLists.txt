include(${IPLUG2_DIR}/iPlug2.cmake)
find_package(Threads REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(NAM_IR_SOURCES AdaptiveIR.cpp
  third_party/fftconvolver/FFTConvolver.cpp third_party/fftconvolver/AudioFFT.cpp
  third_party/fftconvolver/Utilities.cpp)
set(NAM_IR_DEFINES)
option(NAM_USE_ACCELERATE_FFT "Use Apple Accelerate for cabinet IR FFTs on macOS" ${APPLE})
if(NAM_USE_ACCELERATE_FFT)
  if(NOT APPLE)
    message(FATAL_ERROR "NAM_USE_ACCELERATE_FFT requires macOS")
  endif()
  set_property(SOURCE third_party/fftconvolver/AudioFFT.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS AUDIOFFT_APPLE_ACCELERATE)
endif()
if(CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|amd64|x86_64|x64")
  list(APPEND NAM_IR_DEFINES FFTCONVOLVER_USE_SSE)
endif()
add_executable(nam-ir-tests ../tests/adaptive_ir_tests.cpp ${NAM_IR_SOURCES}
  ../AudioDSPTools/dsp/dsp.cpp ../AudioDSPTools/dsp/ImpulseResponse.cpp ../AudioDSPTools/dsp/wav.cpp)
target_include_directories(nam-ir-tests PRIVATE . ../eigen)
target_compile_features(nam-ir-tests PRIVATE cxx_std_20)
target_compile_definitions(nam-ir-tests PRIVATE NOMINMAX EIGEN_RUNTIME_NO_MALLOC ${NAM_IR_DEFINES})
if(NAM_USE_ACCELERATE_FFT)
  target_link_libraries(nam-ir-tests PRIVATE "-framework Accelerate")
endif()
if(MSVC)
  target_compile_options(nam-ir-tests PRIVATE /UNDEBUG)
else()
  target_compile_options(nam-ir-tests PRIVATE -UNDEBUG)
endif()
add_test(NAME ir-convolution COMMAND nam-ir-tests)
set_tests_properties(ir-convolution PROPERTIES TIMEOUT 60)
add_executable(nam-library-tests ../tests/library_tests.cpp CaptureLibrary.cpp ../iPlug2/WDL/sha.cpp)
add_executable(nam-outboard-audition ../tests/outboard_audition.cpp
  ../AudioDSPTools/dsp/dsp.cpp ../AudioDSPTools/dsp/RecursiveLinearFilter.cpp)
target_include_directories(nam-outboard-audition PRIVATE .)
target_compile_features(nam-outboard-audition PRIVATE cxx_std_20)
target_compile_definitions(nam-outboard-audition PRIVATE NOMINMAX)
target_include_directories(nam-library-tests PRIVATE . ../NeuralAmpModelerCore/Dependencies/nlohmann
  ../iPlug2/IPlug ../iPlug2/WDL ../iPlug2/IGraphics ../iPlug2/Dependencies/IGraphics/NanoSVG/src)
target_compile_features(nam-library-tests PRIVATE cxx_std_20)
target_compile_definitions(nam-library-tests PRIVATE NOMINMAX)
target_link_libraries(nam-library-tests PRIVATE Threads::Threads)
if(MSVC)
  target_compile_options(nam-library-tests PRIVATE /UNDEBUG)
else()
  target_compile_options(nam-library-tests PRIVATE -UNDEBUG)
endif()
add_test(NAME capture-library COMMAND nam-library-tests)
set_tests_properties(capture-library PROPERTIES TIMEOUT 30)
add_executable(nam-wav-tests ../tests/wav_tests.cpp ../AudioDSPTools/dsp/wav.cpp)
target_compile_features(nam-wav-tests PRIVATE cxx_std_20)
option(NAM_WAV_ASAN "Enable AddressSanitizer for the focused WAV decoder tests" OFF)
if(MSVC)
  target_compile_options(nam-wav-tests PRIVATE /UNDEBUG)
  if(NAM_WAV_ASAN)
    target_compile_options(nam-wav-tests PRIVATE /fsanitize=address /Zi)
    target_link_options(nam-wav-tests PRIVATE /INCREMENTAL:NO /DEBUG)
  endif()
else()
  target_compile_options(nam-wav-tests PRIVATE -UNDEBUG)
  if(NAM_WAV_ASAN)
    target_compile_options(nam-wav-tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(nam-wav-tests PRIVATE -fsanitize=address,undefined)
  endif()
endif()
add_test(NAME wav-decoder COMMAND nam-wav-tests "${CMAKE_CURRENT_BINARY_DIR}/wav-fixtures")
set_tests_properties(wav-decoder PROPERTIES TIMEOUT 30)
add_executable(nam-resampling-tests ../tests/resampling_tests.cpp)
target_include_directories(nam-resampling-tests PRIVATE ../iPlug2/IPlug ../iPlug2/WDL)
target_compile_features(nam-resampling-tests PRIVATE cxx_std_20)
target_compile_definitions(nam-resampling-tests PRIVATE NOMINMAX DEBUG_TIGHT_ALLOC)
option(NAM_RESAMPLING_ASAN "Enable sanitizers for the focused resampler tests" OFF)
if(MSVC)
  target_compile_options(nam-resampling-tests PRIVATE /UNDEBUG)
  if(NAM_RESAMPLING_ASAN)
    target_compile_options(nam-resampling-tests PRIVATE /fsanitize=address /Zi)
    target_link_options(nam-resampling-tests PRIVATE /INCREMENTAL:NO /DEBUG)
  endif()
else()
  target_compile_options(nam-resampling-tests PRIVATE -UNDEBUG)
  if(NAM_RESAMPLING_ASAN)
    target_compile_options(nam-resampling-tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(nam-resampling-tests PRIVATE -fsanitize=address,undefined)
  endif()
endif()
add_test(NAME resampling COMMAND nam-resampling-tests)
set_tests_properties(resampling PROPERTIES TIMEOUT 30)
# NAM uses IGraphics only. Avoid configuring iPlug2's optional WebView SDK.
add_library(iPlug2::Extras::IWebViewControl INTERFACE IMPORTED)
find_package(iPlug2 REQUIRED)
set(NAM_FORMATS "CLAP;VST3" CACHE STRING "Plugin formats to build")
foreach(format IN LISTS NAM_FORMATS)
  if(format STREQUAL "CLAP" AND NOT IPLUG2_CLAP_SUPPORTED)
    message(FATAL_ERROR "CLAP SDK/helpers missing. See docs/build.md.")
  endif()
  if(format STREQUAL "VST3" AND NOT IPLUG2_VST3_SUPPORTED)
    message(FATAL_ERROR "VST3 SDK missing. See docs/build.md.")
  endif()
endforeach()
file(GLOB NAM_CORE_SOURCES CONFIGURE_DEPENDS
  "../NeuralAmpModelerCore/NAM/*.cpp" "../NeuralAmpModelerCore/NAM/wavenet/*.cpp"
  "../NeuralAmpModelerCore/NAM/standard/a2/*.cpp")
add_executable(nam-capture-profile EXCLUDE_FROM_ALL ../scripts/capture-profile.cpp ${NAM_CORE_SOURCES})
target_include_directories(nam-capture-profile PRIVATE ../eigen ../NeuralAmpModelerCore
  ../NeuralAmpModelerCore/NAM ../NeuralAmpModelerCore/Dependencies/nlohmann)
target_link_libraries(nam-capture-profile PRIVATE nam_a2::nam_core)
target_compile_features(nam-capture-profile PRIVATE cxx_std_20)
target_compile_definitions(nam-capture-profile PRIVATE NOMINMAX NAM_ENABLE_A2_FAST)
add_executable(nam-ir-profile EXCLUDE_FROM_ALL ../scripts/ir-profile.cpp ../AudioDSPTools/dsp/wav.cpp
  third_party/fftconvolver/AudioFFT.cpp)
target_include_directories(nam-ir-profile PRIVATE . ../AudioDSPTools/dsp ../NeuralAmpModelerCore/Dependencies/nlohmann)
target_compile_features(nam-ir-profile PRIVATE cxx_std_20)
target_compile_definitions(nam-ir-profile PRIVATE NOMINMAX)
if(APPLE)
  target_link_libraries(nam-ir-profile PRIVATE "-framework Accelerate")
endif()
add_dependencies(nam-library-tests nam-ir-profile)
add_test(NAME ir-profile COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/ir_profile_tests.py"
  "$<TARGET_FILE:nam-ir-profile>")
set_tests_properties(ir-profile PROPERTIES TIMEOUT 30 LABELS "library")
file(GLOB NAM_RESOURCES CONFIGURE_DEPENDS "resources/fonts/*.ttf")
list(APPEND NAM_RESOURCES "${PROJECT_SOURCE_DIR}/ThirdPartyNotices.txt")
configure_file("${PROJECT_SOURCE_DIR}/ThirdPartyNotices.txt" "${CMAKE_BINARY_DIR}/out/ThirdPartyNotices.txt" COPYONLY)
set(NAM_PLATFORM_SOURCES)
if(UNIX AND NOT APPLE)
  set(NAM_EMBEDDED_FONT "${CMAKE_BINARY_DIR}/generated/EmbeddedFont.cpp")
  set(NAM_FONT "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/Roboto-Regular.ttf")
  add_custom_command(OUTPUT "${NAM_EMBEDDED_FONT}"
    COMMAND "${CMAKE_COMMAND}" -DOUTPUT=${NAM_EMBEDDED_FONT} -DNAMESPACE=embedded_font
      "-DFILES=Roboto=${NAM_FONT}" -P "${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake"
    DEPENDS "${NAM_FONT}" "${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake"
    COMMENT "Embedding the editor font" VERBATIM)
  list(APPEND NAM_PLATFORM_SOURCES "${NAM_EMBEDDED_FONT}")
endif()
foreach(dependency CLAP_SDK CLAP_HELPERS VST3_SDK)
  if(dependency STREQUAL "VST3_SDK")
    set(license_name LICENSE.txt)
  else()
    set(license_name LICENSE)
  endif()
  set(license "${IPLUG2_DIR}/Dependencies/IPlug/${dependency}/${license_name}")
  if(EXISTS "${license}")
    set(copy "${CMAKE_BINARY_DIR}/out/notices/${dependency}-LICENSE.txt")
    configure_file("${license}" "${copy}" COPYONLY)
    list(APPEND NAM_RESOURCES "${copy}")
  endif()
endforeach()
set(NAM_STAGE_TEST_SOURCES
  ../tests/stage_tests.cpp
  ../tests/stage_tests_core.cpp
  ../tests/stage_tests_dynamics.cpp
  ../tests/stage_tests_drives.cpp
  ../tests/stage_tests_eq.cpp
  ../tests/stage_tests_delays.cpp
  ../tests/stage_tests_reverbs.cpp
  ../tests/stage_tests_mod_pitch.cpp
  ../tests/stage_tests_clicks_trails.cpp
  ../tests/NeonParity.cpp)
add_executable(nam-stage-tests ${NAM_STAGE_TEST_SOURCES} ${NAM_CORE_SOURCES} ${NAM_IR_SOURCES}
  ../AudioDSPTools/dsp/dsp.cpp ../AudioDSPTools/dsp/RecursiveLinearFilter.cpp
  ../AudioDSPTools/dsp/ImpulseResponse.cpp ../AudioDSPTools/dsp/wav.cpp)
target_include_directories(nam-stage-tests PRIVATE . ../eigen ../NeuralAmpModelerCore
  ../NeuralAmpModelerCore/Dependencies/nlohmann ../iPlug2/IPlug ../iPlug2/WDL)
target_link_libraries(nam-stage-tests PRIVATE nam_a2::nam_core Threads::Threads)
target_compile_features(nam-stage-tests PRIVATE cxx_std_20)
target_compile_definitions(nam-stage-tests PRIVATE NAM_ENABLE_A2_FAST EIGEN_RUNTIME_NO_MALLOC NOMINMAX ${NAM_IR_DEFINES})
if(APPLE)
  target_link_libraries(nam-stage-tests PRIVATE "-framework Accelerate")
endif()
if(MSVC)
  target_compile_options(nam-stage-tests PRIVATE /UNDEBUG)
else()
  target_compile_options(nam-stage-tests PRIVATE -UNDEBUG)
endif()
set(NAM_STAGE_DOMAINS core dynamics drives eq delays reverbs mod-pitch clicks-trails)
set(NAM_STAGE_DOMAIN_TESTS)
foreach(domain IN LISTS NAM_STAGE_DOMAINS)
  add_test(NAME stages-${domain} COMMAND nam-stage-tests "${CMAKE_SOURCE_DIR}" --domain ${domain})
  list(APPEND NAM_STAGE_DOMAIN_TESTS stages-${domain})
endforeach()
add_executable(nam-aliasing-tests ../tests/aliasing_tests.cpp ${NAM_CORE_SOURCES} ${NAM_IR_SOURCES}
  ../AudioDSPTools/dsp/dsp.cpp ../AudioDSPTools/dsp/RecursiveLinearFilter.cpp
  ../AudioDSPTools/dsp/ImpulseResponse.cpp ../AudioDSPTools/dsp/wav.cpp)
target_include_directories(nam-aliasing-tests PRIVATE . ../eigen ../NeuralAmpModelerCore
  ../NeuralAmpModelerCore/Dependencies/nlohmann ../iPlug2/IPlug ../iPlug2/WDL)
target_link_libraries(nam-aliasing-tests PRIVATE nam_a2::nam_core)
target_compile_features(nam-aliasing-tests PRIVATE cxx_std_20)
target_compile_definitions(nam-aliasing-tests PRIVATE NAM_ENABLE_A2_FAST EIGEN_RUNTIME_NO_MALLOC NOMINMAX ${NAM_IR_DEFINES})
if(APPLE)
  target_link_libraries(nam-aliasing-tests PRIVATE "-framework Accelerate")
endif()
if(MSVC)
  target_compile_options(nam-aliasing-tests PRIVATE /UNDEBUG)
else()
  target_compile_options(nam-aliasing-tests PRIVATE -UNDEBUG)
endif()
add_test(NAME aliasing COMMAND nam-aliasing-tests "${CMAKE_SOURCE_DIR}")
set_tests_properties(aliasing PROPERTIES TIMEOUT 180)
if(TARGET iPlug2::CLAP AND IPLUG2_CLAP_SUPPORTED)
  add_executable(nam-clap-smoke ../tests/clap_smoke.cpp CaptureLibrary.cpp ../iPlug2/WDL/sha.cpp)
  if(WIN32)
    target_link_libraries(nam-clap-smoke PRIVATE shell32)
  elseif(UNIX AND NOT APPLE)
    find_package(X11 REQUIRED)
    target_link_libraries(nam-clap-smoke PRIVATE X11::X11 X11::Xtst)
  endif()
  option(NAM_BUILD_PERFORMANCE_TESTS "Build the on-demand FX CPU/deadline report host" OFF)
  if(NAM_BUILD_PERFORMANCE_TESTS)
    # Explicit build/run only: never part of ALL or CTest/CI.
    add_executable(nam-fx-performance EXCLUDE_FROM_ALL ../tests/fx_performance.cpp)
    target_include_directories(nam-fx-performance PRIVATE ${CLAP_SDK_DIR}/include
      ../NeuralAmpModelerCore/Dependencies/nlohmann ../eigen)
    target_compile_features(nam-fx-performance PRIVATE cxx_std_20)
    target_compile_definitions(nam-fx-performance PRIVATE NOMINMAX NAM_ENABLE_A2_FAST)
    if(UNIX AND NOT APPLE)
      target_link_libraries(nam-fx-performance PRIVATE dl)
    endif()
  endif()
  # A/B audit of the NAM capture path against the official NeuralAmpModelerPlugin
  # shell. It needs an external reference binary, so it runs only when
  # -DNAM_REFERENCE_CLAP=<path> is set (see docs/build.md#tests).
  add_executable(nam-reference-parity ../tests/nam_parity.cpp)
  target_include_directories(nam-reference-parity PRIVATE ${CLAP_SDK_DIR}/include .
    ../NeuralAmpModelerCore/Dependencies/nlohmann ../iPlug2/IPlug ../iPlug2/WDL)
  target_compile_features(nam-reference-parity PRIVATE cxx_std_20)
  target_compile_definitions(nam-reference-parity PRIVATE NOMINMAX)
  if(UNIX AND NOT APPLE)
    target_link_libraries(nam-reference-parity PRIVATE dl)
  endif()
  set(NAM_REFERENCE_CLAP "" CACHE FILEPATH
    "Official NeuralAmpModelerPlugin CLAP binary used by the reference-parity test")
  if(NAM_REFERENCE_CLAP AND EXISTS "${NAM_REFERENCE_CLAP}")
    set(NAM_REFERENCE_MODELS
      "${CMAKE_SOURCE_DIR}/NeuralAmpModelerCore/example_models/wavenet.nam"
      "${CMAKE_SOURCE_DIR}/NeuralAmpModelerCore/example_models/lstm.nam"
      "${CMAKE_SOURCE_DIR}/NeuralAmpModelerCore/example_models/A2.nam")
    set(NAM_REFERENCE_MODEL_ARGS "")
    foreach(model IN LISTS NAM_REFERENCE_MODELS)
      if(EXISTS "${model}")
        list(APPEND NAM_REFERENCE_MODEL_ARGS --model "${model}")
      endif()
    endforeach()
    if(NAM_REFERENCE_MODEL_ARGS)
      add_test(NAME reference-parity COMMAND nam-reference-parity
        --grid "$<TARGET_FILE:nam-grid-clap>" --reference "${NAM_REFERENCE_CLAP}"
        ${NAM_REFERENCE_MODEL_ARGS} --rate 48000 --rate 44100 --buffer 128 --buffer 512)
      set_tests_properties(reference-parity PROPERTIES TIMEOUT 1800)
      # Both shells accept +20 dB at input and output; verify the hot path too.
      add_test(NAME reference-parity-hot COMMAND nam-reference-parity
        --grid "$<TARGET_FILE:nam-grid-clap>" --reference "${NAM_REFERENCE_CLAP}"
        ${NAM_REFERENCE_MODEL_ARGS} --input-db 20 --output-db 20
        --rate 48000 --rate 44100 --buffer 128 --buffer 512)
      set_tests_properties(reference-parity-hot PROPERTIES TIMEOUT 1800)
      # Gateway's Slim default is its smallest submodel; Grid calls that A2 Lite.
      set(NAM_REFERENCE_A2 "${CMAKE_SOURCE_DIR}/NeuralAmpModelerCore/example_models/A2.nam")
      if(EXISTS "${NAM_REFERENCE_A2}")
        add_test(NAME reference-parity-lite COMMAND nam-reference-parity
          --grid "$<TARGET_FILE:nam-grid-clap>" --reference "${NAM_REFERENCE_CLAP}"
          --model "${NAM_REFERENCE_A2}" --lite --rate 48000 --rate 44100 --buffer 128 --buffer 512)
        set_tests_properties(reference-parity-lite PROPERTIES TIMEOUT 1800)
      endif()
    endif()
  endif()
  add_executable(nam-fx-audition ../tests/fx_audition.cpp)
  # Explicit build/run only: regenerates the README screenshots (docs/screenshots).
  if(WIN32)
    add_executable(nam-readme-gallery EXCLUDE_FROM_ALL ../tests/readme_gallery.cpp CaptureLibrary.cpp ../iPlug2/WDL/sha.cpp)
    target_include_directories(nam-readme-gallery PRIVATE . ${CLAP_SDK_DIR}/include ../NeuralAmpModelerCore/Dependencies/nlohmann
      ../iPlug2/IPlug ../iPlug2/WDL ../iPlug2/IGraphics ../iPlug2/Dependencies/IGraphics/NanoSVG/src)
    target_compile_features(nam-readme-gallery PRIVATE cxx_std_20)
    target_compile_definitions(nam-readme-gallery PRIVATE NOMINMAX)
    target_compile_options(nam-readme-gallery PRIVATE /UNDEBUG)
    target_link_libraries(nam-readme-gallery PRIVATE user32 gdi32 opengl32 shell32 ole32)
  elseif(APPLE)
    add_executable(nam-readme-gallery EXCLUDE_FROM_ALL ../tests/readme_gallery.cpp ../tests/MacEditorCapture.mm
      CaptureLibrary.cpp ../iPlug2/WDL/sha.cpp)
    target_include_directories(nam-readme-gallery PRIVATE . ${CLAP_SDK_DIR}/include ../NeuralAmpModelerCore/Dependencies/nlohmann
      ../iPlug2/IPlug ../iPlug2/WDL ../iPlug2/IGraphics ../iPlug2/Dependencies/IGraphics/NanoSVG/src)
    target_compile_features(nam-readme-gallery PRIVATE cxx_std_20)
    target_compile_options(nam-readme-gallery PRIVATE -UNDEBUG $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
    target_link_libraries(nam-readme-gallery PRIVATE "-framework Cocoa" "-framework Metal" "-framework QuartzCore"
      "-framework ImageIO")
  endif()
  add_executable(nam-tuner-tests ../tests/tuner_clap.cpp)
  add_executable(nam-parameter-contract ../tests/parameter_contract.cpp)
  if(WIN32 AND "VST3" IN_LIST NAM_FORMATS)
    add_executable(nam-vst3-parameter-contract ../tests/vst3_parameter_contract.cpp)
    target_include_directories(nam-vst3-parameter-contract PRIVATE ${VST3_SDK_DIR}
      ../NeuralAmpModelerCore/Dependencies/nlohmann)
    target_compile_features(nam-vst3-parameter-contract PRIVATE cxx_std_20)
    target_compile_definitions(nam-vst3-parameter-contract PRIVATE NOMINMAX RELEASE)
    target_compile_options(nam-vst3-parameter-contract PRIVATE /UNDEBUG)
    add_executable(nam-vst3-denormal-probe ../tests/vst3_denormal_probe.cpp)
    target_include_directories(nam-vst3-denormal-probe PRIVATE ${VST3_SDK_DIR})
    target_compile_features(nam-vst3-denormal-probe PRIVATE cxx_std_20)
    target_compile_definitions(nam-vst3-denormal-probe PRIVATE NOMINMAX RELEASE)
    target_compile_options(nam-vst3-denormal-probe PRIVATE /UNDEBUG)
    add_dependencies(nam-parameter-contract nam-vst3-parameter-contract nam-vst3-denormal-probe)
    add_executable(nam-editor-host-tests ../tests/editor_host.cpp)
    target_include_directories(nam-editor-host-tests PRIVATE ${VST3_SDK_DIR} ${CLAP_SDK_DIR}/include
      ../NeuralAmpModelerCore/Dependencies/nlohmann)
    target_compile_features(nam-editor-host-tests PRIVATE cxx_std_20)
    target_compile_definitions(nam-editor-host-tests PRIVATE NOMINMAX RELEASE)
    target_compile_options(nam-editor-host-tests PRIVATE /UNDEBUG)
    target_link_libraries(nam-editor-host-tests PRIVATE user32 gdi32 opengl32 comctl32)
    add_dependencies(nam-parameter-contract nam-editor-host-tests)
  endif()
  foreach(test_target nam-clap-smoke nam-fx-audition nam-tuner-tests nam-parameter-contract)
    target_include_directories(${test_target} PRIVATE ${CLAP_SDK_DIR}/include ../eigen
      ../NeuralAmpModelerCore/Dependencies/nlohmann)
    target_compile_features(${test_target} PRIVATE cxx_std_20)
    target_compile_definitions(${test_target} PRIVATE NOMINMAX NAM_ENABLE_A2_FAST)
    if(MSVC)
      target_compile_options(${test_target} PRIVATE /UNDEBUG)
    else()
      target_compile_options(${test_target} PRIVATE -UNDEBUG)
    endif()
    if(UNIX AND NOT APPLE)
      target_link_libraries(${test_target} PRIVATE dl)
    endif()
  endforeach()
endif()
iplug_add_plugin(nam-grid
  FORMATS ${NAM_FORMATS}
  SOURCES NeuralAmpModeler.cpp NeuralAmpModeler.h CaptureLibrary.cpp ../iPlug2/WDL/sha.cpp ${NAM_CORE_SOURCES} ${NAM_IR_SOURCES}
    ${NAM_PLATFORM_SOURCES}
    ../AudioDSPTools/dsp/dsp.cpp ../AudioDSPTools/dsp/ImpulseResponse.cpp
    ../AudioDSPTools/dsp/RecursiveLinearFilter.cpp ../AudioDSPTools/dsp/wav.cpp
  RESOURCES ${NAM_RESOURCES}
  # MIDI input only retriggers modulation; no VST3 MIDI-CC proxy parameters (see config.h).
  DEFINES NAM_ENABLE_A2_FAST GRAYED_ALPHA=0.5f VST3_NUM_CC_CHANS=0 ${NAM_IR_DEFINES})
target_include_directories(_nam-grid-base INTERFACE
  ../eigen ../NeuralAmpModelerCore ../NeuralAmpModelerCore/Dependencies/nlohmann)
target_link_libraries(_nam-grid-base INTERFACE Threads::Threads nam_a2::nam_core)
if(MSVC)
  target_compile_options(_nam-grid-base INTERFACE /bigobj)
endif()
if(APPLE)
  target_link_libraries(_nam-grid-base INTERFACE "-framework Accelerate")
endif()
# iPlug2 names both import libraries after the plugin; give each format its own directory.
# It also derives the ObjC class prefix from the same plugin name and token-pastes
# it into identifiers (IPlugOBJCPrefix.pch), so "nam-grid" would produce invalid
# names such as IGraphicsMenu_vnam-grid. Keep a valid identifier for macOS.
foreach(format IN LISTS NAM_FORMATS)
  string(TOLOWER "${format}" suffix)
  if(TARGET nam-grid-${suffix})
    set_target_properties(nam-grid-${suffix} PROPERTIES
      ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/import/${suffix}")
    if(APPLE)
      get_target_property(definitions nam-grid-${suffix} COMPILE_DEFINITIONS)
      if(definitions)
        list(TRANSFORM definitions REPLACE "^OBJC_PREFIX=vnam-grid$" "OBJC_PREFIX=vnam_grid")
        set_property(TARGET nam-grid-${suffix} PROPERTY COMPILE_DEFINITIONS "${definitions}")
      endif()
      # Seal the complete bundle, including resources and PkgInfo. The linker's
      # ad-hoc binary signature alone does not validate as a plugin bundle.
      add_custom_command(TARGET nam-grid-${suffix} POST_BUILD
        COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:nam-grid-${suffix}>"
        COMMENT "Ad-hoc signing nam-grid.${suffix}"
        VERBATIM)
      add_test(NAME macos-lanczos-storage-${suffix}
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/macos_table_storage.py"
          "$<TARGET_FILE:nam-grid-${suffix}>")
    endif()
    if(WIN32)
      target_sources(nam-grid-${suffix} PRIVATE resources/main.rc)
      target_include_directories(nam-grid-${suffix} PRIVATE resources/fonts)
    endif()
  endif()
endforeach()
if(TARGET nam-grid-clap)
  add_executable(nam-plugin-tests ../tests/plugin_lifecycle_tests.cpp
    NeuralAmpModeler.cpp NeuralAmpModeler.h CaptureLibrary.cpp ../iPlug2/WDL/sha.cpp
    ${NAM_CORE_SOURCES} ${NAM_IR_SOURCES} ${NAM_PLATFORM_SOURCES}
    ../AudioDSPTools/dsp/dsp.cpp ../AudioDSPTools/dsp/ImpulseResponse.cpp
    ../AudioDSPTools/dsp/RecursiveLinearFilter.cpp ../AudioDSPTools/dsp/wav.cpp)
  target_link_libraries(nam-plugin-tests PRIVATE iPlug2::CLAP ${IGRAPHICS_LIB} _nam-grid-base)
  target_include_directories(nam-plugin-tests PRIVATE ${CLAP_SDK_DIR}/include)
  target_compile_features(nam-plugin-tests PRIVATE cxx_std_20)
  target_compile_definitions(nam-plugin-tests PRIVATE NOMINMAX)
  if(APPLE)
    target_compile_definitions(nam-plugin-tests PRIVATE OBJC_PREFIX=vnam_plugin_tests)
    iplug_apply_objc_prefix_header(nam-plugin-tests)
  elseif(WIN32)
    target_link_libraries(nam-plugin-tests PRIVATE shell32)
  endif()
  if(MSVC)
    target_compile_options(nam-plugin-tests PRIVATE /UNDEBUG)
  else()
    target_compile_options(nam-plugin-tests PRIVATE -UNDEBUG)
  endif()
  add_test(NAME plugin-lifecycle COMMAND nam-plugin-tests "${CMAKE_SOURCE_DIR}")
  set_tests_properties(plugin-lifecycle PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
  add_test(NAME clap-smoke COMMAND nam-clap-smoke "$<TARGET_FILE:nam-grid-clap>" "${CMAKE_SOURCE_DIR}")
  add_test(NAME library-startup COMMAND nam-clap-smoke "$<TARGET_FILE:nam-grid-clap>" "${CMAKE_SOURCE_DIR}" --library-startup-only)
  set_tests_properties(library-startup PROPERTIES TIMEOUT 60)
  add_test(NAME clap-denormal-probe COMMAND nam-clap-smoke "$<TARGET_FILE:nam-grid-clap>" "${CMAKE_SOURCE_DIR}" --case denormal-probe)
  set_tests_properties(clap-denormal-probe PROPERTIES TIMEOUT 60)
  # Full-rig recall, every catalog FX control, dialogs and menus prepare many models;
  # Windows shell/file-dialog initialization and software OpenGL rendering on CI hosts
  # are also slow.
  set_tests_properties(clap-smoke PROPERTIES TIMEOUT 1800)
  add_test(NAME tuner COMMAND nam-tuner-tests "$<TARGET_FILE:nam-grid-clap>")
  set_tests_properties(tuner PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
  add_test(NAME parameter-contract COMMAND nam-parameter-contract "$<TARGET_FILE:nam-grid-clap>"
    "${CMAKE_SOURCE_DIR}/tests/fixtures/parameter-contract-v1.json")
  set_tests_properties(parameter-contract PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
  add_test(NAME docs-controls COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check-module-docs.py"
    --host "$<TARGET_FILE:nam-parameter-contract>" --plugin "$<TARGET_FILE:nam-grid-clap>")
  set_tests_properties(docs-controls PROPERTIES TIMEOUT 60)
  if(TARGET nam-vst3-parameter-contract)
    add_test(NAME vst3-parameter-contract COMMAND nam-vst3-parameter-contract "$<TARGET_FILE:nam-grid-vst3>"
      "${CMAKE_SOURCE_DIR}/tests/fixtures/parameter-contract-v1.json")
    set_tests_properties(vst3-parameter-contract PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
    add_test(NAME vst3-denormal-probe COMMAND nam-vst3-denormal-probe "$<TARGET_FILE:nam-grid-vst3>")
    set_tests_properties(vst3-denormal-probe PROPERTIES TIMEOUT 30 LABELS "dsp")
    add_test(NAME editor-host COMMAND nam-editor-host-tests "$<TARGET_FILE:nam-grid-clap>" "$<TARGET_FILE:nam-grid-vst3>")
    set_tests_properties(editor-host PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE)
  endif()
endif()
# The DSP domain buckets run in parallel under ctest --parallel; clicks-trails
# includes long tail renders and the click sweep at two rates.
set_tests_properties(${NAM_STAGE_DOMAIN_TESTS} PROPERTIES TIMEOUT 300)
# Every test that loads the plugin gets a private settings and default-folder home, so no test
# reads or rewrites the developer's own settings.json or Documents/NAM Grid, and parallel CTest
# runs never contend on shared state.
get_property(nam_grid_tests DIRECTORY PROPERTY TESTS)
foreach(test IN LISTS nam_grid_tests)
  set_tests_properties(${test} PROPERTIES ENVIRONMENT "NAM_GRID_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-home/${test}")
  if(test STREQUAL "clap-smoke" OR test STREQUAL "editor-host")
    set_property(TEST ${test} APPEND PROPERTY LABELS "ui")
    set_property(TEST ${test} PROPERTY RESOURCE_LOCK native-editor)
  else()
    set_property(TEST ${test} APPEND PROPERTY LABELS "headless")
  endif()
endforeach()
set_property(TEST ${NAM_STAGE_DOMAIN_TESTS} aliasing APPEND PROPERTY LABELS "dsp")
if(TEST clap-denormal-probe)
  set_property(TEST clap-denormal-probe APPEND PROPERTY LABELS "dsp")
endif()
set_property(TEST capture-library APPEND PROPERTY LABELS "library")
if(TEST library-startup)
  set_property(TEST library-startup APPEND PROPERTY LABELS "library")
endif()
set_property(TEST stages-clicks-trails APPEND PROPERTY LABELS "slow")
