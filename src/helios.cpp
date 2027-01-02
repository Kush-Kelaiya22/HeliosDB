/**
 * @file    helios.cpp
 * @brief   Command line entry point for HeliosDB.
 * 			There is no executor yet, so each command is parsed, verified and printed.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include <parser/parser.hpp>
#include <token/tokenizer.hpp>

namespace {

constexpr std::string_view usage =
	"Usage: heliosDB [--tokens] [-c COMMANDS | FILE]\n"
	"\n"
	"  -c COMMANDS  parse the given text\n"
	"  FILE         parse a file\n"
	"  --tokens     also print the tokens\n"
	"  --help       show this message\n"
	"\n"
	"With neither -c nor FILE, commands are read from standard input.\n";

constexpr std::string_view command_help =
	"Commands end with ';' and may span several lines.\n"
	"\n"
	"  CREATE DATABASE name;\n"
	"  CREATE TABLE name (column TYPE, ...);\n"
	"  USE database;\n"
	"  SHOW DATABASES;   SHOW TABLES;   DESC table;\n"
	"  INSERT INTO table [(column, ...)] VALUES (value, ...), ...;\n"
	"  DELETE FROM table [WHERE condition];\n"
	"  UPDATE table SET column = value, ... [WHERE condition];\n"
	"  DROP DATABASE name;   DROP TABLE name;\n"
	"  SELECT * | expression [AS name], ... FROM table [AS name]\n"
	"  SELECT * | expression, ... FROM table\n"
	"  CREATE TABLE name (column TYPE [PRIMARY KEY | UNIQUE | NOT NULL], ...);\n"
	"         [WHERE condition] [ORDER BY column [ASC | DESC], ...];\n"
	"  HELP   EXIT\n"
	"\n"
	"Types: INT FLOAT DECIMAL DATETIME BOOL TEXT BLOB\n";

bool stdin_is_terminal() {
#ifdef _WIN32
	return _isatty(_fileno(stdin)) != 0;
#else
	return isatty(STDIN_FILENO) != 0;
#endif
}

struct Outcome {
	bool ok = true;
	bool exit = false;
};

Outcome run(std::string_view input, bool show_tokens) {
	if (show_tokens) {
		for (const helios::Token& token : helios::tokenize(input)) {
			std::cout << "[" << helios::to_string(token.type) << "] " << token.text << "\n";
		}
		std::cout << "\n";
	}

	Outcome outcome;
	for (const helios::ParseResult& result : helios::parse(input)) {
		if (const auto* error = std::get_if<helios::Diagnostic>(&result)) {
			std::cout.flush();
			std::cerr << helios::format_error(input, *error) << std::endl;
			outcome.ok = false;
			continue;
		}
		const auto& command = std::get<helios::Command>(result);
		if (std::holds_alternative<helios::Exit>(command)) {
			outcome.exit = true;
			break;
		}
		if (std::holds_alternative<helios::Help>(command)) std::cout << command_help;
		else std::cout << helios::to_string(command) << "\n";
	}
	std::cout.flush();
	return outcome;
}

/** True once the typed text ends with ';', or is just EXIT or HELP. */
bool is_complete(std::string_view input) {
	const auto tokens = helios::tokenize(input);
	if (tokens.empty()) return true;
	return tokens.back().desc == helios::TokenDesc::Semicolon ||
	       (tokens.size() == 1 && tokens.front().type == helios::TokenType::CommandWord);
}

void interactive(bool show_tokens) {
	std::cout << "HeliosDB. Type HELP for the commands, EXIT to leave.\n";
	std::string input, line;
	while (true) {
		std::cout << (input.empty() ? "helios> " : "   ...> ") << std::flush;
		if (!std::getline(std::cin, line)) break;

		// An empty line submits an unfinished command, so that a forgotten
		// quote can't trap the user.
		const bool submit = !input.empty() && line.empty();
		input += line + "\n";
		if (!submit && !is_complete(input)) continue;
		if (run(input, show_tokens).exit) return;
		input.clear();
	}
	std::cout << "\n";
}

std::string read_all(std::istream& in) {
	std::string text{std::istreambuf_iterator<char>(in), {}};
	if (text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3); // Windows editors may add this mark.
	return text;
}

} // namespace

int main(int argc, char** argv) {
	bool show_tokens = false, has_input = false;
	std::string input;

	for (int i = 1; i < argc; i++) {
		const std::string_view arg = argv[i];
		if (arg == "--help") {
			std::cout << usage;
			return 0;
		}
		if (arg == "--tokens") {
			show_tokens = true;
		} else if (!has_input && arg == "-c" && i + 1 < argc) {
			input = argv[++i];
			has_input = true;
		} else if (!has_input && !arg.starts_with("-")) {
			std::ifstream file(argv[i], std::ios::binary);
			if (!file) {
				std::cerr << "heliosDB: can't open " << arg << "\n";
				return 2;
			}
			input = read_all(file);
			has_input = true;
		} else {
			std::cerr << usage;
			return 2;
		}
	}

	if (!has_input) {
		if (stdin_is_terminal()) {
			interactive(show_tokens);
			return 0;
		}
		input = read_all(std::cin);
	}
	return run(input, show_tokens).ok ? 0 : 1;
}