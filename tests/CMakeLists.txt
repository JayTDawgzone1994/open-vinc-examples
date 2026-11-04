option(COUNTER_BUILD_TESTS "Build this example's independent tests" ON)
if(COUNTER_BUILD_TESTS)
    enable_testing()
    find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
    add_test(NAME counter.lifecycle COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_LIST_DIR}/../python/tests/smoke.py" "$<TARGET_FILE:Vinc>"
        - "${CMAKE_CURRENT_BINARY_DIR}/native-tutorials.log"
        counter parameters rpc startup logging custom_message
    )
    set_tests_properties(counter.lifecycle PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE)

    add_test(NAME counter.shell COMMAND "${CMAKE_COMMAND}"
        "-DAPP=$<TARGET_FILE:Vinc>"
        "-DSTARTUP_SCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/startup.tcl"
        "-DTEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/shell-test"
        -P "${CMAKE_CURRENT_LIST_DIR}/shell.cmake"
    )
    set_tests_properties(counter.shell PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
endif()
