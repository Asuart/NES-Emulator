cmake_minimum_required(VERSION 3.22)

project(NES-Emulator VERSION 1.0.0 LANGUAGES C CXX)

option(NES_EMULATOR_BUILD_APP "Build the SDL/ImGui emulator application" ON)
option(NES_EMULATOR_ENABLE_IPO "Enable interprocedural optimization in Release builds" ON)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIGURATION>")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIGURATION>")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIGURATION>")

if(NOT WIN32 AND NOT UNIX)
	message(FATAL_ERROR "NES-Emulator supports Windows and Linux builds only")
endif()

if(NES_EMULATOR_ENABLE_IPO)
	include(CheckIPOSupported)
	check_ipo_supported(RESULT _ipo_supported OUTPUT _ipo_error)
	if(_ipo_supported)
		set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
		set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO ON)
	else()
		message(WARNING "IPO is unavailable: ${_ipo_error}")
	endif()
endif()

add_subdirectory(dependencies)
add_subdirectory(source)
