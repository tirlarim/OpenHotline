# Bake the JSON files in resources/ into FlatBuffers and the music into AAC, and pack them with the media files into the app bundle.
# Each source becomes one file, so an edit bakes only that file again.
set(resources_dir "${CMAKE_CURRENT_SOURCE_DIR}/resources")
set(baked_dir "${CMAKE_CURRENT_BINARY_DIR}/BakedResources")

function(bake_json schema output_dir suffix)
  foreach(source IN LISTS ARGN)
    cmake_path(GET source STEM name)
    set(output "${output_dir}/${name}.${suffix}")
    add_custom_command(OUTPUT "${output}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}"
      COMMAND flatbuffers::flatc --binary --strict-json -o "${output_dir}" "${schema}" "${source}"
      DEPENDS flatbuffers::flatc "${schema}" "${source}"
      VERBATIM
    )
    list(APPEND outputs "${output}")
  endforeach()
  set(baked_files ${baked_files} ${outputs} PARENT_SCOPE)
endfunction()

file(GLOB room_sources CONFIGURE_DEPENDS "${resources_dir}/rooms/*.json")
bake_json("${resources_dir}/room.fbs" "${baked_dir}/rooms" room ${room_sources})
bake_json("${resources_dir}/catalog.fbs" "${baked_dir}" bin
  "${resources_dir}/sprites.json" "${resources_dir}/objects.json" "${resources_dir}/fonts.json" "${resources_dir}/sounds.json")

file(GLOB text_sources CONFIGURE_DEPENDS "${resources_dir}/text/*.json")
bake_json("${resources_dir}/text.fbs" "${baked_dir}/text" text ${text_sources})
bake_json("${resources_dir}/credits.fbs" "${baked_dir}" bin "${resources_dir}/credits.json")

find_package(Vorbis CONFIG REQUIRED)
add_executable(bake_openhotline_music resources/BakeMusic.mm)
target_compile_features(bake_openhotline_music PRIVATE cxx_std_26)
target_compile_options(bake_openhotline_music PRIVATE -fobjc-arc)
target_include_directories(bake_openhotline_music PRIVATE "${SRC_DIR}")
target_precompile_headers(bake_openhotline_music PRIVATE "${PCH_HEADER}")
target_link_libraries(bake_openhotline_music PRIVATE
  tlr::types tlr::logger tlr::backtrace fmt::fmt Vorbis::vorbisfile "-framework AVFAudio" "-framework Foundation")

# One command for each track, so Ninja encodes them on all cores. A track depends on the code of the baker and not on its
# binary: another header or compiler flag links the baker again, but the music stays the same.
file(GLOB music_sources CONFIGURE_DEPENDS "${resources_dir}/music/*.ogg")
foreach(source IN LISTS music_sources)
  cmake_path(GET source STEM name)
  set(output "${baked_dir}/music/${name}.m4a")
  add_custom_command(OUTPUT "${output}"
    COMMAND bake_openhotline_music "${source}" "${output}"
    DEPENDS "${source}" "${resources_dir}/BakeMusic.mm"
    COMMENT "Baking the music ${name}"
    VERBATIM
  )
  list(APPEND baked_files "${output}")
endforeach()

add_executable(pack_openhotline_game resources/PackGame.cpp resources/PngImage.cpp)
target_precompile_headers(pack_openhotline_game PRIVATE "${PCH_HEADER}")
target_link_libraries(pack_openhotline_game PRIVATE project_core Taskflow::Taskflow "-framework CoreGraphics" "-framework ImageIO")
set(game_stamp "${CMAKE_CURRENT_BINARY_DIR}/GameResources.stamp")
add_custom_command(OUTPUT "${game_stamp}"
  COMMAND pack_openhotline_game "${resources_dir}" "${CMAKE_CURRENT_BINARY_DIR}/OpenHotline.app/Contents/Resources/Game"
          "${game_stamp}" ${baked_files}
  DEPENDS pack_openhotline_game ${baked_files}
  DEPFILE "${CMAKE_CURRENT_BINARY_DIR}/GameResources.d"
  VERBATIM
)
add_custom_target(openhotline_game_resources DEPENDS "${game_stamp}")
