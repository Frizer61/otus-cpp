cmake_minimum_required(VERSION 3.12)

set(PATCH_VERSION "1" CACHE STRING "Patch version")

project(mapreduce VERSION 0.0.${PATCH_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_library(statistics STATIC mapreduce.cpp)

set(PROGRAMS mapper_mean reducer_mean mapper_variance reducer_variance)
foreach(program IN LISTS PROGRAMS)
	add_executable(${program} ${program}.cpp)
	target_link_libraries(${program} PRIVATE statistics)
endforeach()

include(CTest)
if(BUILD_TESTING)
	add_executable(test_statistics test_statistics.cpp)
	target_link_libraries(test_statistics PRIVATE statistics)
	add_test(NAME test_statistics COMMAND test_statistics)
	find_package(Python3 COMPONENTS Interpreter REQUIRED)
	add_test(NAME test_pipeline COMMAND ${Python3_EXECUTABLE}
		${CMAKE_CURRENT_SOURCE_DIR}/test_pipeline.py
		${CMAKE_RUNTIME_OUTPUT_DIRECTORY} ${CMAKE_CURRENT_SOURCE_DIR}/input/AB_NYC_2019.csv)
endif()

set(TARGETS statistics ${PROGRAMS})
if(BUILD_TESTING)
	list(APPEND TARGETS test_statistics)
endif()
foreach(target IN LISTS TARGETS)
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -pedantic -Werror)
	endif()
endforeach()

install(TARGETS ${PROGRAMS} RUNTIME DESTINATION bin)

set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_CONTACT "example@example.com")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}")
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}")
include(CPack)
