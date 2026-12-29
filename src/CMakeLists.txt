add_library(helios_parser STATIC
	token/tokenizer.cpp
	parser/parser.cpp
	parser/verifier.cpp
	parser/printer.cpp
)

target_include_directories(helios_parser PUBLIC "${PROJECT_SOURCE_DIR}/inc")
target_link_libraries(helios_parser PRIVATE helios_warnings)

add_executable(heliosDB helios.cpp)
target_link_libraries(heliosDB PRIVATE helios_parser helios_warnings)
