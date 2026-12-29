# Input parser (C++)

Reads HeliosDB commands as text and turns them into checked C++ objects, ready for an executor to run. This is the work for issue #6.

It doesn't run commands or store data. That needs the executor and the storage engine.

## How it works

```
text  ->  tokens  ->  command  ->  verified command, or an error
```

| Step | What it does | Code |
|---|---|---|
| Word tokenization | Splits text into keywords, names, operators and punctuation | `src/token/tokenizer.cpp` |
| Input data tokenization | Recognises numbers, text, booleans and `NULL`, then converts them to values | `src/token/tokenizer.cpp`, `src/parser/parser.cpp` |
| Token to command conversion | Builds one struct per command, such as `Select` or `Insert` | `src/parser/parser.cpp`, `inc/parser/command.hpp` |
| Command verification | Finds mistakes such as a repeated column or a missing value | `src/parser/verifier.cpp` |

`src/parser/printer.cpp` prints commands and errors, and `src/helios.cpp` is the command line tool.

## Try it

Run these from the top folder of the repository. You need CMake 3.21 and a C++20 compiler.

```
cmake -S . -B build
cmake --build build
```

Then start `heliosDB` from the `build` folder. Where exactly it is depends on your compiler, for example `build/src/heliosDB`.

A valid command is printed back in parts:

```
$ heliosDB -c "SELECT name FROM users WHERE age >= 18 ORDER BY name;"
SELECT FROM users
  columns:  name
  where:    (age >= 18)
  order by: name ASC
```

A mistake is reported with its position:

```
$ heliosDB -c "INSERT INTO users(id, name) VALUES (1);"
error at line 1, column 36: this row has 1 value(s), but 2 were expected
  INSERT INTO users(id, name) VALUES (1);
                                     ^
```

Add `--tokens` to see the tokens too. Without `-c`, the tool opens a prompt, where `HELP` lists the commands and `EXIT` leaves.

## Supported commands

```sql
CREATE DATABASE shop;
USE shop;
CREATE TABLE users (id INT, name TEXT);
INSERT INTO users (id, name) VALUES (1, 'Alice'), (2, 'Bob');
SELECT id, name FROM users WHERE id > 1 AND name != 'Ana' ORDER BY id DESC;
SHOW DATABASES;
SHOW TABLES;
DESC users;
HELP;
EXIT;
```

Column types: `INT`, `FLOAT`, `DECIMAL`, `DATETIME`, `BOOL`, `TEXT`, `BLOB`.

Not supported yet: `UPDATE`, `DELETE`, `DROP`, joins, aliases, and constraints such as `PRIMARY KEY`.

## Use it from C++

```cpp
#include <parser/parser.hpp>

for (const helios::ParseResult& result : helios::parse(input)) {
	if (const auto* error = std::get_if<helios::Diagnostic>(&result)) {
		std::cerr << helios::format_error(input, *error) << "\n";
	} else {
		const auto& command = std::get<helios::Command>(result);
		// Run the command here.
	}
}
```

There is one result per command. A mistake in one command doesn't stop the ones after it.

## Tests

```
ctest --test-dir build --output-on-failure
```

With Visual Studio, add `-C Debug`.

- `tests/test_tokenizer.cpp` checks the tokens. It includes the 59 cases from the C tokenizer, so both split text the same way.
- `tests/test_parser.cpp` checks commands, data values, error positions and verification.
