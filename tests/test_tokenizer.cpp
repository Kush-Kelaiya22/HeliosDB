/**
 * @file    test_tokenizer.cpp
 * @brief   Tokenizer tests.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#include <cstdint>
#include <string>

#include <token/tokenizer.hpp>

#include "test_util.hpp"

namespace {

struct CCase {
	const char* name;
	const char* input;
	std::uint32_t count;
	const char* expected[32];
};

const CCase c_cases[] = {
#include "c_tokenizer_cases.inc"
};

/** Writes tokens as "[text] [text]". */
std::string split(std::string_view input) {
	std::string out;
	for (const auto& token : helios::tokenize(input)) {
		out += (out.empty() ? "[" : " [") + std::string(token.text) + "]";
		expect_equal(input.substr(token.offset, token.text.size()), token.text, "offset matches text");
	}
	return out;
}

std::string types(std::string_view input) {
	std::string out;
	for (const auto& token : helios::tokenize(input)) {
		out += (out.empty() ? "" : " ") + std::string(to_string(token.type));
	}
	return out;
}

} // namespace

int main() {
	for (const CCase& c : c_cases) {
		std::string expected;
		for (std::uint32_t i = 0; i < c.count; i++) expected += (i ? " [" : "[") + std::string(c.expected[i]) + "]";
		expect_equal(split(c.input), expected, c.name);
	}

	// Input that the C tokenizer splits wrongly.
	expect_equal(split("'it''s'"), "['it''s']", "doubled quote");
	expect_equal(split("a<>b"), "[a] [<>] [b]", "<> operator");
	expect_equal(split("a -- note; 'x\nb"), "[a] [b]", "comment");
	expect_equal(split(".5+t.5"), "[.5] [+] [t] [.] [5]", "leading dot");
	expect_equal(split("1e-5-1E+3-2e"), "[1e-5] [-] [1E+3] [-] [2e]", "exponents");
	expect_equal(split("1x-5"), "[1x] [-] [5]", "no exponent");
	expect_equal(split("a é b"), "[a] [é] [b]", "UTF-8 stays whole");
	expect_equal(split(std::string_view("a\0b", 3)), std::string("[a] [\0] [b]", 11), "NUL byte");
	expect_equal(split(""), "", "empty");

	expect_equal(types("exit SELECT where Order int 5 x = ;"),
	             "command query filter sort data data identity operator punctuation", "types");
	expect_equal(types("DESC t; x DESC"), "query identity punctuation identity sort", "DESC depends on position");
	expect_equal(types("1.2.3 123abc 1e 'open"), "error error error error", "malformed input");
	expect_equal(types("5. .5 1e5 'a\\'"), "data data data error", "number forms, escaped closing quote");
	expect_equal(types("@"), "error", "unknown character");
	return summary();
}
