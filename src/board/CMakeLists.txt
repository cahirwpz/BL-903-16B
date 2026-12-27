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
  # Board ID and watchdog hooks through the SDK's own register macros.
  target_compile_options(hoco_sdk PRIVATE
    "$<$<COMPILE_LANGUAGE:C>:SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/sdk_io.h>"
  )

  if(BL903_KEEP_JTAG)
    target_compile_definitions(hoco_sdk PUBLIC BL903_KEEP_JTAG)
  endif()

  add_library(bl903_board STATIC board.c panel.c)
  target_include_directories(bl903_board PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(bl903_board PUBLIC hoco_sdk)
  target_compile_options(bl903_board PRIVATE ${STRICT_C_FLAGS})
  # Return to the stock menu when an app's main() returns.
  target_link_options(bl903_board INTERFACE -Wl,--wrap=main)

elseif(BL903_MODE STREQUAL "test")
  foreach(test board_tests board_jtag_tests panel_tests sdk_io_tests sdk_io_jtag_tests)
    string(REPLACE "_jtag" "" source "${test}.c")
    add_executable(${test} ${source})
    target_include_directories(${test} PRIVATE "${HOCO_SDK_DIR}/include")
    target_compile_options(${test} PRIVATE ${STRICT_C_FLAGS})
    add_test(NAME ${test} COMMAND ${test})
  endforeach()
  target_compile_definitions(board_jtag_tests PRIVATE BL903_KEEP_JTAG)
  target_compile_definitions(sdk_io_jtag_tests PRIVATE BL903_KEEP_JTAG)
  # These two compile the SDK's own sources.
  target_include_directories(sdk_io_tests PRIVATE "${HOCO_SDK_DIR}")
  target_include_directories(sdk_io_jtag_tests PRIVATE "${HOCO_SDK_DIR}")
endif()
