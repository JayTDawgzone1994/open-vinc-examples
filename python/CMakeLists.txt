cmake_minimum_required(VERSION 3.20)
project(open_vinc_python_tutorials LANGUAGES C CXX)

set(VINC_NAME "python-tutorials" CACHE STRING "Central instance identity")
set(VINC_BUILD_EXAMPLES OFF CACHE BOOL "Build the framework's own examples")
set(VINC_BUILD_APPS OFF CACHE BOOL "Build the framework's demonstration app")
set(BUILD_TESTING OFF CACHE BOOL "Build the framework's internal tests")

add_subdirectory(../framework/open-vinc/src open-vinc)
add_message_dir("${CMAKE_CURRENT_SOURCE_DIR}/../messages")

if(WIN32)
    set(default_python "${CMAKE_CURRENT_SOURCE_DIR}/../.venv/Scripts/python.exe")
else()
    set(default_python "${CMAKE_CURRENT_SOURCE_DIR}/../.venv/bin/python")
endif()
set(TUTORIAL_PYTHON_EXECUTABLE "${default_python}" CACHE FILEPATH "Python used by tutorial modules")
configure_file(vinc.conf.in "${CMAKE_CURRENT_BINARY_DIR}/vinc.conf" @ONLY)
vinc_add_app(Vinc INSTANCE_NAME "${VINC_NAME}"
    VINC_BUILD_CONFIG "${CMAKE_CURRENT_BINARY_DIR}/vinc.conf")

set_target_properties(Vinc PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}"
)

include(cmake/DeployModules.cmake)
include(tests/CMakeLists.txt)
