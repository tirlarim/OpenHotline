set(OPENHOTLINE_ROOM_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/resources/rooms"
  CACHE PATH "Editable JSON room sources. Absent rooms are imported from GMX.")

add_executable(import_openhotline_room resources/ImportRoom.cpp)
target_link_libraries(import_openhotline_room PRIVATE project_core)

# The resource collector needs the cooked rooms and the original art together.
# This input tree lives in the build directory. Packaging copies the files it uses.
set(game_inputs "${CMAKE_CURRENT_BINARY_DIR}/GameInputs")
set(game_rooms "${game_inputs}/rooms")
file(MAKE_DIRECTORY "${game_rooms}")
foreach(directory IN ITEMS background datafiles fonts objects sound sprites)
  file(CREATE_LINK "${OPENHOTLINE_GMX_SOURCE}/${directory}" "${game_inputs}/${directory}" SYMBOLIC)
endforeach()

set(room_names
  rmTrainstationEntrance rmTrainstationDownstairs rmAlley rmTutorial rmDream1 rmSequence1 rmSequence1Downstairs rmStore1
  rmSequence2 rmSequence2Downstairs rmApartment1Entrance rmApartment1Upstairs
  rmEnableSteam rmScore rmScoreDetails rmUnlock rmWeaponUnlock
)
file(GLOB room_sources CONFIGURE_DEPENDS "${OPENHOTLINE_ROOM_SOURCE}/*.json")
foreach(name IN LISTS room_names)
  set(input "${OPENHOTLINE_ROOM_SOURCE}/${name}.json")
  set(output "${game_rooms}/${name}.room")
  if(input IN_LIST room_sources)
    add_custom_command(OUTPUT "${output}"
      COMMAND flatbuffers::flatc --binary --strict-json -o "${game_rooms}" "${room_schema}" "${input}"
      DEPENDS flatbuffers::flatc "${room_schema}" "${input}"
      VERBATIM
    )
  else()
    set(original "${OPENHOTLINE_GMX_SOURCE}/rooms/${name}.room.gmx")
    if(NOT EXISTS "${original}")
      message(FATAL_ERROR "Missing room source. Provide ${input} or ${original}.")
    endif()
    add_custom_command(OUTPUT "${output}"
      COMMAND import_openhotline_room "${original}" "${output}"
      DEPENDS import_openhotline_room "${original}"
      VERBATIM
    )
  endif()
  list(APPEND cooked_rooms "${output}")
endforeach()

add_custom_target(export_openhotline_rooms
  COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/resources/export_rooms.py"
          $<TARGET_FILE:import_openhotline_room> $<TARGET_FILE:flatbuffers::flatc> "${room_schema}"
          "${OPENHOTLINE_GMX_SOURCE}" "${OPENHOTLINE_ROOM_SOURCE}" ${room_names}
  DEPENDS import_openhotline_room flatbuffers::flatc
  VERBATIM
)
