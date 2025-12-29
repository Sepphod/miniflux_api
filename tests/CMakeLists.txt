# Tests inherit the Clang compiler from parent CMakeLists.txt
# Compiler: /opt/homebrew/opt/llvm/bin/clang++

# Save current CXX flags and ensure libc++ is used for Google Test
set(SAVED_CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS})
set(SAVED_CMAKE_EXE_LINKER_FLAGS ${CMAKE_EXE_LINKER_FLAGS})

# Fetch Google Test
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
    FIND_PACKAGE_ARGS NAMES GTest
)

# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

# Ensure Google Test uses the same C++ standard and stdlib as our project
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

FetchContent_MakeAvailable(googletest)

# Apply libc++ flags to Google Test targets
target_compile_options(gtest PRIVATE -stdlib=libc++)
target_link_options(gtest PRIVATE -stdlib=libc++)
target_compile_options(gtest_main PRIVATE -stdlib=libc++)
target_link_options(gtest_main PRIVATE -stdlib=libc++)
target_compile_options(gmock PRIVATE -stdlib=libc++)
target_link_options(gmock PRIVATE -stdlib=libc++)
target_compile_options(gmock_main PRIVATE -stdlib=libc++)
target_link_options(gmock_main PRIVATE -stdlib=libc++)

# Suppress warnings from Google Test library
target_compile_options(gtest PRIVATE -Wno-character-conversion)
target_compile_options(gtest_main PRIVATE -Wno-character-conversion)
target_compile_options(gmock PRIVATE -Wno-character-conversion)
target_compile_options(gmock_main PRIVATE -Wno-character-conversion)

# Include Google Test's CMake utilities
include(GoogleTest)

# Test source files
set(TEST_SOURCES
    test_config_manager.cpp
    test_miniflux_client.cpp
    test_miniflux_client_with_mock.cpp
    test_https_requests.cpp
    mock_server.cpp
)

# Create test executable
add_executable(miniflux_tests ${TEST_SOURCES})

# Set C++ standard library flags for the test executable
target_compile_options(miniflux_tests PRIVATE -stdlib=libc++)
target_link_options(miniflux_tests PRIVATE -stdlib=libc++)

# Link against the library and Google Test
# Explicitly link the Homebrew libc++ library
target_link_libraries(miniflux_tests
    PRIVATE
        GTest::gtest_main
        GTest::gmock
        miniflux_api
        /opt/homebrew/opt/llvm/lib/c++/libc++.dylib
        /opt/homebrew/opt/llvm/lib/c++/libc++abi.dylib
)

# Discover tests for CTest integration
gtest_discover_tests(miniflux_tests)

# Copy test config to build directory
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/test_config.json
    ${CMAKE_CURRENT_BINARY_DIR}/test_config.json
    COPYONLY
)
