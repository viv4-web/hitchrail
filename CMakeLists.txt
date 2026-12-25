cmake_minimum_required(VERSION 3.20)
project(Hitchrail VERSION 1.1.0 LANGUAGES CXX)

# Pre-release label shown in the log and the zip name. Empty it for a final release.
set(HITCHRAIL_VERSION_SUFFIX "-exp2" CACHE STRING "Version suffix, e.g. -m1")
set(HITCHRAIL_VERSION_FULL "${PROJECT_VERSION}${HITCHRAIL_VERSION_SUFFIX}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
  message(FATAL_ERROR "Hitchrail is a Windows ASI. Cross-compile with -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake")
endif()

# Generated headers: version and the default INI (single source: dist/Hitchrail.ini).
file(READ "${CMAKE_SOURCE_DIR}/dist/Hitchrail.ini" HITCHRAIL_DEFAULT_INI)
configure_file(src/Version.h.in "${CMAKE_BINARY_DIR}/generated/Version.h" @ONLY)
configure_file(src/DefaultIni.h.in "${CMAKE_BINARY_DIR}/generated/DefaultIni.h" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/dist/Hitchrail.ini")

add_library(Hitchrail SHARED
  src/main.cpp
  src/StorageJson.cpp
  src/Config.cpp
  src/Log.cpp
  src/ScriptHook.cpp
  src/Context.cpp
  src/HorseSnapshot.cpp
  src/HorseRestore.cpp
  src/StableOps.cpp
  src/StoryGate.cpp
  src/GlobalsDump.cpp
  src/HorseLog.cpp
  src/Storage.cpp
  src/Menu.cpp
  src/NameProbe.cpp
  src/HorseKeeper.cpp
    src/UiPrompt.cpp)

# Import library for ScriptHookRDR2.dll, generated from our own export list. No Script Hook SDK involved.
find_program(HITCHRAIL_DLLTOOL NAMES x86_64-w64-mingw32-dlltool dlltool REQUIRED)
set(SH_DEF "${CMAKE_SOURCE_DIR}/src/scripthook/ScriptHookRDR2.def")
set(SH_IMPLIB "${CMAKE_BINARY_DIR}/libScriptHookRDR2.dll.a")
add_custom_command(
  OUTPUT "${SH_IMPLIB}"
  COMMAND "${HITCHRAIL_DLLTOOL}" -m i386:x86-64 --input-def "${SH_DEF}" --dllname ScriptHookRDR2.dll --output-lib "${SH_IMPLIB}"
  DEPENDS "${SH_DEF}"
  COMMENT "Generating import library for ScriptHookRDR2.dll")
add_custom_target(scripthook_implib DEPENDS "${SH_IMPLIB}")
add_dependencies(Hitchrail scripthook_implib)

set_target_properties(Hitchrail PROPERTIES PREFIX "" OUTPUT_NAME "Hitchrail" SUFFIX ".asi")
target_include_directories(Hitchrail PRIVATE src "${CMAKE_BINARY_DIR}/generated")
target_include_directories(Hitchrail SYSTEM PRIVATE third_party)
target_compile_definitions(Hitchrail PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(Hitchrail PRIVATE -Wall -Wextra)
target_link_options(Hitchrail PRIVATE -static -static-libgcc -static-libstdc++ -Wl,--exclude-all-symbols)
target_link_libraries(Hitchrail PRIVATE "${SH_IMPLIB}" version)

# `ninja package` -> build/Hitchrail-<version>.zip
set(STAGE "${CMAKE_BINARY_DIR}/stage")
set(ZIP_NAME "Hitchrail-${HITCHRAIL_VERSION_FULL}.zip")
add_custom_target(package
  COMMAND ${CMAKE_COMMAND} -E rm -rf "${STAGE}"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${STAGE}"
  COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:Hitchrail>" "${STAGE}/Hitchrail.asi"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/dist/Hitchrail.ini" "${STAGE}/Hitchrail.ini.example"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/README.md" "${STAGE}/README.md"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/LICENSE" "${STAGE}/LICENSE"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" "${STAGE}/THIRD_PARTY_NOTICES.md"
  COMMAND ${CMAKE_COMMAND} -E rm -f "${CMAKE_BINARY_DIR}/${ZIP_NAME}"
  COMMAND ${CMAKE_COMMAND} -E chdir "${STAGE}" ${CMAKE_COMMAND} -E tar cf "${CMAKE_BINARY_DIR}/${ZIP_NAME}" --format=zip -- Hitchrail.asi Hitchrail.ini.example README.md LICENSE THIRD_PARTY_NOTICES.md
  DEPENDS Hitchrail
  COMMENT "Packaging ${ZIP_NAME}")
