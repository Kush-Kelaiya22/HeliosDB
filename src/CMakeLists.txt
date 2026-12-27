add_executable(
	heliosDB
	helios.c
)

add_subdirectory(storage)

target_link_libraries(heliosDB PRIVATE helios_storage helios_warnings)