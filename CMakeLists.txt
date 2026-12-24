cmake_minimum_required(VERSION 3.20)

project(clige
    VERSION 0.1.0
    DESCRIPTION "Command Line Interface Graphics Engine"
    LANGUAGES CXX
)

# Examples and install rules are on only when CLIGE is the project being built,
# not when it is pulled into another project with FetchContent/add_subdirectory.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(CLIGE_IS_TOP_LEVEL ON)
    # Writes build/compile_commands.json, which editors read to understand
    # the code (go to definition, find references).
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
else()
    set(CLIGE_IS_TOP_LEVEL OFF)
endif()

option(CLIGE_BUILD_EXAMPLES "Build the example programs" ${CLIGE_IS_TOP_LEVEL})
option(CLIGE_BUILD_TESTS "Build the unit tests" ${CLIGE_IS_TOP_LEVEL})
option(CLIGE_INSTALL "Generate install rules" ${CLIGE_IS_TOP_LEVEL})
option(CLIGE_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(NOT UNIX)
    message(FATAL_ERROR "CLIGE supports Linux and macOS for now. Windows is on the roadmap.")
endif()

if(CLIGE_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# ---- library ---------------------------------------------------------------

add_library(clige
    src/ansi.cpp
    src/canvas.cpp
    src/events.cpp
    src/focus.cpp
    src/grid.cpp
    src/input_field.cpp
    src/label.cpp
    src/pixels.cpp
    src/progress_bar.cpp
    src/rows.cpp
    src/screen.cpp
    src/table.cpp
    src/terminal_posix.cpp
    src/text_fit.cpp
    src/unicode.cpp
)
add_library(clige::clige ALIAS clige)

target_compile_features(clige PUBLIC cxx_std_20)
set_target_properties(clige PROPERTIES CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

target_include_directories(clige
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(clige PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---- examples --------------------------------------------------------------

if(CLIGE_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# ---- tests -----------------------------------------------------------------

if(CLIGE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ---- install: lets users write find_package(clige) -------------------------

if(CLIGE_INSTALL)
    include(CMakePackageConfigHelpers)

    install(TARGETS clige EXPORT cligeTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

    install(EXPORT cligeTargets
        NAMESPACE clige::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/clige
    )

    configure_package_config_file(
        cmake/cligeConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/cligeConfig.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/clige
    )
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/cligeConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/cligeConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/cligeConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/clige
    )
endif()
