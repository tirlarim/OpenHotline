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
  message(FATAL_ERROR "OpenHotline requires macOS or iPadOS 26 or later for Metal 4.")
endif()

project(openhotline VERSION 1.0.1 LANGUAGES C CXX OBJC OBJCXX)
set(CMAKE_OBJCXX_STANDARD ${CMAKE_CXX_STANDARD})
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
# The Xcode generator drops options under $<COMPILE_LANGUAGE:OBJCXX>, so -fobjc-arc never reaches the iPad build.
# Without ARC the game leaks every Metal object, and Metal frees residency sets that a command queue still holds.
if(CMAKE_GENERATOR STREQUAL "Xcode")
  set(CMAKE_XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES)
endif()
# The preset release-arm64-ipados builds for the iPad. Everything else is macOS.
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  set(OPENHOTLINE_IPADOS ON)
  set(platform_dir ios)
else()
  set(OPENHOTLINE_IPADOS OFF)
  set(platform_dir macos)
endif()

include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "Build the SDL shared library")
set(SDL_STATIC ON CACHE BOOL "Build the SDL static library")
set(SDL_INSTALL OFF CACHE BOOL "Install SDL separately")
set(SDL_TEST_LIBRARY OFF CACHE BOOL "Build the SDL test library")
set(SDL_AUDIO OFF CACHE BOOL "Let SDL play sound. AVAudioEngine does it")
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
FetchContent_MakeAvailable(SDL3 glm imgui)
if(NOT OPENHOTLINE_IPADOS)
  include(cmake/Updates.cmake)
endif()
# At the end of the game this backend takes its residency set off the queue. That can bring the whole Mac down, see
# docs/macos-workarounds.md. The queue lets go of the set by itself, so the build takes a copy that leaves it there.
set(imgui_metal4 "${CMAKE_CURRENT_BINARY_DIR}/generated/imgui_impl_metal4.mm")
file(READ "${imgui_SOURCE_DIR}/backends/imgui_impl_metal4.mm" imgui_metal4_code)
set(imgui_removal "[bd->SharedMetalContext.commandQueue removeResidencySet:bd->SharedMetalContext.residencySet]")
string(FIND "${imgui_metal4_code}" "${imgui_removal}" imgui_removal_place)
if(imgui_removal_place EQUAL -1)
  message(FATAL_ERROR "The Metal 4 backend of Dear ImGui has changed. Look for removeResidencySet in it.")
