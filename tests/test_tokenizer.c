/**
 * @file    test_tokenizer.c
 * @brief   Unit test suite covering 59 tokenizer input and edge-case scenarios.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "token/tokenizer.h"

#define MAX_EXPECTED_TOKENS 32

/**
 * @brief   Describes a single tokenizer test case and its expected token slices.
 */
typedef struct {
    const char* name;
    const char* input;
    uint32_t    exp_count;
    const char* expected[MAX_EXPECTED_TOKENS];
} test_case_t;

static const test_case_t cases[] = {
    /* 1-10: Commands, USE, SHOW, DESC, casing, compact whitespace */
    { "exit_upper", "EXIT;", 2, { "EXIT", ";" } },
    { "exit_lower", "exit;", 2, { "exit", ";" } },
    { "exit_no_semi", "EXIT", 1, { "EXIT" } },
    { "help_upper", "HELP;", 2, { "HELP", ";" } },
    { "help_mixed", "HeLp;", 2, { "HeLp", ";" } },
    { "use_db", "USE helios;", 3, { "USE", "helios", ";" } },
    { "use_lower_tabs", "\tuse\tapp_db;", 3, { "use", "app_db", ";" } },
    { "show_tables", "SHOW TABLES;", 3, { "SHOW", "TABLES", ";" } },
    { "desc_table", "DESC users;", 3, { "DESC", "users", ";" } },
    { "show_databases_ws", "SHOW\nDATABASES;", 3, { "SHOW", "DATABASES", ";" } },

    /* 11-20: CREATE DATABASE / TABLE, data types, compact punctuation, identifiers */
    { "create_db", "CREATE DATABASE mydb;", 4, { "CREATE", "DATABASE", "mydb", ";" } },
    { "create_tbl_simple", "CREATE TABLE t(id INT);", 8,
      { "CREATE", "TABLE", "t", "(", "id", "INT", ")", ";" } },
    { "create_tbl_compact", "CREATE TABLE users(id INT,name TEXT);", 11,
      { "CREATE", "TABLE", "users", "(", "id", "INT", ",", "name", "TEXT", ")", ";" } },
    { "create_tbl_bool_dt", "CREATE TABLE ev(ok BOOL,ts DATETIME);", 11,
      { "CREATE", "TABLE", "ev", "(", "ok", "BOOL", ",", "ts", "DATETIME", ")", ";" } },
    { "create_tbl_float_dec", "CREATE TABLE p(f FLOAT,d DECIMAL);", 11,
      { "CREATE", "TABLE", "p", "(", "f", "FLOAT", ",", "d", "DECIMAL", ")", ";" } },
    { "create_tbl_blob", "CREATE TABLE files(id INT,data BLOB);", 11,
      { "CREATE", "TABLE", "files", "(", "id", "INT", ",", "data", "BLOB", ")", ";" } },
    { "ident_underscores", "_id,_user_2,col_99,_;", 8,
      { "_id", ",", "_user_2", ",", "col_99", ",", "_", ";" } },
    { "ident_mixed_case", "UserProfiles.FirstName,LastName;", 6,
      { "UserProfiles", ".", "FirstName", ",", "LastName", ";" } },
    { "create_many_cols", "CREATE TABLE m(a INT,b INT,c INT,d INT);", 17,
      { "CREATE", "TABLE", "m", "(", "a", "INT", ",", "b", "INT", ",", "c", "INT", ",", "d", "INT", ")", ";" } },
    { "compact_two_calls", "t(1,2);t(3,4);", 14,
      { "t", "(", "1", ",", "2", ")", ";", "t", "(", "3", ",", "4", ")", ";" } },

    /* 21-30: SELECT projections, dotted names, arithmetic, parens, literals */
    { "select_star", "SELECT*FROM users;", 5,
      { "SELECT", "*", "FROM", "users", ";" } },
    { "select_multi_compact", "SELECT id,name,age FROM users;", 9,
      { "SELECT", "id", ",", "name", ",", "age", "FROM", "users", ";" } },
    { "select_dotted_compact", "SELECT u.id,u.name FROM users;", 11,
      { "SELECT", "u", ".", "id", ",", "u", ".", "name", "FROM", "users", ";" } },
    { "arith_no_space", "1+2-3*4/5;", 10,
      { "1", "+", "2", "-", "3", "*", "4", "/", "5", ";" } },
    { "arith_ident_no_space", "SELECT a+b-c FROM t;", 9,
      { "SELECT", "a", "+", "b", "-", "c", "FROM", "t", ";" } },
    { "arith_mul_div_compact", "SELECT a*b/c FROM t;", 9,
      { "SELECT", "a", "*", "b", "/", "c", "FROM", "t", ";" } },
    { "arith_parens", "SELECT(a+b)*(c-d)FROM t;", 15,
      { "SELECT", "(", "a", "+", "b", ")", "*", "(", "c", "-", "d", ")", "FROM", "t", ";" } },
    { "int_literals_compact", "0,42,123456789;", 6, { "0", ",", "42", ",", "123456789", ";" } },
    { "neg_int_compact", "-42;", 3, { "-", "42", ";" } },
    { "float_literals_compact", "0.0,3.14,99.5,0.001;", 8,
      { "0.0", ",", "3.14", ",", "99.5", ",", "0.001", ";" } },

    /* 31-40: WHERE filters, compact comparison operators, chained ops */
    { "where_eq_compact", "WHERE id=10;", 5, { "WHERE", "id", "=", "10", ";" } },
    { "where_gte_compact", "WHERE id>=30;", 5, { "WHERE", "id", ">=", "30", ";" } },
    { "where_lte_compact", "WHERE age<=65;", 5, { "WHERE", "age", "<=", "65", ";" } },
    { "where_neq_compact", "WHERE status!=0;", 5, { "WHERE", "status", "!=", "0", ";" } },
    { "where_eqeq_compact", "WHERE x==5;", 5, { "WHERE", "x", "==", "5", ";" } },
    { "where_lt_gt_compact", "WHERE a<1 AND b>2;", 9,
      { "WHERE", "a", "<", "1", "AND", "b", ">", "2", ";" } },
    { "where_dotted_gte", "u.id>=10.5", 5, { "u", ".", "id", ">=", "10.5" } },
    { "where_bang_ident", "!a", 2, { "!", "a" } },
    { "chained_ops_no_space", "a!=b<=c>=d==e=f<g>h", 15,
      { "a", "!=", "b", "<=", "c", ">=", "d", "==", "e", "=", "f", "<", "g", ">", "h" } },
    { "where_float_compact", "WHERE price>=99.5 AND tax<0.001;", 9,
      { "WHERE", "price", ">=", "99.5", "AND", "tax", "<", "0.001", ";" } },

    /* 41-48: INSERT compact, quotes adjacent to ops, escapes, double quotes */
    { "insert_compact", "INSERT INTO t(a,b)VALUES(1,'x');", 15,
      { "INSERT", "INTO", "t", "(", "a", ",", "b", ")", "VALUES", "(", "1", ",", "'x'", ")", ";" } },
    { "insert_double_q_compact", "INSERT INTO t VALUES(2,\"bob\");", 10,
      { "INSERT", "INTO", "t", "VALUES", "(", "2", ",", "\"bob\"", ")", ";" } },
    { "string_eq_string", "'a'=='b'", 3, { "'a'", "==", "'b'" } },
    { "string_with_semi", "INSERT'a;b;c';", 3, { "INSERT", "'a;b;c'", ";" } },
    { "string_escaped_sq", "'it\\'s fine';", 2, { "'it\\'s fine'", ";" } },
    { "string_escaped_bs", "'a\\\\';", 2, { "'a\\\\'", ";" } },
    { "string_empty_compact", "''=\"\";", 4, { "''", "=", "\"\"", ";" } },
    { "string_trailing_bs", "'abc\\\\", 1, { "'abc\\\\" } },

    /* 49-54: ORDER BY, combined compact, multiline, multi-stmt, nested parens */
    { "order_asc_compact", "SELECT id FROM t ORDER BY id ASC;", 9,
      { "SELECT", "id", "FROM", "t", "ORDER", "BY", "id", "ASC", ";" } },
    { "order_desc_compact", "SELECT id FROM t ORDER BY age DESC;", 9,
      { "SELECT", "id", "FROM", "t", "ORDER", "BY", "age", "DESC", ";" } },
    { "combined_compact", "SELECT id,name FROM users WHERE age>=21 ORDER BY name ASC;", 15,
      { "SELECT", "id", ",", "name", "FROM", "users", "WHERE", "age", ">=", "21", "ORDER", "BY", "name", "ASC", ";" } },
    { "multiline_compact", "SELECT id\nFROM users\nWHERE id=1\nORDER BY id ASC;", 13,
      { "SELECT", "id", "FROM", "users", "WHERE", "id", "=", "1", "ORDER", "BY", "id", "ASC", ";" } },
    { "multi_stmt_compact", "USE db;SHOW TABLES;EXIT;", 8,
      { "USE", "db", ";", "SHOW", "TABLES", ";", "EXIT", ";" } },
    { "nested_parens_compact", "((a+(b*c)));", 12,
      { "(", "(", "a", "+", "(", "b", "*", "c", ")", ")", ")", ";" } },

    /* 55-59: Edge & malformed inputs */
    { "bad_multi_dot_num", "1.2.3", 1, { "1.2.3" } },
    { "bad_alnum_num", "123abc", 1, { "123abc" } },
    { "unterminated_str", "'unterminated", 1, { "'unterminated" } },
    { "unknown_char", "@", 1, { "@" } },
    { "whitespace_only", "   \t\r\n  ", 0, { nullptr } },
};

