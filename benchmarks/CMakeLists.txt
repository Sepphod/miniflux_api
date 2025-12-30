# Benchmark executable
add_executable(miniflux_benchmarks
    benchmark_requests.cpp
)

# Link against the miniflux_api library and Google Benchmark
target_link_libraries(miniflux_benchmarks
    PRIVATE
        miniflux_api
        benchmark::benchmark
        benchmark::benchmark_main  # Provides main() function
)

# Include directories
target_include_directories(miniflux_benchmarks
    PRIVATE
        ${CMAKE_SOURCE_DIR}/include
)

# Copy config file to benchmark directory
configure_file(
    ${CMAKE_SOURCE_DIR}/config/config.json
    ${CMAKE_CURRENT_BINARY_DIR}/config.json
    COPYONLY
)
