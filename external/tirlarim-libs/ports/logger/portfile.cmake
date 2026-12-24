# scripts/sync-external.sh copies the sources into external/tirlarim-libs.
get_filename_component(SOURCE_PATH "${CURRENT_PORT_DIR}/../.." ABSOLUTE)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}/logger"
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup()
