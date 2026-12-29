# HeliosDB (C++)

> [!WARNING]
> **Work in progress.** HeliosDB can't store or query data yet. So far it can read commands and check them.

HeliosDB is a database engine and storage system built from scratch. This is the main branch of the C++ version. The C version is on the [`c`](https://github.com/Kush-Kelaiya22/HeliosDB/tree/c) branch.

## Progress

| Part | Status |
|---|---|
| Split input into tokens | Working |
| Identify token types | Working |
| Turn tokens into commands | Working |
| Check commands for mistakes | Working |
| Command line tool | In progress: checks commands, but can't run them |
| Storage engine | Not started |
| Run commands | Not started |
| Public API | Not started |

**Where the code is:** the working parts are on [`6-input-parser-cpp`](https://github.com/Kush-Kelaiya22/HeliosDB/tree/6-input-parser-cpp), the branch for issue [#6](https://github.com/Kush-Kelaiya22/HeliosDB/issues/6), and are waiting to be merged here.

### Commands

"Understood" means that the command is read and checked. No command runs yet.

| Command | Status |
|---|---|
| `CREATE DATABASE`, `CREATE TABLE` | Understood |
| `INSERT` | Understood |
| `SELECT` with `WHERE` and `ORDER BY` | Understood |
| `USE`, `SHOW`, `DESC` | Understood |
| `HELP`, `EXIT` | Working |
| `UPDATE`, `DELETE` | Planned |

## Build and test

You need Git, CMake 3.21 or newer, and a C++20 compiler such as GCC 11 or newer.

```
git clone https://github.com/Kush-Kelaiya22/HeliosDB.git
cd HeliosDB
git switch 6-input-parser-cpp
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Try it

This checks a command and prints its parts:

```
$ ./build/src/heliosDB -c "SELECT name FROM users WHERE age >= 18;"
SELECT FROM users
  columns:  name
  where:    (age >= 18)
```

Run `heliosDB` without arguments for an interactive prompt, or add `--tokens` to see the tokens.
