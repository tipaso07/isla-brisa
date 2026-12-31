cmake_minimum_required(VERSION 3.16)
project(isla_core CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(isla_core src/map.cpp src/town.cpp)
target_include_directories(isla_core PUBLIC include)
target_compile_options(isla_core PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)

enable_testing()
add_executable(map_test tests/map_test.cpp)
target_link_libraries(map_test isla_core)
add_test(NAME map COMMAND map_test)
add_executable(town_test tests/town_test.cpp)
target_link_libraries(town_test isla_core)
add_test(NAME town COMMAND town_test)
