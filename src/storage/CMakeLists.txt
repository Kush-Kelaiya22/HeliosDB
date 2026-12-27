add_library(helios_storage STATIC
	disktree.c
	storage.c
)

target_include_directories(helios_storage
	PUBLIC "${PROJECT_SOURCE_DIR}/inc"
	PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(helios_storage PRIVATE helios_warnings)