endif()
string(REPLACE "${imgui_removal}" "bd->SharedMetalContext.residencySet = nil" imgui_metal4_code "${imgui_metal4_code}")
file(GENERATE OUTPUT "${imgui_metal4}" CONTENT "${imgui_metal4_code}")
add_library(openhotline_imgui STATIC
  "${imgui_SOURCE_DIR}/imgui.cpp"
  "${imgui_SOURCE_DIR}/imgui_draw.cpp"
  "${imgui_SOURCE_DIR}/imgui_tables.cpp"
  "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
  "${imgui_metal4}"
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
# Each system has a directory of its own, and the build takes only its own.
list(FILTER PROJECT_CORE_SOURCES EXCLUDE REGEX "^${SRC_DIR}/(macos|ios)/")
file(GLOB_RECURSE platform_sources CONFIGURE_DEPENDS "${SRC_DIR}/${platform_dir}/*")
list(APPEND PROJECT_CORE_SOURCES ${platform_sources})
if(OPENHOTLINE_IPADOS)
  set(window_framework UIKit)
else()
  set(window_framework AppKit)
endif()

find_package(types CONFIG REQUIRED)
find_package(logger CONFIG REQUIRED)
find_package(random CONFIG REQUIRED)
find_package(traitify CONFIG REQUIRED)
find_package(backtrace CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(absl CONFIG REQUIRED)
find_package(CLI11 CONFIG REQUIRED)
find_package(xyz_value_types CONFIG REQUIRED)
find_package(flatbuffers CONFIG REQUIRED)
find_package(magic_enum CONFIG REQUIRED)
find_package(Taskflow CONFIG REQUIRED)
find_package(box2d CONFIG REQUIRED)
set(schema_headers_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
# The game reads and writes the saved files as JSON, so it needs their schemas at run time.
set(saved_schemas settings progress window)
foreach(schema IN ITEMS room catalog atlas text credits ${saved_schemas})
  set(headers "${schema_headers_dir}/${schema}_generated.h")
  set(source "${CMAKE_CURRENT_SOURCE_DIR}/resources/${schema}.fbs")
  set(embed "")
  if(schema IN_LIST saved_schemas)
    set(embed --bfbs-gen-embed)
    list(APPEND headers "${schema_headers_dir}/${schema}_bfbs_generated.h")
  endif()
  add_custom_command(OUTPUT ${headers}
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${schema_headers_dir}"
    COMMAND flatbuffers::flatc --cpp --gen-object-api --scoped-enums --cpp-std c++17 ${embed} -o "${schema_headers_dir}" "${source}"
    DEPENDS flatbuffers::flatc "${source}"
    VERBATIM
  )
  list(APPEND schema_headers ${headers})
endforeach()

add_library(project_core STATIC)
target_compile_features(project_core PUBLIC cxx_std_26)
target_sources(project_core PRIVATE ${PROJECT_CORE_SOURCES} ${schema_headers})
target_include_directories(project_core PUBLIC "${SRC_DIR}" PRIVATE "${SHADER_DIR}")
target_include_directories(project_core SYSTEM PUBLIC "${schema_headers_dir}")
target_precompile_headers(project_core PRIVATE "${PCH_HEADER}")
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
    xyz_value_types::xyz_value_types
    box2d::box2d
  PRIVATE
    CLI11::CLI11
    magic_enum::magic_enum
    SDL3::SDL3-static
    openhotline_imgui
    Taskflow::Taskflow
    compression
    icucore
    "-framework ${window_framework}"
    "-framework AVFAudio"
    "-framework ImageIO"
    "-framework Metal"
    "-framework QuartzCore"
)
if(NOT OPENHOTLINE_IPADOS)
  target_link_libraries(project_core PRIVATE "${sparkle_framework}")
endif()
apply_target_flags_for_stacktrace(project_core)
enable_clang_time_trace(project_core)

add_executable(${PROJECT_NAME} MACOSX_BUNDLE "${MAIN_SOURCE}")
set_target_properties(${PROJECT_NAME} PROPERTIES
  OUTPUT_NAME "OpenHotline"
  MACOSX_BUNDLE_GUI_IDENTIFIER "org.openhotline.app"
  MACOSX_BUNDLE_BUNDLE_NAME "OpenHotline"
  MACOSX_BUNDLE_ICON_FILE "OpenHotline"
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)
set_source_files_properties("${sdl3_SOURCE_DIR}/LICENSE.txt" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
target_sources(${PROJECT_NAME} PRIVATE "${sdl3_SOURCE_DIR}/LICENSE.txt")
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_26)
target_precompile_headers(${PROJECT_NAME} PRIVATE "${PCH_HEADER}")
target_link_libraries(${PROJECT_NAME} PRIVATE project_core CLI11::CLI11)
if(OPENHOTLINE_IPADOS)
  target_link_libraries(${PROJECT_NAME} PRIVATE SDL3::SDL3-static)
endif()
if(OPENHOTLINE_IPADOS)
  include(cmake/IPadOS.cmake)
endif()
set(metal_library "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.metallib")
add_metal_shader_library("${SHADER_DIR}" "${metal_library}")
set_source_files_properties("${metal_library}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

target_sources(${PROJECT_NAME} PRIVATE "${metal_library}")
set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${metal_library}")

if(NOT OPENHOTLINE_IPADOS)
  include(cmake/AppIcon.cmake)
  set_source_files_properties("${app_icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  target_sources(${PROJECT_NAME} PRIVATE "${app_icon}")
  set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${app_icon}")
endif()

if(OPENHOTLINE_IPADOS)
  # The programs that bake and pack the resources run on the Mac, so the macOS build makes them.
  add_ipados_game_resources(${PROJECT_NAME})
elseif(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources/sprites")
  include(cmake/GameResources.cmake)
  add_dependencies(${PROJECT_NAME} openhotline_game_resources)
  set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${game_stamp}")
else()
  message(STATUS "The images and sounds are absent. Run scripts/import_gmx.py to build a playable app bundle.")
endif()

apply_target_flags_for_stacktrace(${PROJECT_NAME})
if(NOT OPENHOTLINE_IPADOS)
  # The About window shows the number of commits behind the build and its day. Git is asked at every build, and a new
  # number links the app again.
  find_package(Git QUIET)
  set(build_number_file "${CMAKE_CURRENT_BINARY_DIR}/build-number.txt")
  add_custom_target(openhotline_build_number
    COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DOUTPUT=${build_number_file}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CountCommits.cmake"
    BYPRODUCTS "${build_number_file}"
    VERBATIM
  )
  add_dependencies(${PROJECT_NAME} openhotline_build_number)
  set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${build_number_file}")
  # Xcode signs the iPad app with a certificate of the team.
  find_program(CODESIGN_EXECUTABLE codesign REQUIRED)
  # The bundle carries Sparkle as its authors have signed it, and ditto keeps the links inside the framework. Sparkle's
  # XPC services are only for sandboxed apps, and they stay unused.
  set(app_sparkle "$<TARGET_BUNDLE_CONTENT_DIR:${PROJECT_NAME}>/Frameworks/Sparkle.framework")
  # Only the copy in the bundle, so the app has no path of the build machine.
  set_target_properties(${PROJECT_NAME} PROPERTIES BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@executable_path/../Frameworks")
  add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DBUILD_NUMBER_FILE=${build_number_file}" "-DBUNDLE=$<TARGET_BUNDLE_DIR:${PROJECT_NAME}>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StampBuild.cmake"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${app_sparkle}"
    COMMAND ditto "${sparkle_framework}" "${app_sparkle}"
    COMMAND "${CODESIGN_EXECUTABLE}" --force --sign - "$<TARGET_BUNDLE_DIR:${PROJECT_NAME}>"
    VERBATIM
  )
  # A new version or feed changes Info.plist without a new link, and the signature has to cover it.
  set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.app/Contents/Info.plist")
endif()

include(CTest)
if(BUILD_TESTING)
  add_test(NAME app-startup COMMAND ${PROJECT_NAME} --help)
  set_tests_properties(app-startup PROPERTIES TIMEOUT 30)
  # Sparkle installs an update only with a valid signature, and it covers the framework in the bundle.
  add_test(NAME bundle-signature COMMAND "${CODESIGN_EXECUTABLE}" --verify --deep --strict "$<TARGET_BUNDLE_DIR:${PROJECT_NAME}>")
  set_tests_properties(bundle-signature PROPERTIES TIMEOUT 30)
  # The Khronos tool is not needed for the build, but it knows the format best.
  find_program(KTX_EXECUTABLE ktx)
  if(KTX_EXECUTABLE AND TARGET openhotline_game_resources)
    add_test(NAME atlas-format COMMAND "${KTX_EXECUTABLE}" validate "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.app/Contents/Resources/Game/atlas.ktx2")
    set_tests_properties(atlas-format PROPERTIES TIMEOUT 30)
  endif()
  if(TARGET openhotline_game_resources)
    add_test(NAME bundled-room-capture COMMAND ${PROJECT_NAME} --capture "${CMAKE_CURRENT_BINARY_DIR}/bundle-entrance.png")
    set_tests_properties(bundled-room-capture PROPERTIES TIMEOUT 30 TIMEOUT_SIGNAL_NAME SIGTERM TIMEOUT_SIGNAL_GRACE_PERIOD 16)
  endif()

  FetchContent_Declare(googletest
    URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
  )
  FetchContent_MakeAvailable(googletest)

  file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.mm")
  add_executable(metro_walk_test ${TEST_SOURCES} resources/PngImage.cpp)
  target_include_directories(metro_walk_test PRIVATE resources)
  target_precompile_headers(metro_walk_test PRIVATE "${PCH_HEADER}")
  target_compile_options(metro_walk_test PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
  # Clang 21 takes std::optional<T&> for the owner of its object and warns about every reference from GameRun::results().
  target_compile_options(metro_walk_test PRIVATE -Wno-dangling-gsl)
  target_link_libraries(metro_walk_test PRIVATE project_core SDL3::SDL3-static GTest::gtest_main "-framework CoreGraphics" "-framework ImageIO")
  add_dependencies(metro_walk_test openhotline_icon)
  target_compile_definitions(metro_walk_test PRIVATE
    OPENHOTLINE_TEST_ICON="${app_icon}"
    OPENHOTLINE_TEST_IPAD_ICON="${ipad_icon}"
    OPENHOTLINE_TEST_ROOMS="${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.app/Contents/Resources/Game/rooms"
    OPENHOTLINE_TEST_ISSUE_FORMS="${CMAKE_CURRENT_SOURCE_DIR}/.github/ISSUE_TEMPLATE"
    OPENHOTLINE_TEST_RESOURCES="${CMAKE_CURRENT_SOURCE_DIR}/resources")
  if(TARGET openhotline_game_resources)
    add_dependencies(metro_walk_test openhotline_game_resources)
  endif()
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_test(NAME gmx-importer COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/import_gmx_test.py")
    add_test(NAME steam-importer COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/import_steam_test.py")
    add_test(NAME release-script COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/make_release_test.py" "${sparkle_SOURCE_DIR}")
    set_tests_properties(gmx-importer steam-importer PROPERTIES TIMEOUT 30)
    # It packs two disk images, and hdiutil needs up to ten seconds for each.
    set_tests_properties(release-script PROPERTIES TIMEOUT 90)
  endif()
  include(GoogleTest)
  # The validation of Metal ends a test at the first wrong command, which the GPU may forgive or answer with a hang.
  # A test that takes too long gets the time to leave the graphics driver, see src/render/GpuGate.hpp.
  gtest_discover_tests(metro_walk_test DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 30 TIMEOUT_SIGNAL_NAME SIGTERM
                       TIMEOUT_SIGNAL_GRACE_PERIOD 16 ENVIRONMENT MTL_DEBUG_LAYER=1)
endif()
