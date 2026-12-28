# HeliosDB (C)

HeliosDB is a fast and modular database engine and storage system. It provides public API endpoints along with a proper database interface method to Create, Read, Updated and Delete data. The current version in this branch is written using C.

## Features
1. token based input parsing
2. error analysis at token level
3. multi-hash based indexing and b+tree for fast storage and index based lookups
4. databases split into different folders and each table stored across multiple files as pages of 4-16KB with proper indexing
5. Cache implementation in RAM (optional, requires runtime upper limit)
6. blob storage and path saving for files and arbitrary data types that cannot be stored easily in tables

## Implementation
### Stage 1: The tokenizer
The tokenizer is the first stage in the setup.