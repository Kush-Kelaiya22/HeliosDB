add_executable(
	heliosDB
	helios.c
)

add_subdirectory(storage)
add_subdirectory(tokenizer)

target_link_libraries(heliosDB PRIVATE helios_storage helios_warnings)