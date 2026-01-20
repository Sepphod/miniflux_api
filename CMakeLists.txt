cmake_minimum_required(VERSION 3.25)

# Compiler selection (must be set BEFORE project())
option(USE_GCC_ON_LINUX "Use GCC/G++ on Linux instead of Clang" OFF)

if(APPLE)
    # Use Clang compiler from Homebrew
    # You can find them with: brew --prefix llvm
    set(CMAKE_C_COMPILER "/opt/homebrew/opt/llvm/bin/clang")
    set(CMAKE_CXX_COMPILER "/opt/homebrew/opt/llvm/bin/clang++")
elseif(UNIX AND USE_GCC_ON_LINUX)
    set(CMAKE_C_COMPILER "gcc")
    set(CMAKE_CXX_COMPILER "g++")
endif()

project(miniflux_api VERSION 0.2.0 LANGUAGES CXX)

# Use Boost's native config files instead of FindBoost module
if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

# Set C++23 standard
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Generate compile_commands.json for tools like clangd and clang-tidy
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Add compiler flags
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")

# Code coverage option
option(ENABLE_COVERAGE "Enable code coverage" OFF)
if(ENABLE_COVERAGE)
    message(STATUS "Code coverage enabled")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --coverage -fprofile-instr-generate -fcoverage-mapping")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --coverage")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} --coverage")
endif()

# Sanitizer options
option(ENABLE_ASAN "Enable AddressSanitizer" OFF)
option(ENABLE_TSAN "Enable ThreadSanitizer" OFF)
option(ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer" OFF)
option(ENABLE_MSAN "Enable MemorySanitizer" OFF)

# AddressSanitizer
if(ENABLE_ASAN)
    message(STATUS "AddressSanitizer enabled")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address -fno-omit-frame-pointer -g")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=address")
endif()

# ThreadSanitizer
if(ENABLE_TSAN)
    message(STATUS "ThreadSanitizer enabled")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=thread -fno-omit-frame-pointer -g")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=thread")
endif()

# UndefinedBehaviorSanitizer
if(ENABLE_UBSAN)
    message(STATUS "UndefinedBehaviorSanitizer enabled")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=undefined -fno-omit-frame-pointer -g")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=undefined")
endif()

# MemorySanitizer
if(ENABLE_MSAN)
    message(STATUS "MemorySanitizer enabled")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=memory -fno-omit-frame-pointer -g")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=memory")
endif()

# Google Benchmark option
option(ENABLE_BENCHMARKING "Enable Google Benchmark for performance testing" OFF)
if(ENABLE_BENCHMARKING)
    message(STATUS "Google Benchmark enabled")
    
    # Fetch Google Benchmark
    # include(FetchContent)
    # FetchContent_Declare(
    #     benchmark
    #     GIT_REPOSITORY https://github.com/google/benchmark.git
    #     GIT_TAG v1.8.3  # Latest stable version
    # )
    find_package(benchmark REQUIRED)
    # Disable benchmark testing and integration with GoogleTest
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    
    # FetchContent_MakeAvailable(benchmark)
    
    # Add benchmarks subdirectory
    add_subdirectory(benchmarks)
endif()

# Find OpenSSL (required for HTTPS)
find_package(OpenSSL REQUIRED)

# Find Boost (Beast and Asio are header-only, but Log needs linking)
find_package(Boost 1.74 REQUIRED COMPONENTS log log_setup)

# nlohmann/json - can be found via find_package or header-only
find_package(nlohmann_json 3.11.0 REQUIRED)

# Library source files
set(LIBRARY_SOURCES
    src/miniflux_client.cpp
    src/config_manager.cpp
)

# Library header files
set(LIBRARY_HEADERS
    include/config_manager.hpp
    include/miniflux_client.hpp
    include/logger.hpp
)

# Create the library
add_library(${PROJECT_NAME} STATIC ${LIBRARY_SOURCES} ${LIBRARY_HEADERS})

# Link libraries
target_link_libraries(${PROJECT_NAME} 
    PUBLIC 
        OpenSSL::SSL 
        OpenSSL::Crypto
        Boost::boost
        Boost::log
        Boost::log_setup
        nlohmann_json::nlohmann_json
)

# Set include directories
target_include_directories(${PROJECT_NAME}
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Set library properties
set_target_properties(${PROJECT_NAME} PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    PUBLIC_HEADER "${LIBRARY_HEADERS}"
)

# Copy example config to build directory
configure_file(
    ${CMAKE_SOURCE_DIR}/config/config.json
    ${CMAKE_BINARY_DIR}/config.json
    COPYONLY
)
# Optional: Build examples
option(BUILD_EXAMPLES "Build example programs" ON)
if(BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# Optional: Build tests
option(BUILD_TESTS "Build unit tests" ON)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Coverage target
if(ENABLE_COVERAGE AND BUILD_TESTS)
    # Find gcovr
    find_program(GCOVR_PATH gcovr)
    if(NOT GCOVR_PATH)
        message(WARNING "gcovr not found! Coverage report generation will not be available.")
    else()
        message(STATUS "Found gcovr: ${GCOVR_PATH}")
        
        # Add custom target for coverage
        add_custom_target(coverage
            COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/coverage
            COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
            COMMAND ${GCOVR_PATH}
                --root ${CMAKE_SOURCE_DIR}
                --filter ${CMAKE_SOURCE_DIR}/src/
                --filter ${CMAKE_SOURCE_DIR}/include/
                --exclude-unreachable-branches
                --exclude-throw-branches
                --html --html-details
                --output ${CMAKE_BINARY_DIR}/coverage/index.html
                --print-summary
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Generating code coverage report..."
            VERBATIM
        )
        
        # Add custom target for coverage with text output
        add_custom_target(coverage-text
            COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
            COMMAND ${GCOVR_PATH}
                --root ${CMAKE_SOURCE_DIR}
                --filter ${CMAKE_SOURCE_DIR}/src/
                --filter ${CMAKE_SOURCE_DIR}/include/
                --exclude-unreachable-branches
                --exclude-throw-branches
                --print-summary
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Generating code coverage summary..."
            VERBATIM
        )
    endif()
endif()

# Optional: Enable clang-tidy
option(ENABLE_CLANG_TIDY "Enable clang-tidy analysis" OFF)
if(ENABLE_CLANG_TIDY)
    # Try to find clang-tidy in LLVM directory first, then in PATH
    find_program(CLANG_TIDY_COMMAND 
        NAMES clang-tidy
        PATHS /opt/homebrew/opt/llvm/bin
        NO_DEFAULT_PATH
    )
    if(NOT CLANG_TIDY_COMMAND)
        find_program(CLANG_TIDY_COMMAND NAMES clang-tidy)
    endif()
    
    if(CLANG_TIDY_COMMAND)
        set_target_properties(${PROJECT_NAME} PROPERTIES
            CXX_CLANG_TIDY "${CLANG_TIDY_COMMAND}"
        )
        message(STATUS "clang-tidy enabled: ${CLANG_TIDY_COMMAND}")
    else()
        message(WARNING "clang-tidy requested but not found. Install with: brew install llvm")
    endif()
endif()

# Installation rules
install(TARGETS ${PROJECT_NAME}
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    PUBLIC_HEADER DESTINATION include/miniflux_api
)

