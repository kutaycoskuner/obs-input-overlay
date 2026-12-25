# -----------------------------------------------------------------------------------------
#   author          : Kutay Coskuner
#   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
#   last update     : 2026-12-25
#   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
#                     Check outputs before relying on them.
# -----------------------------------------------------------------------------------------
# Builds the OBS addon obs-input-overlay.dll (Windows, 64-bit) and its test.
#
# Requires: CMake 3.24+ and a 64-bit C++17 compiler: Clang or GCC for MinGW (MSYS2), or Visual
# Studio 2022. Which one, and where, is in CMakePresets.json and your CMakeUserPresets.json.
#
# OBS itself isn't built or needed here: its headers are downloaded (once, for all presets),
# and obs.def lists the OBS functions used, from which the import library is made. An addon
# loads in the OBS version of its headers and newer ones, so OBS_VERSION stays low.
#
# Run (from the project root): python scripts/tasks.py --build
# Result: addon/build/<preset>/obs-input-overlay.dll, installed by scripts/install_addon.py
# -----------------------------------------------------------------------------------------

cmake_minimum_required(VERSION 3.24)
# the version of the packages; a release's tag must match it (.github/workflows/release.yml)
project(obs-input-overlay VERSION 0.11.0 LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
	message(FATAL_ERROR "Needs a 64-bit Windows compiler, this one isn't: ${CMAKE_CXX_COMPILER}")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Linked by every target, so the compiler's settings are in one place.
add_library(build_settings INTERFACE)
if(MSVC)
	target_compile_options(build_settings INTERFACE /W4 /permissive- /utf-8 /external:W0)
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
	target_compile_options(build_settings INTERFACE -Wall -Wextra)
	target_link_options(build_settings INTERFACE -static)
endif() # both: the C++ runtime goes into the DLL, so nothing else has to be installed

# ----------------------------------------------------------------------------------------
#   OBS: headers and import library
# ----------------------------------------------------------------------------------------

set(OBS_VERSION 31.1.1)
set(OBS_SHA256 2c8427c10b55ac6d68008df2e9a3e82f4647aaad18f105e30d4713c2de678ccf)
set(OBS_DOWNLOAD ${CMAKE_CURRENT_SOURCE_DIR}/build/obs-headers) # shared by all presets
set(OBS_HEADERS ${OBS_DOWNLOAD}/obs-studio-${OBS_VERSION}/libobs)
if(NOT EXISTS ${OBS_DOWNLOAD}/${OBS_VERSION}.done)
	message(STATUS "Downloading the OBS ${OBS_VERSION} headers")
	# Some CMake builds (e.g. Strawberry Perl's) have no certificates to check the server with;
	# the checksum is what makes sure that exactly this file arrived.
	file(DOWNLOAD https://github.com/obsproject/obs-studio/archive/refs/tags/${OBS_VERSION}.zip
		${OBS_DOWNLOAD}/obs.zip EXPECTED_HASH SHA256=${OBS_SHA256} TLS_VERIFY OFF)
	file(ARCHIVE_EXTRACT INPUT ${OBS_DOWNLOAD}/obs.zip DESTINATION ${OBS_DOWNLOAD} PATTERNS "*/libobs/*.h")
	file(REMOVE ${OBS_DOWNLOAD}/obs.zip)
	file(TOUCH ${OBS_DOWNLOAD}/${OBS_VERSION}.done)
endif()
# a header OBS generates in its own build; an addon needs none of its values
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/generated/obsconfig.h CONTENT "#pragma once\n")

set(OBS_DEF ${CMAKE_CURRENT_SOURCE_DIR}/obs.def)
if(MSVC)
	set(OBS_LIB ${CMAKE_CURRENT_BINARY_DIR}/obs.lib)
	set(MAKE_OBS_LIB ${CMAKE_AR} /nologo /def:${OBS_DEF} /machine:x64 /out:${OBS_LIB})
else()
	set(OBS_LIB ${CMAKE_CURRENT_BINARY_DIR}/libobs.dll.a)
	set(MAKE_OBS_LIB ${CMAKE_DLLTOOL} -m i386:x86-64 -D obs.dll -d ${OBS_DEF} -l ${OBS_LIB})
endif()
add_custom_command(OUTPUT ${OBS_LIB} COMMAND ${MAKE_OBS_LIB} DEPENDS ${OBS_DEF} VERBATIM)

# ----------------------------------------------------------------------------------------
#   The addon
# ----------------------------------------------------------------------------------------

add_library(obs-input-overlay MODULE
	src/plugin.cpp
	src/overlay-source.cpp
	src/overlay-source.hpp
	src/input-reader.cpp
	src/input-reader.hpp
	src/key-codes.hpp
	${OBS_LIB}
)
target_compile_definitions(obs-input-overlay PRIVATE UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(obs-input-overlay SYSTEM PRIVATE ${OBS_HEADERS} ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(obs-input-overlay PRIVATE build_settings ${OBS_LIB} user32)
set_target_properties(obs-input-overlay PROPERTIES
	PREFIX "" # MinGW compilers would name it libobs-input-overlay.dll
	# the same place for every compiler; $<1:> keeps Visual Studio from adding Release/
	LIBRARY_OUTPUT_DIRECTORY $<1:${CMAKE_CURRENT_BINARY_DIR}>
)

# ----------------------------------------------------------------------------------------
#   Tests, run by ctest
# ----------------------------------------------------------------------------------------

include(CTest) # defines BUILD_TESTING (ON by default)
if(BUILD_TESTING)
	add_executable(test_key_codes tests/test_key_codes.cpp)
	target_include_directories(test_key_codes PRIVATE src)
	target_link_libraries(test_key_codes PRIVATE build_settings)
	add_test(NAME key_codes COMMAND test_key_codes ${CMAKE_CURRENT_SOURCE_DIR}/../src/keyboards.js)
endif()
