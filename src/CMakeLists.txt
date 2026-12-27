add_executable(
	heliosDB
	helios.c
)

add_subdirectory(storage)
add_subdirectory(token)

target_link_libraries(heliosDB PRIVATE helios_storage helios_warnings)