cmake_minimum_required(VERSION 3.25)

set(TXTCHARTPP_VERSION "1.0.0")

project(txtchartpp VERSION ${TXTCHARTPP_VERSION} LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    option(BUILD_TEST "Enable tests (legacy alias of TXTCHARTPP_BUILD_TESTS)" ON)
    option(TXTCHARTPP_BUILD_TESTS "Enable txtchartpp tests" ${BUILD_TEST})
    if(NOT BUILD_TEST)
        set(TXTCHARTPP_BUILD_TESTS OFF)
    endif()
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
else()
    option(TXTCHARTPP_BUILD_TESTS "Enable txtchartpp tests" OFF)
endif()
option(ENABLE_WASI_MINIMAL "Enable WASI minimal (no exceptions) mode - wasi-sdk wasm32-wasip1 assumed" OFF)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(txtchartpp INTERFACE)
add_library(txtchartpp::txtchartpp ALIAS txtchartpp)
target_compile_features(txtchartpp INTERFACE cxx_std_20)
if(ENABLE_WASI_MINIMAL)
    target_compile_definitions(txtchartpp INTERFACE TXTCHARTPP_WASI_MINIMAL=1)
endif()

target_include_directories(txtchartpp INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(TXTCHARTPP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()

install(TARGETS txtchartpp
    EXPORT txtchartppTargets
)
install(DIRECTORY
    ${CMAKE_CURRENT_SOURCE_DIR}/include/txtchartpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/txtchartppConfigVersion.cmake"
    VERSION ${TXTCHARTPP_VERSION}
    COMPATIBILITY SameMajorVersion
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/txtchartppConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/txtchartppConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/txtchartpp"
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/txtchartppConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/txtchartppConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/txtchartpp"
)

install(EXPORT txtchartppTargets
    FILE txtchartppTargets.cmake
    NAMESPACE txtchartpp::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/txtchartpp"
)
