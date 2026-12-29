option(PYTHON_TUTORIAL_BUILD_TESTS "Test the Python tutorials" ON)
if(PYTHON_TUTORIAL_BUILD_TESTS)
    enable_testing()
    vinc_get_app_path(Vinc app_exe)
    add_test(NAME python.advanced COMMAND "${TUTORIAL_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_LIST_DIR}/advanced.py" "${app_exe}"
        "${TUTORIAL_PYTHON_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/python-advanced"
    )
    set_tests_properties(python.advanced PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
    add_test(NAME python.tutorials COMMAND "${TUTORIAL_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_LIST_DIR}/smoke.py" "${app_exe}"
        "${TUTORIAL_PYTHON_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/python-test.log"
    )
    set_tests_properties(python.tutorials PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE)
endif()
