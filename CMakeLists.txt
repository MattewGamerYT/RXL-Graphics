cmake_minimum_required(VERSION 3.20)
project(RXLGraphics VERSION 0.1.0 LANGUAGES CXX)

option(RXL_BUILD_EXAMPLES "Build RXL Graphics examples" ON)

find_package(Vulkan REQUIRED)
include(FetchContent)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(glfw)

add_library(rxl-graphics src/graphics.cpp)
add_library(RXL::Graphics ALIAS rxl-graphics)
target_compile_features(rxl-graphics PUBLIC cxx_std_20)
target_include_directories(rxl-graphics PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_link_libraries(rxl-graphics PRIVATE Vulkan::Vulkan glfw)

if(RXL_BUILD_EXAMPLES)
  add_executable(rxl-clear examples/clear.cpp)
  target_link_libraries(rxl-clear PRIVATE RXL::Graphics)
endif()

include(GNUInstallDirs)
install(TARGETS rxl-graphics EXPORT RXLGraphicsTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT RXLGraphicsTargets NAMESPACE RXL:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/RXLGraphics)
