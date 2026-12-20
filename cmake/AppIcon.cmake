# Converts the PNG file of the icon to the format of macOS. The result is in ${app_icon}.
set(app_icon_source "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/OpenHotline.png")
set(app_icon "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.icns")

add_executable(make_openhotline_icon resources/MakeIcon.cpp resources/PngImage.cpp)
target_precompile_headers(make_openhotline_icon PRIVATE "${PCH_HEADER}")
target_link_libraries(make_openhotline_icon PRIVATE project_core "-framework CoreGraphics" "-framework ImageIO")
add_custom_command(OUTPUT "${app_icon}"
  COMMAND make_openhotline_icon "${app_icon_source}" "${app_icon}"
  DEPENDS make_openhotline_icon "${app_icon_source}"
  COMMENT "Make the app icon"
  VERBATIM
)
add_custom_target(openhotline_icon DEPENDS "${app_icon}")
