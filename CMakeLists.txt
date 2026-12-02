cmake_minimum_required(VERSION 3.24)
project(caramel_pennant VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Caramel CONFIG REQUIRED)

# Header-only library
add_library(caramel_pennant INTERFACE)
target_include_directories(caramel_pennant INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(caramel_pennant INTERFACE Caramel::caramel)
add_library(Caramel::pennant ALIAS caramel_pennant)

# Tests
include(CTest)
if(BUILD_TESTING)
    add_executable(pennant_unit tests/pennant.cpp)
    target_link_libraries(pennant_unit PRIVATE caramel_pennant)
    target_compile_options(pennant_unit PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME pennant_unit COMMAND pennant_unit)
endif()

# Install
install(TARGETS caramel_pennant EXPORT CaramelPennantTargets)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT CaramelPennantTargets
    NAMESPACE Caramel::
    DESTINATION lib/cmake/CaramelPennant
)
