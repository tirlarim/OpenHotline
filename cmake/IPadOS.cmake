# The app bundle for the iPad: its Info.plist, the signing by Xcode, and the resources that the macOS build packs.

# Xcode signs with a certificate of this team and creates one when the build may update the profiles. Without a value the
# team comes from the account that Xcode last used.
set(OPENHOTLINE_DEVELOPMENT_TEAM "" CACHE STRING "Apple team that signs the iPad app, such as ABCDE12345")
if(NOT OPENHOTLINE_DEVELOPMENT_TEAM)
  execute_process(
    COMMAND defaults read com.apple.dt.Xcode IDEProvisioningTeamManagerLastSelectedTeamID
    OUTPUT_VARIABLE OPENHOTLINE_DEVELOPMENT_TEAM
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
endif()
if(NOT OPENHOTLINE_DEVELOPMENT_TEAM)
  message(FATAL_ERROR "No team signs the iPad app. Sign in to Xcode with an Apple account, or set OPENHOTLINE_DEVELOPMENT_TEAM.")
endif()
message(STATUS "The iPad app is signed by team ${OPENHOTLINE_DEVELOPMENT_TEAM}")

set_target_properties(${PROJECT_NAME} PROPERTIES
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info-iPadOS.plist.in"
  XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${OPENHOTLINE_DEVELOPMENT_TEAM}"
  XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
  XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "Apple Development"
  XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "org.openhotline.app"
  # Only the iPad: the iPhones that the game knows have no Metal 4.
  XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY 2
  XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "${CMAKE_OSX_DEPLOYMENT_TARGET}"
  XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
)

set(OPENHOTLINE_HOST_BUILD "${CMAKE_CURRENT_SOURCE_DIR}/cmake-build-release-arm64-apple" CACHE PATH
    "The macOS build whose bundle has the packed images, sounds and music")

# Copies the resources and the icon of the macOS build into the iPad app. The macOS build first packs what has changed. It
# runs in an empty environment, because the variables of Xcode for the iPad would reach its compiler.
function(add_ipados_game_resources target)
  set(host_game "${OPENHOTLINE_HOST_BUILD}/OpenHotline.app/Contents/Resources/Game")
  if(NOT EXISTS "${OPENHOTLINE_HOST_BUILD}/CMakeCache.txt")
    message(FATAL_ERROR "The iPad app takes its resources from the macOS build. Run ./scripts/build.sh release-arm64-apple first.")
  endif()
  # Xcode compiles the catalog into the app, and the icon comes into it before that.
  set(catalog "${CMAKE_CURRENT_BINARY_DIR}/Icon.xcassets")
  file(MAKE_DIRECTORY "${catalog}/AppIcon.appiconset")
  file(WRITE "${catalog}/Contents.json" "{\"info\": {\"author\": \"xcode\", \"version\": 1}}\n")
  file(WRITE "${catalog}/AppIcon.appiconset/Contents.json" [=[{
  "images": [{"filename": "OpenHotline.png", "idiom": "universal", "platform": "ios", "size": "1024x1024"}],
  "info": {"author": "xcode", "version": 1}
}
]=])
  set_source_files_properties("${catalog}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  target_sources(${target} PRIVATE "${catalog}")
  add_custom_target(openhotline_host_resources
    COMMAND /usr/bin/env -i "HOME=$ENV{HOME}" "PATH=/usr/bin:/bin:/usr/sbin:/sbin"
            "${CMAKE_COMMAND}" --build "${OPENHOTLINE_HOST_BUILD}" --target openhotline_game_resources openhotline_icon
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${OPENHOTLINE_HOST_BUILD}/OpenHotline-iPad.png"
            "${catalog}/AppIcon.appiconset/OpenHotline.png"
    COMMENT "Pack the resources and the icon in the macOS build"
    VERBATIM
  )
  add_dependencies(${target} openhotline_host_resources)
  add_custom_command(TARGET ${target} POST_BUILD
    # TARGET_BUNDLE_DIR would leave a variable of Xcode in the path, which the script does not expand.
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${host_game}"
            "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>-iphoneos/$<TARGET_BUNDLE_DIR_NAME:${target}>/Game"
    COMMENT "Copy the resources into the iPad app"
    VERBATIM
  )
endfunction()
