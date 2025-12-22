# Example programs

add_executable(basic_example basic_example.cpp)
target_link_libraries(basic_example PRIVATE miniflux_api)

# Copy executable to build root for easier running
set_target_properties(basic_example PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)
