set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")

add_executable(test_tokenizer
    test_tokenizer.c
)

target_link_libraries(test_tokenizer
    PRIVATE
        helios_tokenizer
        helios_warnings
)

add_test(NAME tokenizer_tests COMMAND test_tokenizer)