# The macOS app checks for new releases with Sparkle, see "Releases" in docs/building.md.

# The page with the releases of the game, such as https://github.com/<owner>/<repo>/releases. Each release has the app
# and appcast.xml, which names it. Empty turns the check for updates off.
set(OPENHOTLINE_RELEASES "")

# The release archive holds the framework and the generate_keys and generate_appcast tools of scripts/make_release.sh.
include(FetchContent)
FetchContent_Declare(sparkle
  URL https://github.com/sparkle-project/Sparkle/releases/download/2.10.1/Sparkle-2.10.1.tar.xz
  URL_HASH SHA256=1a856d2a9edb8e628de88121d7be04cf0e2167f8641650b78fca00b14244cf27
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SOURCE_SUBDIR no-cmake-project
)
FetchContent_MakeAvailable(sparkle)
set(sparkle_framework "${sparkle_SOURCE_DIR}/Sparkle.framework")

# GitHub sends latest/download to the files of the newest release.
if(OPENHOTLINE_RELEASES STREQUAL "")
  set(OPENHOTLINE_UPDATE_FEED "")
else()
  string(REGEX REPLACE "/+$" "" releases "${OPENHOTLINE_RELEASES}")
  set(OPENHOTLINE_UPDATE_FEED "${releases}/latest/download/appcast.xml")
endif()
# The public half of the Ed25519 key that signs the updates. The private half is in the keychain of the release
# machine, under the account openhotline.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/SparklePublicKey.txt" OPENHOTLINE_UPDATE_KEY LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/SparklePublicKey.txt")
