add_library(helios_tokenizer STATIC
	tokenizer.c
	commands.c
)

target_include_directories(helios_tokenizer
	PUBLIC "${PROJECT_SOURCE_DIR}/inc"
	PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(helios_tokenizer PRIVATE helios_warnings)