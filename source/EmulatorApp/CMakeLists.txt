add_executable(EmulatorApp main.cpp)

target_compile_features(EmulatorApp PRIVATE cxx_std_20)
target_include_directories(EmulatorApp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(EmulatorApp PRIVATE imgui SDL3::SDL3 EmulatorCore)

if(MSVC)
	target_compile_options(EmulatorApp PRIVATE /W4 /permissive-)
else()
	target_compile_options(EmulatorApp PRIVATE -Wall -Wextra -Wpedantic)
endif()

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" PREFIX "EmulatorApp" FILES main.cpp)
