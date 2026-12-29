set(_core_sources
	APU.cpp APU.h
	Bus.cpp Bus.h
	CPU.cpp CPU.h
	Color.cpp Color.h
	Globals.h
	IO.cpp IO.h
	MMC.cpp MMC.h
	MMC1.cpp MMC1.h
	NMAP.cpp NMAP.h
	NESEmulator.cpp NESEmulator.h
	OAMEntry.h
	PPU.cpp PPU.h
	ROMHeader.h
	Texture.h
)

add_library(EmulatorCore STATIC ${_core_sources})

target_compile_features(EmulatorCore PUBLIC cxx_std_20)
target_include_directories(EmulatorCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../")

if(MSVC)
	target_compile_options(EmulatorCore PRIVATE /W4 /permissive-)
else()
	target_compile_options(EmulatorCore PRIVATE -Wall -Wextra -Wpedantic)
endif()

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" PREFIX "EmulatorCore" FILES ${_core_sources})
