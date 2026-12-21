# Converts the PNG file of the icon to the format of macOS, and to the picture of 1024 pixels that the iPad build takes.
# The results are in ${app_icon} and ${ipad_icon}.
set(app_icon_source "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/OpenHotline.png")
set(app_icon "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.icns")
set(ipad_icon "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline-iPad.png")

add_executable(make_openhotline_icon resources/MakeIcon.cpp resources/PngImage.cpp)
target_precompile_headers(make_openhotline_icon PRIVATE "${PCH_HEADER}")
target_link_libraries(make_openhotline_icon PRIVATE project_core "-framework CoreGraphics" "-framework ImageIO")
foreach(icon IN ITEMS "${app_icon}" "${ipad_icon}")
  add_custom_command(OUTPUT "${icon}"
    COMMAND make_openhotline_icon "${app_icon_source}" "${icon}"
    DEPENDS make_openhotline_icon "${app_icon_source}"
    COMMENT "Make the app icon"
    VERBATIM
  )
endforeach()
add_custom_target(openhotline_icon DEPENDS "${app_icon}" "${ipad_icon}")
