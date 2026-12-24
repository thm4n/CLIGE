# One test program per feature: add the name here and create test_<name>.cpp.
set(CLIGE_TESTS
    color
    unicode
    text
    lines_and_boxes
    shapes
    pixels
    panes
    buffer
    ansi
    frame_clock
    screen
    keys
    input
    mouse
    precise_mouse
    label
    progress_bar
    menu
    list
    input_field
    table
    focus
)

foreach(name IN LISTS CLIGE_TESTS)
    add_executable(test_${name} test_${name}.cpp)
    target_link_libraries(test_${name} PRIVATE clige::clige)
    # Tests may look at the library's internals.
    target_include_directories(test_${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${name} COMMAND test_${name})
endforeach()
