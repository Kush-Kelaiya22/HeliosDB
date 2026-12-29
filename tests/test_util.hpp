/**
 * @file    test_util.hpp
 * @brief   Minimal check helper: reports every failure and counts them.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#pragma once

#include <iostream>
#include <string_view>

inline int failures = 0;
inline int checks = 0;

template <typename A, typename B>
void expect_equal(const A& actual, const B& expected, std::string_view what) {
	checks++;
	if (actual == expected) return;
	failures++;
	std::cerr << "FAIL " << what << "\n  expected: " << expected << "\n  actual:   " << actual << "\n";
}

inline int summary() {
	std::cout << checks - failures << " of " << checks << " checks passed\n";
	return failures == 0 ? 0 : 1;
}
