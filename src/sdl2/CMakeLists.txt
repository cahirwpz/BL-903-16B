set(SDL2_SHIM_SOURCES core.c video.c events.c audio.c)
set(SDL2_SHIM_INCLUDES
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/include/SDL2"
)

if(BL903_MODE STREQUAL "txw818")
  add_library(sdl2_hoco STATIC ${SDL2_SHIM_SOURCES})
  add_library(SDL2::SDL2 ALIAS sdl2_hoco)
  target_include_directories(sdl2_hoco PUBLIC ${SDL2_SHIM_INCLUDES})
  target_link_libraries(sdl2_hoco PUBLIC bl903_board)
  target_compile_options(sdl2_hoco PRIVATE ${STRICT_C_FLAGS})

elseif(BL903_MODE STREQUAL "test")
  add_executable(sdl2_tests ${SDL2_SHIM_SOURCES} sdl2_tests.c)
  target_include_directories(sdl2_tests PRIVATE
    "${HOCO_SDK_DIR}/include"
    "${CMAKE_SOURCE_DIR}/src/board"
    ${SDL2_SHIM_INCLUDES}
  )
  target_compile_options(sdl2_tests PRIVATE ${STRICT_C_FLAGS})
  add_test(NAME sdl2_tests COMMAND sdl2_tests)
endif()
