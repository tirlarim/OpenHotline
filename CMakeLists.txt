cmake_minimum_required(VERSION 4.4 FATAL_ERROR)

set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_CXX_STANDARD 26 CACHE STRING "" FORCE)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/external/cmake-helpers/cmake"
)

if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "26.0" CACHE STRING "Minimum macOS version" FORCE)
endif()
if(CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS "26.0")
  message(FATAL_ERROR "OpenHotline requires macOS 26 or later for Metal 4.")
endif()

project(openhotline VERSION 0.1.0 LANGUAGES C CXX OBJC OBJCXX)
set(CMAKE_OBJCXX_STANDARD ${CMAKE_CXX_STANDARD})
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)

include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "Build the SDL shared library")
set(SDL_STATIC ON CACHE BOOL "Build the SDL static library")
set(SDL_INSTALL OFF CACHE BOOL "Install SDL separately")
set(SDL_TEST_LIBRARY OFF CACHE BOOL "Build the SDL test library")
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
  URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(GLM_BUILD_LIBRARY OFF CACHE BOOL "Use GLM as a header-only dependency")
FetchContent_Declare(glm
  URL https://codeload.github.com/g-truc/glm/tar.gz/refs/tags/1.0.3
  URL_HASH SHA256=6775e47231a446fd086d660ecc18bcd076531cfedd912fbd66e576b118607001
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SYSTEM
)
FetchContent_Declare(imgui
  URL https://codeload.github.com/ocornut/imgui/tar.gz/1ddd7ee13d12cf2663ca175141e38398fab39711
  URL_HASH SHA256=746b8d9c2e5c636cb539b5495db4085b58bf724ec6d3f91d4a2dd2e02780196f
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_Declare(basisu
  URL https://codeload.github.com/BinomialLLC/basis_universal/tar.gz/refs/tags/v2_1_0
  URL_HASH SHA256=ee1dbeb4c16699b577a0c78dce337bbede268e04bd2d463946971f8cb1e9c8df
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SOURCE_SUBDIR transcoder
)
FetchContent_MakeAvailable(SDL3 glm imgui basisu)
add_library(openhotline_basis_transcoder STATIC
  "${basisu_SOURCE_DIR}/transcoder/basisu_transcoder.cpp"
  "${basisu_SOURCE_DIR}/zstd/zstddeclib.c"
)
target_include_directories(openhotline_basis_transcoder SYSTEM PUBLIC "${basisu_SOURCE_DIR}/transcoder")
# Basis Universal requires this flag for the transcoder.
target_compile_options(openhotline_basis_transcoder PRIVATE -fno-strict-aliasing)
set_target_properties(openhotline_basis_transcoder PROPERTIES CXX_STANDARD 17)
add_library(openhotline_imgui STATIC
  "${imgui_SOURCE_DIR}/imgui.cpp"
  "${imgui_SOURCE_DIR}/imgui_draw.cpp"
  "${imgui_SOURCE_DIR}/imgui_tables.cpp"
  "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_metal4.mm"
)
target_include_directories(openhotline_imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
target_compile_options(openhotline_imgui PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_libraries(openhotline_imgui PRIVATE SDL3::SDL3-static "-framework Metal" "-framework QuartzCore")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(VERBOSE_LINKAGE_WARNINGS "Show noisy Homebrew LLVM linkage warnings during local builds." OFF)

include(TargetFlags)
include(StacktraceHelpers)
include(ClangTimeTrace)
include(ClangProjectSetup)
include(cmake/MetalShaders.cmake)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  clang_enforce_homebrew_llvm()
  clang_configure_linker()
endif()
if(APPLE AND VERBOSE_LINKAGE_WARNINGS)
  foreach(_rpath IN LISTS CMAKE_BUILD_RPATH)
    add_link_options("-Wl,-rpath,${_rpath}")
  endforeach()
endif()

apply_global_cxx_cpu_tuning_flags()

set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
set(PCH_HEADER "${SRC_DIR}/pch.h")
set(MAIN_SOURCE "${SRC_DIR}/main.cpp")

file(GLOB_RECURSE PROJECT_CORE_SOURCES CONFIGURE_DEPENDS
    "${SRC_DIR}/*.cpp"
    "${SRC_DIR}/*.h"
    "${SRC_DIR}/*.hpp"
    "${SRC_DIR}/*.mm"
)
list(REMOVE_ITEM PROJECT_CORE_SOURCES "${MAIN_SOURCE}")

find_package(types CONFIG REQUIRED)
find_package(logger CONFIG REQUIRED)
find_package(random CONFIG REQUIRED)
find_package(traitify CONFIG REQUIRED)
find_package(backtrace CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(absl CONFIG REQUIRED)
find_package(CLI11 CONFIG REQUIRED)
find_package(flatbuffers CONFIG REQUIRED)
set(room_schema "${CMAKE_CURRENT_SOURCE_DIR}/resources/room.fbs")
set(room_generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(room_generated "${room_generated_dir}/room_generated.h")
add_custom_command(OUTPUT "${room_generated}"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${room_generated_dir}"
  COMMAND flatbuffers::flatc --cpp --gen-object-api --scoped-enums --cpp-std c++17
          -o "${room_generated_dir}" "${room_schema}"
  DEPENDS flatbuffers::flatc "${room_schema}"
  VERBATIM
)


add_library(project_core STATIC)
target_compile_features(project_core PUBLIC cxx_std_26)
target_sources(project_core PRIVATE ${PROJECT_CORE_SOURCES} "${room_generated}")
target_include_directories(project_core PUBLIC "${SRC_DIR}" PRIVATE "${SHADER_DIR}")
target_include_directories(project_core SYSTEM PUBLIC "${room_generated_dir}")
target_precompile_headers(project_core PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${PCH_HEADER}>")
target_compile_options(project_core PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_libraries(project_core
    PUBLIC
    tlr::types
    tlr::logger
    tlr::random
    tlr::traitify
    tlr::backtrace
    absl::flat_hash_map
    absl::flat_hash_set
    absl::strings
    fmt::fmt
    glm::glm
    flatbuffers::flatbuffers
  PRIVATE
    CLI11::CLI11
    SDL3::SDL3-static
    openhotline_imgui
    openhotline_basis_transcoder
    "-framework AppKit"
    "-framework AudioToolbox"
    "-framework ImageIO"
    "-framework Metal"
    "-framework QuartzCore"
)
apply_target_flags_for_stacktrace(project_core)
enable_clang_time_trace(project_core)

add_executable(${PROJECT_NAME} MACOSX_BUNDLE "${MAIN_SOURCE}")
set_target_properties(${PROJECT_NAME} PROPERTIES
  OUTPUT_NAME "OpenHotline"
  MACOSX_BUNDLE_GUI_IDENTIFIER "org.openhotline.app"
  MACOSX_BUNDLE_BUNDLE_NAME "OpenHotline"
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)
set_source_files_properties("${sdl3_SOURCE_DIR}/LICENSE.txt" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set(basis_license "${CMAKE_CURRENT_BINARY_DIR}/BasisUniversal-LICENSE.txt")
set(zstd_license "${CMAKE_CURRENT_BINARY_DIR}/Zstd-LICENSE.txt")
configure_file("${basisu_SOURCE_DIR}/LICENSE" "${basis_license}" COPYONLY)
configure_file("${basisu_SOURCE_DIR}/zstd/LICENSE" "${zstd_license}" COPYONLY)
set_source_files_properties("${basis_license}" "${zstd_license}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
target_sources(${PROJECT_NAME} PRIVATE "${sdl3_SOURCE_DIR}/LICENSE.txt" "${basis_license}" "${zstd_license}")
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_26)
target_precompile_headers(${PROJECT_NAME} PRIVATE "${PCH_HEADER}")
target_link_libraries(${PROJECT_NAME} PRIVATE project_core CLI11::CLI11)
find_program(CODESIGN_EXECUTABLE codesign REQUIRED)
set(metal_library "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.metallib")
add_metal_shader_library("${SHADER_DIR}" "${metal_library}")
set_source_files_properties("${metal_library}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

target_sources(${PROJECT_NAME} PRIVATE "${metal_library}")
set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${metal_library}")

set(OPENHOTLINE_GMX_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/external/HotlineMiami.gmx/Source/GameMaker Studio 1.4"
  CACHE PATH "GMX source assets used to build the game resource bundle")
if(IS_DIRECTORY "${OPENHOTLINE_GMX_SOURCE}/sprites")
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  option(OPENHOTLINE_COMPRESS_TEXTURES "Encode game textures as UASTC in KTX2" ON)
  if(OPENHOTLINE_COMPRESS_TEXTURES)
    find_program(OPENHOTLINE_KTX_EXECUTABLE NAMES ktx REQUIRED)
    set(texture_encoder --ktx "${OPENHOTLINE_KTX_EXECUTABLE}")
    set(texture_encoder_dependency "${OPENHOTLINE_KTX_EXECUTABLE}")
  endif()

  include(cmake/RoomAssets.cmake)

  add_executable(list_openhotline_assets resources/ListAssets.cpp)
  target_link_libraries(list_openhotline_assets PRIVATE project_core)
  set(asset_packer "${CMAKE_CURRENT_SOURCE_DIR}/resources/pack_assets.py")
  set(game_manifest "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.app/Contents/Resources/Game/Assets.txt")
  set(game_selection "${CMAKE_CURRENT_BINARY_DIR}/GameAssetSelection.txt")
  set(game_depfile "${CMAKE_CURRENT_BINARY_DIR}/GameAssets.d")
  add_custom_command(OUTPUT "${game_manifest}"
    COMMAND list_openhotline_assets "${game_inputs}" "${game_selection}" "${game_manifest}" "${game_depfile}"
    COMMAND Python3::Interpreter "${asset_packer}" "${game_inputs}" "${game_selection}" "${game_manifest}" ${texture_encoder}
    DEPENDS list_openhotline_assets ${cooked_rooms} "${asset_packer}" ${texture_encoder_dependency}
    DEPFILE "${game_depfile}"
    VERBATIM
  )
  add_custom_target(openhotline_game_resources DEPENDS "${game_manifest}")
  add_dependencies(${PROJECT_NAME} openhotline_game_resources)
  set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${game_manifest}")
else()
  message(STATUS "GMX source is absent. Set OPENHOTLINE_GMX_SOURCE to build a playable app bundle.")
endif()

apply_target_flags_for_stacktrace(${PROJECT_NAME})
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
  COMMAND "${CODESIGN_EXECUTABLE}" --force --sign - "$<TARGET_BUNDLE_DIR:${PROJECT_NAME}>"
  VERBATIM
)

include(CTest)
if(BUILD_TESTING)
  add_test(NAME app-startup COMMAND ${PROJECT_NAME} --help)
  set_tests_properties(app-startup PROPERTIES TIMEOUT 30)
  if(TARGET openhotline_game_resources)
    add_test(NAME bundled-room-capture COMMAND ${PROJECT_NAME} --capture "${CMAKE_CURRENT_BINARY_DIR}/bundle-entrance.png")
    set_tests_properties(bundled-room-capture PROPERTIES TIMEOUT 30)
  endif()

  FetchContent_Declare(googletest
    URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
  )
  FetchContent_MakeAvailable(googletest)

  file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
  add_executable(metro_walk_test ${TEST_SOURCES})
  target_link_libraries(metro_walk_test PRIVATE project_core GTest::gtest_main)
  target_compile_definitions(metro_walk_test PRIVATE
    OPENHOTLINE_TEST_ROOMS="${OPENHOTLINE_GMX_SOURCE}/rooms")
  if(TARGET openhotline_game_resources)
    add_dependencies(metro_walk_test openhotline_game_resources)
    target_compile_definitions(metro_walk_test PRIVATE OPENHOTLINE_TEST_PACKED_ROOMS="${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.app/Contents/Resources/Game/rooms")
    if(OPENHOTLINE_COMPRESS_TEXTURES)
      target_compile_definitions(metro_walk_test PRIVATE
        OPENHOTLINE_TEST_KTX2="${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.app/Contents/Resources/Game/background/images/tlFloorTiles.ktx2")
    endif()
  endif()
  include(GoogleTest)
  gtest_discover_tests(metro_walk_test DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 30)
endif()
