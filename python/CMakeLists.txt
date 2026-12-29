cmake_minimum_required(VERSION 3.20)
project(open_vinc_python_tutorials LANGUAGES C CXX)

set(VINC_NAME "python-tutorials" CACHE STRING "Central instance identity")
set(VINC_BUILD_APPS OFF CACHE BOOL "Build the framework's demonstration app")
set(BUILD_TESTING OFF CACHE BOOL "Build the framework's internal tests")

add_subdirectory(../framework/open-vinc/src open-vinc)
add_message_dir("${CMAKE_CURRENT_SOURCE_DIR}/../messages")

add_subdirectory(modules/counterPublisher)
add_subdirectory(modules/counterSubscriber)
add_subdirectory(modules/helloModule)
add_subdirectory(modules/logPublisher)
add_subdirectory(modules/logSubscriber)
add_subdirectory(modules/parameterPublisher)
add_subdirectory(modules/rpcPublisher)
add_subdirectory(modules/rpcSubscriber)
add_subdirectory(modules/sensorPublisher)
add_subdirectory(modules/sensorSubscriber)
add_subdirectory(modules/watchSubscriber)

if(WIN32)
    set(default_python "${CMAKE_CURRENT_SOURCE_DIR}/../.venv/Scripts/python.exe")
else()
    set(default_python "${CMAKE_CURRENT_SOURCE_DIR}/../.venv/bin/python")
endif()
set(TUTORIAL_PYTHON_EXECUTABLE "${default_python}" CACHE FILEPATH "Python used by tutorial modules")
configure_file(vinc.conf.in "${CMAKE_CURRENT_BINARY_DIR}/vinc.conf" @ONLY)
vinc_add_app(Vinc INSTANCE_NAME "${VINC_NAME}"
    VINC_BUILD_CONFIG "${CMAKE_CURRENT_BINARY_DIR}/vinc.conf")

vinc_set_app_output_directory(Vinc "${CMAKE_BINARY_DIR}/app")

include(tests/CMakeLists.txt)
