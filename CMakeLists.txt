# SPDX-License-Identifier: GPL-3.0-only
# Drempels Redux v2.0.1; modified 2026-11-29, copyright (c) 2026 MorpheusUK.
# All rights reserved, subject to GNU GPL v3.0. See COPYING and LICENSE.md.
cmake_minimum_required(VERSION 3.24)
project(DrempelsRedux VERSION 2.0.1 LANGUAGES CXX RC)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Drempels Redux requires 64-bit Windows. Configure with -A x64.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(DARKMODELIB_ROOT "I:/darkmodelib" CACHE PATH "Local darkmodelib checkout")
if(NOT EXISTS "${DARKMODELIB_ROOT}/include/Darkmodelib.h")
  message(FATAL_ERROR "Set DARKMODELIB_ROOT to your darkmodelib checkout")
endif()
file(GLOB DMLIB_SOURCES CONFIGURE_DEPENDS "${DARKMODELIB_ROOT}/src/*.cpp")
add_library(darkmodelib STATIC ${DMLIB_SOURCES})
target_include_directories(darkmodelib PUBLIC "${DARKMODELIB_ROOT}/include")
target_compile_definitions(darkmodelib PRIVATE _DARKMODELIB_NO_INI_CONFIG _DARKMODELIB_CUSTOM_MEM=0x002 SUPPORT_UTF8)
add_library(drempels_engine STATIC modern/engine.cpp modern/tga.cpp)
target_include_directories(drempels_engine PUBLIC modern)
add_executable(drempels WIN32 modern/app.cpp modern/presenter.cpp modern/desktop.cpp modern/app.rc modern/version.rc)
set_target_properties(drempels PROPERTIES OUTPUT_NAME DrempelsRedux)
add_executable(drempels_saver WIN32 modern/screensaver.cpp modern/version.rc)
set_target_properties(drempels_saver PROPERTIES OUTPUT_NAME DrempelsRedux SUFFIX .scr)
target_compile_definitions(drempels_saver PRIVATE REDUX_SCREENSAVER)
target_compile_definitions(drempels_saver PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
target_link_libraries(drempels_saver PRIVATE shell32 user32 advapi32)
target_link_libraries(drempels PRIVATE drempels_engine darkmodelib d3d11 dxgi d3dcompiler windowscodecs comctl32 comdlg32 dwmapi uxtheme shlwapi shell32 ole32 advapi32 wtsapi32)
foreach(target darkmodelib drempels_engine drempels)
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 NTDDI_VERSION=0x0A000000)
  target_compile_options(${target} PRIVATE /W4 /utf-8 /Zc:__cplusplus /permissive-)
endforeach()
target_link_options(drempels PRIVATE /MANIFEST:EMBED /MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/modern/app.manifest)
add_custom_command(TARGET drempels POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources/textures" "$<TARGET_FILE_DIR:drempels>/textures")
add_custom_command(TARGET drempels POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
  "${CMAKE_CURRENT_SOURCE_DIR}/COPYING" "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.md" "${CMAKE_CURRENT_SOURCE_DIR}/README.md" "$<TARGET_FILE_DIR:drempels>")
enable_testing()
add_executable(renderer_tests modern/engine_tests.cpp)
target_include_directories(renderer_tests PRIVATE third_party/doctest)
target_link_libraries(renderer_tests PRIVATE drempels_engine)
add_test(NAME renderer COMMAND renderer_tests)
add_executable(host_tests modern/host_tests.cpp)
target_include_directories(host_tests PRIVATE third_party/doctest)
target_compile_definitions(host_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
target_link_libraries(host_tests PRIVATE user32 version)
add_dependencies(host_tests drempels drempels_saver)
add_test(NAME win32_host COMMAND host_tests)
set_tests_properties(renderer win32_host PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
install(TARGETS drempels drempels_saver RUNTIME DESTINATION .)
install(FILES third_party/doctest/LICENSE.txt DESTINATION licenses RENAME doctest-MIT.txt)
install(FILES modern/Drempels-notice.txt DESTINATION licenses)
install(FILES README.md COPYING LICENSE.md DESTINATION .)
install(DIRECTORY docs/ DESTINATION docs FILES_MATCHING PATTERN "*.md")
install(DIRECTORY resources/textures/ DESTINATION textures FILES_MATCHING PATTERN "*.jpg")
install(FILES "${DARKMODELIB_ROOT}/LICENSE.md" DESTINATION licenses RENAME darkmodelib-MPL.txt)
install(FILES "${DARKMODELIB_ROOT}/LICENSE-MIT.md" DESTINATION licenses RENAME darkmodelib-MIT.txt)

# Optional Inno Setup 7 distribution target. Stage only files from install rules,
# so logs, tests, build intermediates, and historical binaries cannot leak in.
find_program(INNO_SETUP_COMPILER NAMES ISCC.exe
  HINTS "$ENV{ProgramFiles}/Inno Setup" "$ENV{ProgramFiles}/Inno Setup 7"
  DOC "Inno Setup 7 command-line compiler")
if(INNO_SETUP_COMPILER)
  add_custom_target(installer
    COMMAND "${CMAKE_COMMAND}" --install "${CMAKE_BINARY_DIR}" --config "$<CONFIG>"
      --prefix "${CMAKE_BINARY_DIR}/installer/staging/$<CONFIG>"
    COMMAND "${INNO_SETUP_COMPILER}"
      "/DAppVersion=${PROJECT_VERSION}"
      "/DPackageDir=${CMAKE_BINARY_DIR}/installer/staging/$<CONFIG>"
      "/DInstallerOutputDir=${CMAKE_BINARY_DIR}/installer"
      "${CMAKE_CURRENT_SOURCE_DIR}/installer/DrempelsRedux.iss"
    DEPENDS drempels drempels_saver
    COMMENT "Building Drempels Redux installation wizard"
    VERBATIM)
endif()

# Preserve README links in developer runtime folders as well as distributions.
add_custom_command(TARGET drempels POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
  "${CMAKE_CURRENT_SOURCE_DIR}/docs" "$<TARGET_FILE_DIR:drempels>/docs")

