cmake_minimum_required(VERSION 3.21)
project(GxtEditor VERSION 4.0.0 LANGUAGES CXX)
include(FetchContent)
if(POLICY CMP0169)
  cmake_policy(SET CMP0169 OLD)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(FETCHCONTENT_QUIET ON)
FetchContent_Declare(imgui URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.9b.tar.gz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
  FetchContent_Populate(imgui)
endif()
add_library(imgui_backend STATIC
  \${imgui_SOURCE_DIR}/imgui.cpp
  \${imgui_SOURCE_DIR}/imgui_draw.cpp
  \${imgui_SOURCE_DIR}/imgui_tables.cpp
  \${imgui_SOURCE_DIR}/imgui_widgets.cpp
  \${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
  \${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui_backend PUBLIC \${imgui_SOURCE_DIR})
target_compile_definitions(imgui_backend PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
add_executable(GxtEditor WIN32 src/main.cpp)
target_compile_definitions(GxtEditor PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_libraries(GxtEditor PRIVATE imgui_backend d3d11 dxgi d3dcompiler comdlg32 shell32 ole32 imm32 dwmapi)
if(MSVC)
  target_compile_options(GxtEditor PRIVATE /O2 /W4 /permissive-)
  target_link_options(GxtEditor PRIVATE /OPT:REF /OPT:ICF /INCREMENTAL:NO)
endif()
set_target_properties(GxtEditor PROPERTIES OUTPUT_NAME "GxtEditor")
