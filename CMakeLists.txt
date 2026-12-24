cmake_minimum_required(VERSION 3.16)

project(key_value_store LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(key_value_store src/page_file.cpp)
add_library(key_value_store::key_value_store ALIAS key_value_store)
target_compile_features(key_value_store PUBLIC cxx_std_17)
target_include_directories(key_value_store PUBLIC
	"${PROJECT_SOURCE_DIR}/include"
)

include(CTest)
if(BUILD_TESTING)
	find_package(Threads REQUIRED)
	add_executable(test_page_file tests/test_page_file.cpp)
	target_include_directories(test_page_file PRIVATE "${PROJECT_SOURCE_DIR}/src")
	target_link_libraries(test_page_file PRIVATE key_value_store::key_value_store Threads::Threads)
	add_test(NAME test_page_file COMMAND test_page_file)
	set_tests_properties(test_page_file PROPERTIES TIMEOUT 20)
endif()
