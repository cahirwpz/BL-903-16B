cmake_minimum_required(VERSION 3.21)

project(bl903 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(BL903_MODE "test" CACHE STRING "Build mode: txw818, test, or host-sdl2")
set_property(CACHE BL903_MODE PROPERTY STRINGS txw818 test host-sdl2)

set(HOCO_SDK_DIR "${CMAKE_SOURCE_DIR}/third_party/hoco-public/sdk")
set(STRICT_C_FLAGS -Wall -Wextra -Werror -Wfloat-equal -Wfloat-conversion -Wdouble-promotion)

if(EXISTS "${CMAKE_SOURCE_DIR}/.venv/bin/python3")
  set(BL903_PYTHON "${CMAKE_SOURCE_DIR}/.venv/bin/python3")
else()
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  set(BL903_PYTHON "${Python3_EXECUTABLE}")
endif()

if(BL903_MODE STREQUAL "txw818")
  if(NOT EXISTS "${HOCO_SDK_DIR}/include/hoco.h")
    message(FATAL_ERROR "Missing third_party/hoco-public. Run `source ./activate` or `git submodule update --init`.")
  endif()

  # Reuse third_party/hoco-public/sdk/ unmodified.
  add_library(hoco_sdk OBJECT
    "${HOCO_SDK_DIR}/startup.S"
    "${HOCO_SDK_DIR}/sdk.c"
    "${HOCO_SDK_DIR}/sdk_files.c"
    "${HOCO_SDK_DIR}/sdk_format.c"
    "${HOCO_SDK_DIR}/sdk_audio.c"
    "${HOCO_SDK_DIR}/sdk_audio_q47.c"
    "${HOCO_SDK_DIR}/q47_audio.c"
    "${HOCO_SDK_DIR}/q47_lcd.c"
    "${HOCO_SDK_DIR}/q47_buttons.c"
    "${HOCO_SDK_DIR}/q47_time.c"
    "${HOCO_SDK_DIR}/q47_sd.c"
    "${HOCO_SDK_DIR}/q47_disk.c"
    "${HOCO_SDK_DIR}/fatfs/ff.c"
    "${HOCO_SDK_DIR}/gfx.c"
  )
  target_include_directories(hoco_sdk PUBLIC "${HOCO_SDK_DIR}/include")
  target_compile_definitions(hoco_sdk PUBLIC HOCO_STANDALONE HOCO_FAST_GFX)

  add_library(sdl2_hoco STATIC src/sdl2/sdl2_hoco.c)
  add_library(SDL2::SDL2 ALIAS sdl2_hoco)
  target_include_directories(sdl2_hoco PUBLIC
    "${CMAKE_SOURCE_DIR}/src/sdl2/include"
    "${CMAKE_SOURCE_DIR}/src/sdl2/include/SDL2"
  )
  target_link_libraries(sdl2_hoco PUBLIC hoco_sdk)
  target_compile_options(sdl2_hoco PRIVATE ${STRICT_C_FLAGS})

elseif(BL903_MODE STREQUAL "test")
  enable_testing()
  add_executable(sdl2_tests
    src/sdl2/sdl2_hoco.c
    src/sdl2/sdl2_tests.c
  )
  target_include_directories(sdl2_tests PRIVATE
    "${HOCO_SDK_DIR}/include"
    "${CMAKE_SOURCE_DIR}/src/sdl2/include"
    "${CMAKE_SOURCE_DIR}/src/sdl2/include/SDL2"
  )
  target_compile_options(sdl2_tests PRIVATE ${STRICT_C_FLAGS})
  add_test(NAME sdl2_tests COMMAND sdl2_tests)

elseif(BL903_MODE STREQUAL "host-sdl2")
  find_package(SDL2 REQUIRED)

else()
  message(FATAL_ERROR "Unsupported BL903_MODE='${BL903_MODE}' (use txw818, test, or host-sdl2)")
endif()

function(bl903_add_app name)
  cmake_parse_arguments(APP "" "" "SOURCES;ASSETS" ${ARGN})
  if(NOT APP_SOURCES)
    set(APP_SOURCES ${APP_UNPARSED_ARGUMENTS})
  endif()

  set(gen_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
  set(gen_headers "")
  foreach(spec IN LISTS APP_ASSETS)
    string(REPLACE ":" ";" parts "${spec}")
    list(LENGTH parts n_parts)
    if(NOT n_parts EQUAL 2)
      message(FATAL_ERROR "Asset spec '${spec}' must be '<file>:<format>'")
    endif()
    list(GET parts 0 asset_file)
    list(GET parts 1 asset_fmt)
    get_filename_component(asset_stem "${asset_file}" NAME_WE)
    set(in_path "${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset_file}")
    set(out_path "${gen_dir}/${asset_stem}.h")
    add_custom_command(
      OUTPUT "${out_path}"
      DEPENDS "${in_path}" "${CMAKE_SOURCE_DIR}/tools/png2c.py"
      COMMAND "${BL903_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/png2c.py"
              "${in_path}" "${out_path}"
              --name "${asset_stem}" --format "${asset_fmt}"
      COMMENT "Converting asset ${asset_file} (${asset_fmt})"
      VERBATIM
    )
    list(APPEND gen_headers "${out_path}")
  endforeach()

  if(BL903_MODE STREQUAL "txw818")
    add_executable(${name} ${APP_SOURCES} ${gen_headers} $<TARGET_OBJECTS:hoco_sdk>)
    set_target_properties(${name} PROPERTIES
      SUFFIX ".elf"
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
      LINK_DEPENDS "${HOCO_SDK_DIR}/link.ld"
    )
    if(gen_headers)
      target_include_directories(${name} PRIVATE "${gen_dir}")
    endif()
    target_link_libraries(${name} PRIVATE SDL2::SDL2)
    target_compile_options(${name} PRIVATE ${STRICT_C_FLAGS})
    # -nostdlib without -lgcc/-lm enforces zero soft-float arithmetic on CK803S.
    target_link_options(${name} PRIVATE
      -nostdlib
      -nostartfiles
      -Wl,--gc-sections
      "-Wl,-Map=${CMAKE_BINARY_DIR}/${name}.map"
      -T "${HOCO_SDK_DIR}/link.ld"
    )
    add_custom_command(
      OUTPUT
        "${CMAKE_BINARY_DIR}/${name}.bin"
        "${CMAKE_BINARY_DIR}/${name}.dfxz"
      DEPENDS ${name} "${CMAKE_SOURCE_DIR}/tools/dfxz.py"
      COMMAND "${CSKY_OBJCOPY}" -O binary "$<TARGET_FILE:${name}>" "${CMAKE_BINARY_DIR}/${name}.bin"
      COMMAND "${BL903_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/dfxz.py"
              wrap --force "${CMAKE_BINARY_DIR}/${name}.bin" "${CMAKE_BINARY_DIR}/${name}.dfxz"
      COMMAND "${BL903_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/dfxz.py"
              verify "${CMAKE_BINARY_DIR}/${name}.dfxz"
      COMMAND "${CSKY_SIZE}" "$<TARGET_FILE:${name}>"
      COMMENT "Wrapping and verifying ${name}.dfxz"
      VERBATIM
    )
    add_custom_target(${name}_dfxz ALL DEPENDS "${CMAKE_BINARY_DIR}/${name}.dfxz")
  elseif(BL903_MODE STREQUAL "host-sdl2")
    add_executable(${name} ${APP_SOURCES} ${gen_headers})
    set_target_properties(${name} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(gen_headers)
      target_include_directories(${name} PRIVATE "${gen_dir}")
    endif()
    target_compile_options(${name} PRIVATE ${STRICT_C_FLAGS})
    if(TARGET SDL2::SDL2)
      target_link_libraries(${name} PRIVATE SDL2::SDL2)
    else()
      target_include_directories(${name} PRIVATE ${SDL2_INCLUDE_DIRS})
      target_link_libraries(${name} PRIVATE ${SDL2_LIBRARIES})
    endif()
  endif()
endfunction()

if(BL903_MODE STREQUAL "txw818" OR BL903_MODE STREQUAL "host-sdl2")
  add_subdirectory(src/apps/hello)
endif()
