# Writes Resources/Build.plist into the app bundle in BUNDLE: the number from BUILD_NUMBER_FILE and the time of the
# build. The About window shows them. CMake writes Info.plist again whenever it configures, so the stamp lies apart.
file(STRINGS "${BUILD_NUMBER_FILE}" number LIMIT_COUNT 1)
string(TIMESTAMP date "%Y-%m-%dT%H:%M:%SZ" UTC)
configure_file("${CMAKE_CURRENT_LIST_DIR}/Build.plist.in" "${BUNDLE}/Contents/Resources/Build.plist" @ONLY)
