# Exact Apple Clang toolchain. Presets must not inherit CC/CXX or PATH.
include("${CMAKE_CURRENT_LIST_DIR}/vcpkg-osx-platform.cmake")

set(CMAKE_C_COMPILER "/usr/bin/clang" CACHE FILEPATH "" FORCE)
set(CMAKE_CXX_COMPILER "/usr/bin/clang++" CACHE FILEPATH "" FORCE)

execute_process(
    COMMAND xcrun --show-sdk-path
    OUTPUT_VARIABLE _apple_sdkroot
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
)
set(CMAKE_OSX_SYSROOT "${_apple_sdkroot}" CACHE PATH "" FORCE)

foreach(_tool IN ITEMS ar ranlib nm)
  execute_process(
      COMMAND xcrun --find "${_tool}"
      OUTPUT_VARIABLE _apple_${_tool}
      OUTPUT_STRIP_TRAILING_WHITESPACE
      COMMAND_ERROR_IS_FATAL ANY
  )
endforeach()
set(CMAKE_AR "${_apple_ar}" CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB "${_apple_ranlib}" CACHE FILEPATH "" FORCE)
set(CMAKE_NM "${_apple_nm}" CACHE FILEPATH "" FORCE)

set(ENV{CC} "/usr/bin/clang")
set(ENV{CXX} "/usr/bin/clang++")
