cmake_minimum_required(VERSION 3.21)
project(QuirewiseArchive VERSION 0.9.0 LANGUAGES C)

# Archive provider. The v0.3 archive readers are absorbed into src/v03 and
# compiled under the qwarchive_* namespace; there is no bridge, prefix script
# or dependency on the restored install tree.

option(QUIREWISE_BUILD_SHARED "Build Quirewise libraries as shared libraries" OFF)
if(QUIREWISE_BUILD_SHARED)
    set(QW_LIBRARY_TYPE SHARED)
else()
    set(QW_LIBRARY_TYPE STATIC)
endif()

include(CTest)
include(GNUInstallDirs)

if(NOT TARGET Quirewise::Core)
    if(QUIREWISE_CORE_SOURCE_DIR)
        add_subdirectory("${QUIREWISE_CORE_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/quirewise-core")
    else()
        find_package(QuirewiseCore CONFIG REQUIRED)
    endif()
endif()
if(NOT TARGET Quirewise::Types)
    if(QUIREWISE_TYPES_SOURCE_DIR)
        add_subdirectory("${QUIREWISE_TYPES_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/quirewise-types")
    else()
        find_package(QuirewiseTypes CONFIG REQUIRED)
    endif()
endif()
if(NOT TARGET Quirewise::Deflate)
    if(QUIREWISE_DEFLATE_SOURCE_DIR)
        add_subdirectory("${QUIREWISE_DEFLATE_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/quirewise-deflate")
    else()
        find_package(QuirewiseDeflate CONFIG REQUIRED)
    endif()
endif()
if(NOT TARGET Quirewise::Lzma)
    if(QUIREWISE_LZMA_SOURCE_DIR)
        add_subdirectory("${QUIREWISE_LZMA_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/quirewise-lzma")
    else()
        find_package(QuirewiseLzma CONFIG REQUIRED)
    endif()
endif()

file(GLOB_RECURSE QW_ARCHIVE_ABSORBED CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/v03/*.c")

add_library(quirewise_archive ${QW_LIBRARY_TYPE}
    src/archive_provider.c
    src/archive_reader.c
    src/archive_image_name.c
    ${QW_ARCHIVE_ABSORBED})
add_library(Quirewise::Archive ALIAS quirewise_archive)
set_target_properties(quirewise_archive PROPERTIES
    EXPORT_NAME Archive
    POSITION_INDEPENDENT_CODE ON
    C_STANDARD 11
    C_STANDARD_REQUIRED ON)
target_compile_features(quirewise_archive PUBLIC c_std_11)
target_compile_definitions(quirewise_archive PRIVATE
    QUIREWISE_STANDALONE_ARCHIVE=1
    QUIREWISE_STANDALONE_RAR=1
    QUIREWISE_STANDALONE_SEVEN_ZIP=1)
target_include_directories(quirewise_archive
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/v03/archive/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/v03/archive/src/core"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/v03/archive/src/formats/archive")
target_link_libraries(quirewise_archive
    PUBLIC Quirewise::Core
    PRIVATE Quirewise::Types Quirewise::Deflate Quirewise::Lzma)

if(MSVC)
    target_compile_options(quirewise_archive PRIVATE /W4)
else()
    target_compile_options(quirewise_archive PRIVATE -Wall -Wextra -Wpedantic
        -Wshadow -Wstrict-prototypes -Wmissing-prototypes)
endif()

include(CMakePackageConfigHelpers)
install(TARGETS quirewise_archive EXPORT QuirewiseArchiveTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    PATTERN "internal" EXCLUDE)
install(FILES LICENSE README.md
    DESTINATION "${CMAKE_INSTALL_DATADIR}/doc/QuirewiseArchive")
install(EXPORT QuirewiseArchiveTargets
    FILE QuirewiseArchiveTargets.cmake
    NAMESPACE Quirewise::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseArchive")
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/QuirewiseArchiveConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseArchiveConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseArchive")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseArchiveConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseArchiveConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseArchiveConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseArchive")

if(BUILD_TESTING)
    add_executable(quirewise_archive_test tests/archive_test.c)
    target_compile_features(quirewise_archive_test PRIVATE c_std_11)
    target_link_libraries(quirewise_archive_test PRIVATE Quirewise::Archive)
    target_compile_definitions(quirewise_archive_test PRIVATE
        QW_ARCHIVE_TEST_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/sample.zip")
    add_test(NAME quirewise_archive COMMAND quirewise_archive_test)

    add_executable(test_archive_compression tests/test_archive_compression.c)
    target_compile_features(test_archive_compression PRIVATE c_std_11)
    target_include_directories(test_archive_compression PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/v03/archive/src/formats/archive")
    target_link_libraries(test_archive_compression PRIVATE
        Quirewise::Archive Quirewise::Types Quirewise::Deflate Quirewise::Lzma)
    add_test(NAME archive_compression_migration COMMAND test_archive_compression)

    add_executable(quirewise_archive_fuzz_smoke tests/archive_fuzz_smoke.c)
    target_compile_features(quirewise_archive_fuzz_smoke PRIVATE c_std_11)
    target_link_libraries(quirewise_archive_fuzz_smoke PRIVATE Quirewise::Archive)
    add_test(NAME quirewise_archive_fuzz_smoke COMMAND quirewise_archive_fuzz_smoke)
endif()
