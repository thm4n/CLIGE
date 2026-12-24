# One executable per example: add the file name (without .cpp) to this list.
set(CLIGE_EXAMPLES
    hello
    keys
    orbit
    paint
    tour
    widgets
    table
)

foreach(example IN LISTS CLIGE_EXAMPLES)
    add_executable(${example} ${example}.cpp)
    target_link_libraries(${example} PRIVATE clige::clige)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${example} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
