# Writes the number of commits behind the sources in SOURCE_DIR to OUTPUT. It writes 0 where git does not know the
# number: without git, in an archive of the sources and in a shallow clone, which has only a part of the history.
# The file changes only with the number, so the app is linked again only after a commit.
set(count 0)
if(GIT_EXECUTABLE)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" -C "${SOURCE_DIR}" rev-parse --is-shallow-repository
    OUTPUT_VARIABLE shallow
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
  if(shallow STREQUAL "false")
    execute_process(
      COMMAND "${GIT_EXECUTABLE}" -C "${SOURCE_DIR}" rev-list --count HEAD
      RESULT_VARIABLE status
      OUTPUT_VARIABLE commits
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
    if(status EQUAL 0 AND commits MATCHES "^[1-9][0-9]*$")
      set(count "${commits}")
    endif()
  endif()
endif()
file(CONFIGURE OUTPUT "${OUTPUT}" CONTENT "${count}\n")
