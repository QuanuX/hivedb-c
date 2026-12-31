# Copyright (c) 2026 QuanuX
# SPDX-License-Identifier: AGPL-3.0-only
cmake_minimum_required(VERSION 3.31)
project(HiveDBC VERSION 0.2.0 LANGUAGES C CXX)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
if(MSVC)
    set(CMAKE_CXX_STANDARD 20)
else()
    set(CMAKE_CXX_STANDARD 26)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED YES)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

find_package(HiveDB 0.1.0 EXACT CONFIG REQUIRED)

get_target_property(defs HiveDB::hivedb INTERFACE_COMPILE_DEFINITIONS)
set(reader_only OFF)
if("HIVEDB_READER_ONLY=1" IN_LIST defs)
    set(reader_only ON)
endif()
if(DEFINED HIVEDB_READER_ONLY AND ((HIVEDB_READER_ONLY AND NOT reader_only)
                                  OR (reader_only AND NOT HIVEDB_READER_ONLY)))
    message(FATAL_ERROR "Selected HiveDB core mode conflicts with HIVEDB_READER_ONLY")
endif()

# Copyright (c) 2026 QuanuX
# SPDX-License-Identifier: AGPL-3.0-only
add_library(hivedb_c SHARED src/abi/hivedb.cpp)
add_library(HiveDB::c ALIAS hivedb_c)
target_link_libraries(hivedb_c PRIVATE HiveDB::hivedb)
target_compile_definitions(hivedb_c PRIVATE HIVEDB_C_EXPORTS)
target_include_directories(hivedb_c PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/plugins/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
set_target_properties(hivedb_c PROPERTIES
    EXPORT_NAME c
    VERSION 1.0.0 SOVERSION 1
    CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)

# The engine archive also contains C++ and BLAKE3 symbols. Restrict the final
# dynamic symbol table without changing the engine's build flags or its ABI.
if(UNIX)
    set(abi_exports hivedb_abi_version hivedb_v1_status_name
        hivedb_v1_open hivedb_v1_decode hivedb_v1_close hivedb_v1_info
        hivedb_v1_read hivedb_v1_as_of hivedb_v1_receipt
        hivedb_v1_create hivedb_v1_append hivedb_v1_resolve)
    set(abi_file "${CMAKE_CURRENT_BINARY_DIR}/hivedb-c.exports")
    if(APPLE)
        list(JOIN abi_exports "\n_" abi_names)
        file(GENERATE OUTPUT "${abi_file}" CONTENT "_${abi_names}\n")
        target_link_options(hivedb_c PRIVATE "LINKER:-exported_symbols_list,${abi_file}")
    else()
        list(JOIN abi_exports "; " abi_names)
        file(GENERATE OUTPUT "${abi_file}" CONTENT "HIVEDB_C_1 { global: ${abi_names}; local: *; };\n")
        target_link_options(hivedb_c PRIVATE "LINKER:--version-script=${abi_file}")
    endif()
    set_property(TARGET hivedb_c APPEND PROPERTY LINK_DEPENDS "${abi_file}")
endif()

install(TARGETS hivedb_c EXPORT HiveDBCTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES plugins/include/hivedb/hivedb.h DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/hivedb")


set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}")
install(EXPORT ${PROJECT_NAME}Targets NAMESPACE HiveDB:: DESTINATION "${package_dir}")
configure_package_config_file(Config.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake" INSTALL_DESTINATION "${package_dir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
    COMPATIBILITY ExactVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake" DESTINATION "${package_dir}")
install(FILES LICENSE NOTICE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/${PROJECT_NAME}")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/blake3/LICENSE_A2")
    install(DIRECTORY third_party/blake3 DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/${PROJECT_NAME}"
        FILES_MATCHING PATTERN "LICENSE*")
endif()
