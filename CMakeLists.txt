cmake_minimum_required(VERSION 3.20)

project(fastlog VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(CheckCXXSourceCompiles)
include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

find_package(Threads REQUIRED)

add_library(fastlog INTERFACE)
add_library(fastlog::fastlog ALIAS fastlog)

target_compile_features(fastlog INTERFACE cxx_std_20)

target_include_directories(fastlog
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(fastlog INTERFACE Threads::Threads)

option(FASTLOG_BUILD_EXAMPLES "Build fastlog examples" ON)

if(FASTLOG_BUILD_EXAMPLES)
    add_executable(fastlog_example examples/example.cpp)
    target_link_libraries(fastlog_example PRIVATE fastlog::fastlog)
endif()

set(fastlog_cmake_dir
    ${CMAKE_INSTALL_LIBDIR}/cmake/fastlog
)

configure_package_config_file(
    cmake/fastlogConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/fastlogConfig.cmake
    INSTALL_DESTINATION ${fastlog_cmake_dir}
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/fastlogConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(
    TARGETS fastlog
    EXPORT fastlogTargets
)

install(
    DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    EXPORT fastlogTargets
    FILE fastlogTargets.cmake
    NAMESPACE fastlog::
    DESTINATION ${fastlog_cmake_dir}
)

install(
    FILES
        ${CMAKE_CURRENT_BINARY_DIR}/fastlogConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/fastlogConfigVersion.cmake
    DESTINATION ${fastlog_cmake_dir}
)
