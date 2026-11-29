cmake_minimum_required(VERSION 3.12)

set(PATCH_VERSION "1" CACHE STRING "Patch version")

project(bulk_server VERSION 0.0.${PATCH_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
find_package(Threads REQUIRED)
find_package(Boost 1.70 REQUIRED CONFIG)

add_library(async SHARED async.cpp bulk.cpp logger.cpp)
target_link_libraries(async PRIVATE Threads::Threads)
set_target_properties(async PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)

add_executable(async_cli main.cpp)
set_target_properties(async_cli PROPERTIES OUTPUT_NAME async)
target_link_libraries(async_cli PRIVATE async)

add_executable(bulk_server bulk_server.cpp)
target_link_libraries(bulk_server PRIVATE async Boost::boost Threads::Threads)

if(APPLE)
	set_target_properties(async_cli bulk_server PROPERTIES
		INSTALL_RPATH "@loader_path/../${CMAKE_INSTALL_LIBDIR}")
endif()

include(CTest)
if(BUILD_TESTING)
	add_executable(test_bulk test_bulk.cpp bulk.cpp)
	add_test(NAME test_bulk COMMAND test_bulk)
endif()

if(MSVC)
	target_compile_options(async PRIVATE /W4)
	target_compile_options(async_cli PRIVATE /W4)
	target_compile_options(bulk_server PRIVATE /W4)
else()
	target_compile_options(async PRIVATE -Wall -Wextra -pedantic -Werror)
	target_compile_options(async_cli PRIVATE -Wall -Wextra -pedantic -Werror)
	target_compile_options(bulk_server PRIVATE -Wall -Wextra -pedantic -Werror)
endif()

install(TARGETS async async_cli bulk_server
	RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
	LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
	ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(FILES async.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

set(CPACK_GENERATOR "DEB")
set(CPACK_DEBIAN_PACKAGE_NAME "bulk-server")
set(CPACK_PACKAGE_CONTACT "example@example.com")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}")
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}")
include(CPack)
