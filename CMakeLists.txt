cmake_minimum_required(VERSION 3.20)
project(open_vinc_counter_example LANGUAGES C CXX)

if(MSVC)
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()

set(VINC_NAME "counter-example" CACHE STRING "Central instance identity")
set(VINC_BUILD_APPS OFF CACHE BOOL "Build the framework's demonstration app")
set(BUILD_TESTING OFF CACHE BOOL "Build the framework's internal tests")

add_subdirectory(framework/open-vinc/src open-vinc)
add_message_dir("${CMAKE_CURRENT_SOURCE_DIR}/messages")

add_module(counter_publisher
    MODULE_TYPE_NAME counterPublisher
    SOURCES modules/publisher.cpp
)
add_module(counter_subscriber
    MODULE_TYPE_NAME counterSubscriber
    SOURCES modules/subscriber.cpp
)

add_subdirectory(parameters)
add_subdirectory(rpc)
add_subdirectory(logging)
add_subdirectory(custom-message)
add_subdirectory(monitoring)
add_subdirectory(advanced)

vinc_add_app(Vinc INSTANCE_NAME "${VINC_NAME}" VINC_BUILD_CONFIG vinc.conf)

vinc_set_app_output_directory(Vinc "${CMAKE_BINARY_DIR}/app")

include(tests/CMakeLists.txt)
