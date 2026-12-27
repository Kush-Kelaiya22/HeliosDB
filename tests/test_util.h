/**
 * @file    test_util.h
 * @brief   Minimal assertion and test runner macros for HeliosDB unit tests.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#pragma once

#include <stdio.h>

/**
 * @brief   Standard unit test result status codes.
 */
#define PASS 0
#define FAIL 1

/**
 * @brief   Evaluates a condition and returns FAIL with diagnostics if false.
 * @param   cond Boolean expression expected to evaluate to true.
 */
#define EXPECT(cond)                                                          \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
            return FAIL;                                                      \
        }                                                                     \
    } while (0)

/**
 * @brief   Executes a test function and reports its PASS/FAIL status.
 * @param   fn Zero-argument test function returning PASS or FAIL.
 */
#define RUN_TEST(fn)                                                          \
    do {                                                                      \
        if ((fn)() != PASS) {                                                 \
            fprintf(stderr, "  -> %s FAILED\n", #fn);                         \
            return FAIL;                                                      \
        }                                                                     \
        printf("PASS %s\n", #fn);                                             \
    } while (0)
