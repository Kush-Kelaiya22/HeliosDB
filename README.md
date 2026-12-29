# HeliosDB

> [!WARNING]
> **Work in progress.** HeliosDB can't store or query data yet. Expect missing features and breaking changes.

HeliosDB is a database engine and storage system built from scratch. The goal is a fast, modular engine that can create, read, update and delete data, with a public API and its own command language.

It is being written twice, once in C and once in C++. The code lives in separate branches, and `main` is only the starting point.

## Branches

| Branch | Language | What it holds |
|---|---|---|
| [`c`](https://github.com/Kush-Kelaiya22/HeliosDB/tree/c) | C23 | Main branch for the C version |
| [`1-input-parser`](https://github.com/Kush-Kelaiya22/HeliosDB/tree/1-input-parser) | C23 | Splitting input into tokens |
| [`4-token-type-analyzer`](https://github.com/Kush-Kelaiya22/HeliosDB/tree/4-token-type-analyzer) | C23 | Working out the type of each token |
| [`cpp`](https://github.com/Kush-Kelaiya22/HeliosDB/tree/cpp) | C++20 | Main branch for the C++ version |
| [`6-input-parser-cpp`](https://github.com/Kush-Kelaiya22/HeliosDB/tree/6-input-parser-cpp) | C++20 | Input parser for the C++ version |

## Status

| Part | C | C++ |
|---|---|---|
| Split input into tokens | Working | Working |
| Identify token types | In progress | Working |
| Turn tokens into commands | Not started | Working |
| Check commands for mistakes | Not started | Working |
| Storage engine | Files created, no code yet | Not started |
| Run commands | Not started | Not started |
| Public API | Not started | Not started |

The C++ parser understands `CREATE`, `INSERT`, `SELECT`, `USE`, `SHOW`, `DESC`, `HELP` and `EXIT`. `UPDATE` and `DELETE` are planned.

## Build and test

You need Git, CMake 3.21 or newer, and a compiler:

- **C:** GCC 13 or newer. Other compilers are not supported.
- **C++:** any C++20 compiler, such as GCC 11 or newer.

Clone the repository and switch to the branch you want. `main` has nothing to build.

```
git clone https://github.com/Kush-Kelaiya22/HeliosDB.git
cd HeliosDB
git switch 6-input-parser-cpp
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

For the C version, use `git switch 1-input-parser` instead. Delete the `build` folder when you change between the C and C++ branches.

## Try it

On the C++ branch, this checks a command and shows its tokens. It doesn't run the command.

```
./build/src/heliosDB --tokens -c "SELECT * FROM users;"
```
