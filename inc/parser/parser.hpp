/**
 * @file    parser.hpp
 * @brief   Turns SQL text into verified commands.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <parser/command.hpp>

namespace helios {

struct Diagnostic {
	std::string message;
	std::size_t offset;  ///< Byte offset in the input.
};

/** One command of the input: either ready to execute, or the reason it is not. */
using ParseResult = std::variant<Command, Diagnostic>;

/**
 * @brief   Parses and verifies every command in the input, in order.
 *
 * Commands are separated by ";", which is optional after the last one. After
 * an error, parsing continues at the next command.
 */
std::vector<ParseResult> parse(std::string_view input);

/**
 * @brief   Checks a command for mistakes that its grammar allows, such as a
 *          repeated column. parse() already calls it.
 * @return  The first problem, or nothing if the command is fine.
 */
std::optional<Diagnostic> verify(const Command& command);

/** Readable form of a command, one clause per line. */
std::string to_string(const Command& command);
std::string to_string(const Expr& expr);
std::string_view to_string(DataType type);

/** Formats an error with its line, its column and a marker under the source. */
std::string format_error(std::string_view input, const Diagnostic& error);

} // namespace helios
