# HeliosDB (C++)

HeliosDB is a fast and modular database engine and storage system. This branch is the C++ version. It currently has the input parser: it reads commands, splits them into tokens, turns the tokens into commands, and verifies them. Nothing is executed or stored yet.

## Build and test

Needs CMake 3.21 and a C++20 compiler such as GCC 11 or newer.

```
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Use

```
heliosDB                      interactive prompt
heliosDB -c "SHOW TABLES;"    parse the given text
heliosDB script.sql           parse a file
heliosDB --tokens script.sql  also print the tokens
```

With `-c`, a file or piped input, the exit code is 0 if every command is valid, 1 if any is not, and 2 if the arguments or the file are wrong.

## How it fits together

| Step | Code |
|---|---|
| Word tokenization | `tokenize()` in `src/token/tokenizer.cpp` |
| Token to command conversion | `parse()` in `src/parser/parser.cpp` |
| Input data tokenization | literals in the tokenizer, converted to values in the parser |
| Command verification | `verify()` in `src/parser/verifier.cpp`, called by `parse()` |

An executor only needs `parser/parser.hpp`:

```cpp
for (const helios::ParseResult& result : helios::parse(input)) {
	if (const auto* error = std::get_if<helios::Diagnostic>(&result)) {
		std::cerr << helios::format_error(input, *error) << "\n";
	} else {
		std::visit(executor, std::get<helios::Command>(result));
	}
}
```

## Rules worth knowing

- Keywords ignore case. Text can use single or double quotes, and a quote inside text is written `''` or `\'`.
- `--` starts a comment, so write `a - -1`, not `a--1`.
- Whether a table or column exists, and whether a value fits its column, is not checked, because that needs the stored tables.
