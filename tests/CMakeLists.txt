foreach(name tokenizer parser)
	add_executable(test_${name} test_${name}.cpp)
	target_link_libraries(test_${name} PRIVATE helios_parser helios_warnings)
	add_test(NAME ${name}_tests COMMAND test_${name})
endforeach()

add_test(NAME cli_accepts_valid COMMAND heliosDB -c "USE db; SELECT * FROM t WHERE a >= 1;")
add_test(NAME cli_rejects_invalid COMMAND heliosDB -c "SELECT FROM t;")
set_tests_properties(cli_rejects_invalid PROPERTIES WILL_FAIL TRUE)
