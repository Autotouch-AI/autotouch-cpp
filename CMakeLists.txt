cmake_minimum_required(VERSION 3.15)
project(autotouch VERSION 0.1.1 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(autotouch INTERFACE)
add_library(autotouch::autotouch ALIAS autotouch)

target_compile_features(autotouch INTERFACE cxx_std_17)
target_include_directories(autotouch INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

option(AUTOTOUCH_BUILD_TESTS "Build Autotouch C++ SDK unit tests" ON)
if(AUTOTOUCH_BUILD_TESTS)
    include(CTest)
    if(BUILD_TESTING)
        add_executable(autotouch_tests tests/test_client.cpp)
        target_link_libraries(autotouch_tests PRIVATE autotouch::autotouch)
        if(MSVC)
            target_compile_options(autotouch_tests PRIVATE /W4 /WX)
        else()
            target_compile_options(autotouch_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endif()
        add_test(NAME autotouch_tests COMMAND autotouch_tests)
    endif()
endif()

install(TARGETS autotouch EXPORT autotouchTargets)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT autotouchTargets
    FILE autotouchTargets.cmake
    NAMESPACE autotouch::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/autotouch
)

configure_package_config_file(
    cmake/autotouchConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/autotouchConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/autotouch
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/autotouchConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
    ARCH_INDEPENDENT
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/autotouchConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/autotouchConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/autotouch
)
