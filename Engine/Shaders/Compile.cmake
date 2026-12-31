# Keep both APIs on the same shader source. NDK glslc is a host executable.
function(lsg_shaders target)
  set(dir "${CMAKE_CURRENT_BINARY_DIR}/shaders")
  file(MAKE_DIRECTORY "${dir}")
  if(LSG_HOST_TESTS)
    find_program(validator glslangValidator REQUIRED)
    set(compiler ${validator} -V --target-env vulkan1.0)
  else()
    find_program(glslc glslc HINTS "${ANDROID_NDK}/shader-tools/${ANDROID_HOST_TAG}"
      "${ANDROID_NDK}/shader-tools/linux-x86_64" "${ANDROID_NDK}/shader-tools/darwin-x86_64"
      "${ANDROID_NDK}/shader-tools/windows-x86_64" NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    set(compiler ${glslc} --target-env=vulkan1.0 -O)
  endif()
  set(planet "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Planet.glsl")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${planet}")
  file(READ "${planet}" surface)
  foreach(stage vert frag)
    set(source "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Star.${stage}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(READ "${source}" text)
    string(REPLACE "// PLANET_SHADER" "${surface}" text "${text}")
    file(CONFIGURE OUTPUT "${dir}/Star.${stage}" CONTENT "#version 450\n#define LSG_VULKAN 1\n@text@" @ONLY)
    file(CONFIGURE OUTPUT "${dir}/${stage}.gl.inc" CONTENT "R\"glsl(@text@)glsl\"" @ONLY)
    add_custom_command(OUTPUT "${dir}/${stage}.vk.inc"
      COMMAND ${compiler} "${dir}/Star.${stage}" -o "${dir}/${stage}.spv"
      COMMAND ${CMAKE_COMMAND} -Dfile=${dir}/${stage} -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Embed.cmake"
      DEPENDS "${dir}/Star.${stage}" "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Embed.cmake" VERBATIM)
    target_sources(${target} PRIVATE "${dir}/${stage}.vk.inc")
  endforeach()
  # Vulkan's second subpass reads the first color attachment at the same pixel.
  # GLES uses a texture and the same fragment source in a single linked program.
  file(READ "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Star.frag" text)
  file(CONFIGURE OUTPUT "${dir}/Display.frag" CONTENT "#version 450\n#define LSG_VULKAN 1\n#define LSG_DISPLAY 1\n@text@" @ONLY)
  add_custom_command(OUTPUT "${dir}/display.vk.inc"
    COMMAND ${compiler} "${dir}/Display.frag" -o "${dir}/display.spv"
    COMMAND ${CMAKE_COMMAND} -Dfile=${dir}/display -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Embed.cmake"
    DEPENDS "${dir}/Display.frag" "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Embed.cmake" VERBATIM)
  target_sources(${target} PRIVATE "${dir}/display.vk.inc")
  target_include_directories(${target} PRIVATE "${dir}")
endfunction()
