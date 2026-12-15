cmake_minimum_required(VERSION 3.16)

project(key_value_store LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(key_value_store INTERFACE)
add_library(key_value_store::key_value_store ALIAS key_value_store)
target_compile_features(key_value_store INTERFACE cxx_std_17)
target_include_directories(key_value_store INTERFACE
	"${PROJECT_SOURCE_DIR}/include"
)

include(CTest)
