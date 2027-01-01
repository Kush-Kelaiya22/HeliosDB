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

add_executable(test_disktree
    test_disktree.c
)

target_link_libraries(test_disktree
    PRIVATE
        helios_storage
        helios_warnings
)

add_test(NAME disktree_tests COMMAND test_disktree)