static_assert(sizeof(cases) / sizeof(cases[0]) == 59, "Expected exactly 59 test cases");

/**
 * @brief   Executes all 59 tokenizer unit test cases and prints a summary.
 * @return  0 if all test cases pass, 1 otherwise.
 */
int main(void)
{
    uint32_t total = (uint32_t)(sizeof(cases) / sizeof(cases[0]));
    uint32_t passed = 0;
    uint32_t failed = 0;

    for (uint32_t t = 0; t < total; t++) {
        const test_case_t* tc = &cases[t];
        uint32_t input_len = (uint32_t)strlen(tc->input);

        token_vec_t vec = {0};
        token_vec_init(&vec, 64);

        bool ok = tokenize(tc->input, input_len, &vec);

        printf("[%02u/%02u] %-22s | input: ", t + 1, total, tc->name);
        for (uint32_t k = 0; k < input_len; k++) {
            char ch = tc->input[k];
            if (ch == '\n') printf("\\n");
            else if (ch == '\t') printf("\\t");
            else if (ch == '\r') printf("\\r");
            else putchar(ch);
        }
        printf("\n        tokens (%u): ", vec.len);
        for (uint32_t j = 0; j < vec.len; j++) {
            printf("[%.*s]%s", (int)vec.tokens[j].len, vec.tokens[j].token,
                   (j + 1 < vec.len) ? " " : "");
        }
        printf("\n");

        bool match = ok && (vec.len == tc->exp_count);
        if (match) {
            for (uint32_t j = 0; j < tc->exp_count; j++) {
                token_t tok = vec.tokens[j];
                uint32_t exp_len = (uint32_t)strlen(tc->expected[j]);
                if (tok.token < tc->input ||
                    tok.token + tok.len > tc->input + input_len ||
                    tok.len != exp_len ||
                    memcmp(tok.token, tc->expected[j], exp_len) != 0) {
                    match = false;
                    printf("        MISMATCH at index %u: expected [%s], got [%.*s]\n",
                           j, tc->expected[j], (int)tok.len, tok.token);
                    break;
                }
            }
        } else if (!ok) {
            printf("        FAIL: tokenize() returned false\n");
        } else {
            printf("        COUNT MISMATCH: expected %u, got %u\n", tc->exp_count, vec.len);
        }

        if (match) {
            printf("        -> PASS\n");
            passed++;
        } else {
            printf("        -> FAIL\n");
            failed++;
        }

        if (ok) {
            free_token_vec(&vec);
        }
    }

    printf("\nSummary: Passed %u / %u, Failed %u / %u\n", passed, total, failed, total);
    return (failed == 0) ? 0 : 1;
}
