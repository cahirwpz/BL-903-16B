set(SDL2_SHIM_INCLUDES
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/include/SDL2"
)

if(BL903_MODE STREQUAL "txw818")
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

  add_library(sdl2_hoco STATIC sdl2_hoco.c)
  add_library(SDL2::SDL2 ALIAS sdl2_hoco)
  target_include_directories(sdl2_hoco PUBLIC ${SDL2_SHIM_INCLUDES})
  target_link_libraries(sdl2_hoco PUBLIC hoco_sdk)
  target_compile_options(sdl2_hoco PRIVATE ${STRICT_C_FLAGS})

elseif(BL903_MODE STREQUAL "test")
  add_executable(sdl2_tests sdl2_hoco.c sdl2_tests.c)
  target_include_directories(sdl2_tests PRIVATE
    "${HOCO_SDK_DIR}/include"
    ${SDL2_SHIM_INCLUDES}
  )
  target_compile_options(sdl2_tests PRIVATE ${STRICT_C_FLAGS})
  add_test(NAME sdl2_tests COMMAND sdl2_tests)
endif()
