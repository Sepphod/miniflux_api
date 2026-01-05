# Example programs

# Find FTXUI
find_package(ftxui REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/examples/include)

add_executable(basic_example basic_example.cpp ui_manager.cpp)

target_link_libraries(basic_example
    PRIVATE 
        miniflux_api
        ftxui::screen
        ftxui::dom
        ftxui::component
)

# Copy executable to build root for easier running
set_target_properties(basic_example PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)

# Parallel requests example
add_executable(parallel_example parallel_example.cpp)

target_link_libraries(parallel_example
    PRIVATE 
        miniflux_api
)

set_target_properties(parallel_example PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)

# Batch entries example
add_executable(batch_entries_example batch_entries_example.cpp)

target_link_libraries(batch_entries_example
    PRIVATE 
        miniflux_api
)

set_target_properties(batch_entries_example PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)

# Auto-refresh example
add_executable(auto_refresh_example auto_refresh_example.cpp)

target_link_libraries(auto_refresh_example
    PRIVATE 
        miniflux_api
)

set_target_properties(auto_refresh_example PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)
