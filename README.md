# HeliosDB (C)

HeliosDB is a fast and modular database engine and storage system. It provides public API endpoints along with a proper database interface method to Create, Read, Update and Delete data. The current version in this branch is written using C23.

## Features
1. Token-based zero-copy input parsing
2. Lexical error analysis and column-accurate caret diagnostics at the token level
3. Multi-hash based indexing and B+Tree for fast storage and index-based lookups
4. Databases split into separate folders and each table stored across multiple files as 4-16KB pages with indexing
5. Optional RAM cache implementation (with runtime upper limit)
6. Blob storage and path saving for files and arbitrary data types that cannot be stored directly in tables

## Pipeline Architecture
```text
[Raw Input]
     |
     v
[Tokenizer] -------------> split_input() -> token_analyzer() -> error_analyzer()
     |                     (zero-copy 16-byte token_t slices + caret diagnostics)
     v
[Command/Query Parser] --> grammar, clause order, balanced ()/[], injection checks
     |
     v
[Schema Cross-Verifier] -> DB/table/column existence, type promotion/safety checks
     |
     v
[Execution Engine] ------> multi-client worker dispatch + command handlers
     |
     v
[Storage Layer] ---------> B+Tree / disk pages / RAM cache / blob paths
```

## Implementation

### Stage 1: The Tokenizer (Complete)
Implemented as the `helios_tokenizer` static library (`inc/tokenizer/`, `src/tokenizer/`).

- **Splitter (`split_input`, `split_input_error`):**
  - Slices the caller's buffer into zero-copy `token_t` views (`16` bytes on 64-bit: `char*` + `uint32_t len` + `uint16_t type` + `uint16_t description`).
  - Keeps leading dot-commands (`.exit`, `.help`, `.clear`, `.status`, `.tables`, `.dbs`) as single tokens while splitting non-leading `.` (`db.table.col`).
  - Validates quote escape sequences (`\\`, `\'`, `\"`, `\n`, `\t`, `\r`, `\0`) and reports unterminated strings, invalid escapes, and dangling escapes with caret diagnostics.
  - Dynamic `token_vec_t` uses overflow-safe `1.5x` growth and `token_vec_reset()` retains hot buffers up to `4096` tokens (`64 KB`), shrinking larger spikes back to `64`.
- **Keyword Registry & Token Analyzer (`commands.h/.c`, `token_analyzer`, `identify_valid_literals`):**
  - `81`-entry lowercase static keyword/command table with compile-time byte lengths for case-insensitive ASCII matching.
  - `14` `token_type_t` categories (`command`, `query`, `join`, `constraint`, `filter`, `sort`, `func`, `datatype`, `literal`, `identity`, `opr`, `punc`, `error`, `none`) and contiguous `token_desc_t` groups for O(1) dispatch.
  - Case-sensitive text literals, `INT64_MAX`-bounded integers, IEEE-754 bounded floats (`<= 308` integer digits), and even-length `0x` hex blob literals.
- **Error Analyzer (`error_analyzer`, `display_token_error`):**
  - Classifies `token_error` tokens into `token_err_*` descriptors (`cmd_inv`, `unterminated_text`, `invalid_escape`, `dangling_escape`, `invalid_number`, `number_overflow`, `invalid_blob`, `invalid_char`, `empty_token`).
  - Prints column-accurate `^~~~` caret diagnostics to `stderr` and resets the token vector on failure.

### Stage 2: Storage Engine — DiskTree Node & Header Layout (In Progress)
- Implemented `512 B` `dt_node_t` (`M = 29`) and `512 B` `bt_header_t` (`alignas(512)`) layouts with deterministic little-endian serialization, Castagnoli **CRC-32C**, and **SHA-256** verification (`inc/storage/disktree.h`, `src/storage/disktree.c`, `tests/test_disktree.c`).
- Line-by-line checksum implementation guide and mathematical references: [`src/storage/CHECKSUMS.md`](src/storage/CHECKSUMS.md).

## Project Structure
```text
HeliosDB/
|-- CMakeLists.txt
|-- inc/
|   |-- helios.h
|   |-- api/
|   |-- storage/
|   |   |-- disktree.h
|   |   +-- storage.h
|   +-- tokenizer/
|       |-- commands.h
|       +-- tokenizer.h
|-- src/
|   |-- CMakeLists.txt
|   |-- helios.c
|   |-- api/CMakeLists.txt
|   |-- storage/
|   |   |-- CMakeLists.txt
|   |   |-- CHECKSUMS.md
|   |   |-- disktree.c
|   |   +-- storage.c
|   +-- tokenizer/
|       |-- CMakeLists.txt
|       |-- commands.c
|       +-- tokenizer.c
+-- tests/
    |-- CMakeLists.txt
    |-- test_util.h
    +-- test_tokenizer.c
```

## Build & Test

### Requirements
- **OS:** Windows or Linux
- **Compiler:** GCC with C23 support (`CMakeLists.txt` enforces `GNU`)
- **Build System:** CMake `>= 3.21` (with Ninja, MinGW/NMake Makefiles, or Unix Makefiles)

### Configure, Build, and Run Tests
```bash
cmake -B build -DCMAKE_C_COMPILER=gcc
cmake --build build
ctest --test-dir build --output-on-failure
```

To run the tokenizer test suite directly with full diagnostic output:
```bash
# Windows
.\build\tests\test_tokenizer.exe

# Linux
./build/tests/test_tokenizer
```

`test_tokenizer` covers `75` `split_input` cases plus `test_vec_growth_and_reuse`, `test_partial_tokens_on_error`, `test_split_errors_and_overflow`, `test_token_analyzer`, `test_decimals_and_literals`, `test_error_analyzer`, and `test_invalid_args`.

## Roadmap
- [x] C23 / GCC CMake build system and CTest harness
- [x] Stage 1: Zero-copy tokenizer (`split_input`, `token_analyzer`, `error_analyzer`, `commands`)
- [ ] Stage 2: Command and SQL query parser (grammar, clause ordering, injection checks)
- [ ] Stage 3: Schema cross-verifier and multi-client execution engine
- [ ] Stage 4: Storage engine (paged files, B+Tree indexing, RAM cache, blob paths)
- [ ] Stage 5: Public C API (`src/api/`)
