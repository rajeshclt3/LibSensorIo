cmake_minimum_required(VERSION 3.14)
project(Sensio VERSION 1.0.0 LANGUAGES CXX)

# Enforce C++17 strictly (required for std::span)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ==========================================
# 1. THE CORE SENSIO LIBRARY
# ==========================================
add_library(sensio
    src/drivers/BME280.cpp
    src/drivers/LIS3DH.cpp
    src/drivers/SSD1306.cpp
)

# Tell the compiler where to find the headers when building the .cpp files
# 'PUBLIC' means anyone who links against 'sensio' also gets these headers automatically.
target_include_directories(sensio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# ==========================================
# 2. GOOGLETEST DEPENDENCY (Auto-Download)
# ==========================================
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
)
# Prevent GTest from overriding parent project settings on Windows
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# ==========================================
# 3. THE UNIT TEST EXECUTABLE
# ==========================================
enable_testing()

add_executable(sensio_unit_tests
    tests/unit/BME280Test.cpp
    tests/unit/LIS3DHTest.cpp
    tests/unit/BME280FuzzTest.cpp
    tests/unit/SSD1306Test.cpp
) 

# Tell the test executable where to find the mock headers
target_include_directories(sensio_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests/unit)

# Link the test executable to our sensio library, gtest_main (so we don't need a main.cpp), and gmock
target_link_libraries(sensio_unit_tests
    PRIVATE
    sensio
    gtest_main
    gmock
)

# Tell CMake's CTest to automatically discover and run these tests
include(GoogleTest)
gtest_discover_tests(sensio_unit_tests)