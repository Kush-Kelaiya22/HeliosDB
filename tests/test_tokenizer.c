/**
 * @file    test_tokenizer.c
 * @brief   Unit test suite covering 75 split_input cases, vector growth/reuse, and error checks.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-29 15:31:25 +05:30
 * @version 0.1.0
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_util.h"
#include "tokenizer/tokenizer.h"

#define MAX_EXP_TOKENS 32

typedef struct {
    const char* name;
    const char* input;
    bool        exp_ok;
    uint32_t    exp_count;
    const char* expected[MAX_EXP_TOKENS];
} split_case_t;

static const split_case_t split_cases[] = {
    /* 1-11: Leading dot-commands and dot edge cases */
    { "cmd_exit",             ".exit",                                           true,  1, { ".exit" } },
    { "cmd_help",             ".help",                                           true,  1, { ".help" } },
    { "cmd_clear",            ".clear",                                          true,  1, { ".clear" } },
    { "cmd_status",           ".status",                                         true,  1, { ".status" } },
    { "cmd_tables",           ".tables",                                         true,  1, { ".tables" } },
    { "cmd_dbs",              ".dbs",                                            true,  1, { ".dbs" } },
    { "cmd_exit_semi",        ".exit;",                                          true,  2, { ".exit", ";" } },
    { "cmd_leading_ws",       "   \t.help",                                      true,  1, { ".help" } },
    { "cmd_unknown",          ".unknown_cmd",                                    true,  1, { ".unknown_cmd" } },
    { "dot_then_digits",      ".123",                                            true,  2, { ".", "123" } },
    { "dot_alone",            ".",                                               true,  1, { "." } },

    /* 12-18: Qualified names and non-leading dots */
    { "qual_db_table",        "auth_db.users",                                   true,  3, { "auth_db", ".", "users" } },
    { "qual_db_table_col",    "auth_db.users.id",                                true,  5, { "auth_db", ".", "users", ".", "id" } },
    { "qual_join_eq",         "a.b.c=d.e.f",                                     true, 11, { "a", ".", "b", ".", "c", "=", "d", ".", "e", ".", "f" } },
    { "qual_mid_cmd",         "SELECT .help;",                                   true,  4, { "SELECT", ".", "help", ";" } },
    { "qual_select_cols",     "SELECT u.id,o.total FROM users u;",               true, 12, { "SELECT", "u", ".", "id", ",", "o", ".", "total", "FROM", "users", "u", ";" } },
    { "leading_dot_float",    ".5",                                              true,  2, { ".", "5" } },
    { "double_dot",           "a..b",                                            true,  4, { "a", ".", ".", "b" } },

    /* 19-28: Valid quoted strings and escape sequences */
    { "sq_simple",            "'hello'",                                         true,  1, { "'hello'" } },
    { "dq_simple",            "\"world\"",                                       true,  1, { "\"world\"" } },
    { "sq_empty",             "''",                                              true,  1, { "''" } },
    { "dq_empty",             "\"\"",                                            true,  1, { "\"\"" } },
    { "sq_esc_single",        "'it\\'s fine';",                                  true,  2, { "'it\\'s fine'", ";" } },
    { "dq_esc_double",        "\"say \\\"hi\\\"\"",                              true,  1, { "\"say \\\"hi\\\"\"" } },
    { "sq_esc_backslash",     "'path\\\\file'",                                  true,  1, { "'path\\\\file'" } },
    { "sq_esc_ctrl",          "'a\\nb\\tc\\rd\\0'",                              true,  1, { "'a\\nb\\tc\\rd\\0'" } },
    { "sq_with_double",       "'a \"b\" c'",                                     true,  1, { "'a \"b\" c'" } },
    { "dq_with_single",       "\"it's ok\"",                                     true,  1, { "\"it's ok\"" } },

    /* 29-34: Invalid quote and escape error cases */
    { "err_unterm_sq",        "'abc",                                            false, 0, { 0 } },
    { "err_unterm_dq",        "\"abc",                                           false, 0, { 0 } },
    { "err_esc_close_sq",     "'abc\\'",                                         false, 0, { 0 } },
    { "err_dangling_bs",      "'abc\\",                                          false, 0, { 0 } },
    { "err_invalid_esc_sq",   "'abc\\q'",                                        false, 0, { 0 } },
    { "err_invalid_esc_dq",   "\"bad\\x\"",                                      false, 0, { 0 } },

    /* 35-44: Numbers, floats, hex blobs, malformed numbers, negative numbers */
    { "int_zero",             "0",                                               true,  1, { "0" } },
    { "int_large",            "9876543210",                                      true,  1, { "9876543210" } },
    { "float_basic",          "3.14159",                                         true,  1, { "3.14159" } },
    { "float_trailing_dot",   "5.",                                              true,  1, { "5." } },
    { "malformed_multi_dot",  "1.2.3",                                           true,  1, { "1.2.3" } },
    { "malformed_num_alpha",  "12abc",                                           true,  1, { "12abc" } },
    { "hex_blob_upper",       "0xFF01AB",                                        true,  1, { "0xFF01AB" } },
    { "hex_blob_lower",       "0Xdeadbeef",                                      true,  1, { "0Xdeadbeef" } },
    { "neg_int",              "-42;",                                            true,  3, { "-", "42", ";" } },
    { "sub_no_space",         "a-42+b*3/2%4",                                    true, 11, { "a", "-", "42", "+", "b", "*", "3", "/", "2", "%", "4" } },

    /* 45-54: Operators and punctuation (compact and spaced) */
    { "ops_two_char",         "!= <= >= ==",                                     true,  4, { "!=", "<=", ">=", "==" } },
    { "ops_compact_two",      "a!=b<=c>=d==e",                                   true,  9, { "a", "!=", "b", "<=", "c", ">=", "d", "==", "e" } },
    { "ops_one_char",         "a<b>c=d",                                         true,  7, { "a", "<", "b", ">", "c", "=", "d" } },
    { "ops_diamond",          "a<>b",                                            true,  4, { "a", "<", ">", "b" } },
    { "ops_lone_bang",        "!flag",                                           true,  2, { "!", "flag" } },
    { "punc_all",             ",;()[]",                                          true,  6, { ",", ";", "(", ")", "[", "]" } },
    { "nested_parens",        "((a+b)*(c-d))",                                   true, 13, { "(", "(", "a", "+", "b", ")", "*", "(", "c", "-", "d", ")", ")" } },
    { "unknown_symbols",      "@ # $ ~ ` ^",                                     true,  6, { "@", "#", "$", "~", "`", "^" } },
    { "mixed_tight_assign",   "SET x=1,y=2.5,z='k';",                            true, 13, { "SET", "x", "=", "1", ",", "y", "=", "2.5", ",", "z", "=", "'k'", ";" } },
    { "sql_comment_tokens",   "SELECT 1;--drop",                                 true,  6, { "SELECT", "1", ";", "-", "-", "drop" } },

    /* 55-64: Compact SQL DDL/DML statements */
    { "use_db",               "USE helios_db;",                                  true,  3, { "USE", "helios_db", ";" } },
    { "show_tables",          "SHOW TABLES;",                                    true,  3, { "SHOW", "TABLES", ";" } },
    { "describe_tbl",         "DESCRIBE users;",                                 true,  3, { "DESCRIBE", "users", ";" } },
    { "create_table",         "CREATE TABLE u(id INT PRIMARY KEY,n TEXT);",      true, 13, { "CREATE", "TABLE", "u", "(", "id", "INT", "PRIMARY", "KEY", ",", "n", "TEXT", ")", ";" } },
    { "insert_tight",         "INSERT INTO u VALUES(1,'bob',true,NULL);",        true, 14, { "INSERT", "INTO", "u", "VALUES", "(", "1", ",", "'bob'", ",", "true", ",", "NULL", ")", ";" } },
    { "select_star",          "SELECT*FROM users;",                              true,  5, { "SELECT", "*", "FROM", "users", ";" } },
    { "select_where_tight",   "SELECT id FROM u WHERE id>=30 AND name!='bob';",  true, 13, { "SELECT", "id", "FROM", "u", "WHERE", "id", ">=", "30", "AND", "name", "!=", "'bob'", ";" } },
    { "update_tight",         "UPDATE u SET a=10 WHERE id==5;",                  true,  11, { "UPDATE", "u", "SET", "a", "=", "10", "WHERE", "id", "==", "5", ";" } },
    { "delete_tight",         "DELETE FROM u WHERE id<=0;",                      true,  8, { "DELETE", "FROM", "u", "WHERE", "id", "<=", "0", ";" } },
    { "drop_table",           "DROP TABLE old_logs;",                            true,  4, { "DROP", "TABLE", "old_logs", ";" } },

    /* 65-75: Joins, aggregates, whitespace, mixed edge cases */
    { "join_on",              "SELECT a.id FROM a JOIN b ON a.id=b.aid;",        true, 17, { "SELECT", "a", ".", "id", "FROM", "a", "JOIN", "b", "ON", "a", ".", "id", "=", "b", ".", "aid", ";" } },
    { "left_join_cross_db",   "SELECT * FROM d1.t1 LEFT JOIN d2.t2 ON t1.k=t2.k;", true, 20, { "SELECT", "*", "FROM", "d1", ".", "t1", "LEFT", "JOIN", "d2", ".", "t2", "ON", "t1", ".", "k", "=", "t2", ".", "k", ";" } },
    { "agg_count_star",       "SELECT COUNT(*) FROM t;",                         true,  8, { "SELECT", "COUNT", "(", "*", ")", "FROM", "t", ";" } },
    { "group_order_limit",    "SELECT g,SUM(v) FROM t GROUP BY g ORDER BY g DESC LIMIT 5;", true, 19, { "SELECT", "g", ",", "SUM", "(", "v", ")", "FROM", "t", "GROUP", "BY", "g", "ORDER", "BY", "g", "DESC", "LIMIT", "5", ";" } },
    { "alter_add_col",        "ALTER TABLE u ADD age INT;",                      true,  7, { "ALTER", "TABLE", "u", "ADD", "age", "INT", ";" } },
    { "underscore_ident",     "_priv_col_1=auto_increment",                      true,  3, { "_priv_col_1", "=", "auto_increment" } },
    { "mixed_case_kw",        "SeLeCt Id FrOm UsErS;",                           true,  5, { "SeLeCt", "Id", "FrOm", "UsErS", ";" } },
    { "tabs_newlines",        "\tSELECT\r\nid\nFROM\tusers\r\n;",                true,  5, { "SELECT", "id", "FROM", "users", ";" } },
    { "whitespace_only",      "   \t\r\n  ",                                     true,  0, { 0 } },
    { "quote_after_eq",       "WHERE name='a''b';",                              true,  6, { "WHERE", "name", "=", "'a'", "'b'", ";" } },
    { "err_after_valid_toks", "INSERT INTO u VALUES('ok','bad\\z');",            false, 0, { 0 } }
};

static_assert(sizeof(split_cases) / sizeof(split_cases[0]) == 75, "Expected 75 split test cases");

static void print_escaped_str(const char* s, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++)
    {
        unsigned char ch = (unsigned char)s[i];
        if (ch == '\n') printf("\\n");
        else if (ch == '\t') printf("\\t");
        else if (ch == '\r') printf("\\r");
        else if (ch == '\0') printf("\\0");
        else putchar((int)ch);
    }
}

static void print_expected_tokens(const split_case_t* tc)
{
    printf("[");
    for (uint32_t i = 0; i < tc->exp_count; i++)
    {
        if (i > 0) printf(", ");
        if (!tc->expected[i])
        {
            printf("[<null>]");
            continue;
        }
        putchar('[');
        print_escaped_str(tc->expected[i], (uint32_t)strlen(tc->expected[i]));
        putchar(']');
    }
    printf("]");
}

static void print_received_tokens(const token_vec_t* vec)
{
    printf("[");
    for (uint32_t i = 0; i < vec->len; i++)
    {
        if (i > 0) printf(", ");
        putchar('[');
        print_escaped_str(vec->tokens[i].token, vec->tokens[i].len);
        putchar(']');
    }
    printf("]");
}

static bool run_split_case(uint32_t idx, uint32_t total, const split_case_t* tc)
{
    token_vec_t vec = { 0 };
    if (!token_vec_init(&vec, 8))
    {
        printf("[%02u/%02u] %-22s -> FAIL (token_vec_init failed)\n", idx + 1, total, tc->name);
        return false;
    }

    uint32_t input_len = (uint32_t)strlen(tc->input);
    bool got_ok = split_input(tc->input, input_len, &vec);
    bool ok = (got_ok == tc->exp_ok);
    const char* reason = nullptr;

    if (!ok)
    {
        reason = "return status mismatch";
    }
    else if (tc->exp_ok)
    {
        if (vec.len != tc->exp_count)
        {
            ok = false;
            reason = "token count mismatch";
        }
        else
        {
            for (uint32_t i = 0; i < vec.len; i++)
            {
                const token_t* tok = &vec.tokens[i];
                uint32_t exp_len = (uint32_t)strlen(tc->expected[i]);
                if (tok->token < tc->input || tok->token + tok->len > tc->input + input_len)
                {
                    ok = false;
                    reason = "zero-copy slice out of bounds";
                    break;
                }
                if (tok->type != token_type_none || tok->description != token_desc_none)
                {
                    ok = false;
                    reason = "split_input modified type or description";
                    break;
                }
                if (tok->len != exp_len || memcmp(tok->token, tc->expected[i], exp_len) != 0)
                {
                    ok = false;
                    reason = "token slice mismatch";
                    break;
                }
            }
        }
    }
    if (!ok)
    {
        printf("[%02u/%02u] %-22s -> FAIL (%s)\n", idx + 1, total, tc->name, reason);
        printf("        input   : ");
        print_escaped_str(tc->input, input_len);
        printf("\n        expected: ok=%s count=%u ", tc->exp_ok ? "true" : "false", tc->exp_count);
        print_expected_tokens(tc);
        printf("\n        received: ok=%s count=%u ", got_ok ? "true" : "false", vec.len);
        print_received_tokens(&vec);
        printf("\n");
    }

    free_token_vec(&vec);
    return ok;
}

static int test_split_cases(void)
{
    constexpr uint32_t total = (uint32_t)(sizeof(split_cases) / sizeof(split_cases[0]));
    uint32_t passed = 0;
    uint32_t failed = 0;

    for (uint32_t i = 0; i < total; i++)
    {
        if (run_split_case(i, total, &split_cases[i]))
        {
            passed++;
        }
        else
        {
            failed++;
        }
    }

    printf("Summary: Passed %u / %u, Failed %u / %u\n", passed, total, failed, total);
    EXPECT(failed == 0);
    return PASS;
}

static int test_vec_growth_and_reuse(void)
{
    if (sizeof(void*) == 8)
    {
        EXPECT(sizeof(token_t) == 16);
    }

    token_vec_t vec = { 0 };
    EXPECT(token_vec_init(&vec, 2));
    EXPECT(vec.cap == 2);
    EXPECT(vec.len == 0);

    const char* long_query =
        "a,b,c,d,e,f,g,h,i,j,k,l,m,n,o,p,q,r,s,t,u,v,w,x,y,z,"
        "a,b,c,d,e,f,g,h,i,j,k,l,m,n,o,p,q,r,s,t,u,v,w,x,y,z;";
    uint32_t long_len = (uint32_t)strlen(long_query);

    EXPECT(split_input(long_query, long_len, &vec));
    EXPECT(vec.len == 104);
    EXPECT(vec.cap >= 104);

    uint32_t saved_cap = vec.cap;
    token_t* saved_ptr = vec.tokens;

    token_vec_reset(&vec);
    EXPECT(vec.len == 0);
    EXPECT(vec.cap == saved_cap);
    EXPECT(vec.tokens == saved_ptr);

    const char* second = "SELECT id FROM users;";
    EXPECT(split_input(second, (uint32_t)strlen(second), &vec));
    EXPECT(vec.len == 5);
    EXPECT(vec.cap == saved_cap);
    EXPECT(vec.tokens == saved_ptr);

    token_vec_reset(&vec);
    token_t dummy = { .token = (char*)second, .len = 1, .type = token_type_none, .description = token_desc_none };
    for (uint32_t i = 0; i < 5000; i++)
    {
        EXPECT(token_vec_push_back(&vec, &dummy));
    }
    EXPECT(vec.len == 5000);
    EXPECT(vec.cap > 4096);

    token_vec_reset(&vec);
    EXPECT(vec.len == 0);
    EXPECT(vec.cap == 64);
    EXPECT(vec.tokens != nullptr);

    EXPECT(split_input(second, (uint32_t)strlen(second), &vec));
    EXPECT(vec.len == 5);
    EXPECT(vec.cap == 64);
    EXPECT(vec.tokens != nullptr);

    token_vec_reset(nullptr);
    free_token_vec(&vec);
    EXPECT(vec.tokens == nullptr);
    EXPECT(vec.cap == 0);
    EXPECT(vec.len == 0);
    return PASS;
}

static int test_partial_tokens_on_error(void)
{
    token_vec_t vec = { 0 };
    EXPECT(token_vec_init(&vec, 8));

    const char* bad_esc = "INSERT INTO u VALUES('ok','bad\\z');";
    uint32_t bad_esc_len = (uint32_t)strlen(bad_esc);
    EXPECT(!split_input(bad_esc, bad_esc_len, &vec));
    EXPECT(vec.len == 8);
    EXPECT(vec.tokens[7].type == token_error);
    EXPECT(vec.tokens[7].description == token_err_invalid_escape);
    EXPECT(vec.tokens[7].len == 2);
    EXPECT(memcmp(vec.tokens[7].token, "\\z", 2) == 0);
    split_input_error(bad_esc, bad_esc_len, &vec);

    token_vec_reset(&vec);
    EXPECT(vec.len == 0);

    const char* dangling = "'abc\\";
    uint32_t dangling_len = (uint32_t)strlen(dangling);
    EXPECT(!split_input(dangling, dangling_len, &vec));
    EXPECT(vec.len == 1);
    EXPECT(vec.tokens[0].type == token_error);
    EXPECT(vec.tokens[0].description == token_err_dangling_escape);
    split_input_error(dangling, dangling_len, &vec);

    token_vec_reset(&vec);
    const char* unterm = "'abc";
    uint32_t unterm_len = (uint32_t)strlen(unterm);
    EXPECT(!split_input(unterm, unterm_len, &vec));
    EXPECT(vec.len == 1);
    EXPECT(vec.tokens[0].type == token_error);
    EXPECT(vec.tokens[0].description == token_err_unterminated_text);
    split_input_error(unterm, unterm_len, &vec);

    token_vec_reset(&vec);
    free_token_vec(&vec);
    return PASS;
}

static int test_split_errors_and_overflow(void)
{
    const char* err_inputs[] = {
        "'abc",
        "\"abc",
        "'abc\\'",
        "\"abc\\\"",
        "'abc\\",
        "\"abc\\",
        "INSERT INTO u VALUES('ok','bad\\z');",
        "\"bad\\x\"",
        "SELECT id FROM u WHERE name='unclosed"
    };
    const token_desc_t exp_descs[] = {
        token_err_unterminated_text,
        token_err_unterminated_text,
        token_err_unterminated_text,
        token_err_unterminated_text,
        token_err_dangling_escape,
        token_err_dangling_escape,
        token_err_invalid_escape,
        token_err_invalid_escape,
        token_err_unterminated_text
    };
    constexpr uint32_t err_count = (uint32_t)(sizeof(err_inputs) / sizeof(err_inputs[0]));

    token_vec_t vec = { 0 };
    EXPECT(token_vec_init(&vec, 8));

    for (uint32_t i = 0; i < err_count; i++)
    {
        uint32_t in_len = (uint32_t)strlen(err_inputs[i]);
        EXPECT(!split_input(err_inputs[i], in_len, &vec));
        EXPECT(vec.len > 0);
        EXPECT(vec.tokens[vec.len - 1].type == token_error);
        EXPECT(vec.tokens[vec.len - 1].description == exp_descs[i]);
        split_input_error(err_inputs[i], in_len, &vec);
        token_vec_reset(&vec);
        EXPECT(vec.len == 0);
    }

    EXPECT(!split_input(nullptr, 5, &vec));
    split_input_error(nullptr, 5, &vec);
    EXPECT(!split_input("SELECT 1;", 0, &vec));
    split_input_error("SELECT 1;", 0, &vec);
    EXPECT(!split_input("SELECT 1;", 9, nullptr));
    split_input_error("SELECT 1;", 9, nullptr);

    token_t dummy = { .token = (char*)"x", .len = 1, .type = token_type_none, .description = token_desc_none };
    EXPECT(!token_vec_init(nullptr, 64));
    EXPECT(!token_vec_push_back(nullptr, &dummy));
    EXPECT(!token_vec_push_back(&vec, nullptr));

    token_vec_t ovf = { .tokens = nullptr, .len = UINT32_MAX, .cap = UINT32_MAX };
    EXPECT(!token_vec_push_back(&ovf, &dummy));
    const char* ovf_query = "SELECT 1;";
    uint32_t ovf_len = (uint32_t)strlen(ovf_query);
    EXPECT(!split_input(ovf_query, ovf_len, &ovf));
    split_input_error(ovf_query, ovf_len, &ovf);

    uint32_t saved_cap = vec.cap;
    const char* tok_err_query = "INSERT INTO u VALUES('ok','bad\\z');";
    EXPECT(!tokenize(tok_err_query, (uint32_t)strlen(tok_err_query), &vec));
    EXPECT(vec.len == 0);
    EXPECT(vec.cap == saved_cap);

    free_token_vec(&vec);
    return PASS;
}

typedef struct {
    const char*  raw;
    token_type_t type;
    token_desc_t desc;
} expect_tok_t;

static int test_token_analyzer(void)
{
    const expect_tok_t cases[] = {
        { ".exit",       token_command,    token_cmd_exit },
        { ".HELP",       token_command,    token_cmd_help },
        { ".clear",      token_command,    token_cmd_clear },
        { ".status",     token_command,    token_cmd_status },
        { ".tables",     token_command,    token_cmd_tables },
        { ".dbs",        token_command,    token_cmd_dbs },
        { ".foo",        token_error,      token_desc_none },

        { "SeLeCt",      token_query,      token_query_select },
        { "SHOW",        token_query,      token_query_show },
        { "DATABASES",   token_query,      token_query_databases },
        { "TABLES",      token_query,      token_query_tables },
        { "IF",          token_query,      token_query_if },
        { "EXISTS",      token_query,      token_query_exists },
        { "DESCRIBE",    token_query,      token_query_describe },
        { "JOIN",        token_join,       token_join_join },
        { "LEFT",        token_join,       token_join_left },
        { "ON",          token_join,       token_join_on },
        { "PRIMARY",     token_constraint, token_constraint_primary },
        { "KEY",         token_constraint, token_constraint_key },
        { "WHERE",       token_filter,     token_filter_where },
        { "AND",         token_filter,     token_filter_and },
        { "LIMIT",       token_filter,     token_filter_limit },
        { "ORDER",       token_sort,       token_sort_order },
        { "BY",          token_sort,       token_sort_by },
        { "DESC",        token_sort,       token_sort_desc },
        { "COUNT",       token_func,       token_func_count },
        { "INT",         token_datatype,   token_data_int },
        { "VARCHAR",     token_datatype,   token_data_varchar },
        { "BLOB",        token_datatype,   token_data_blob },

        { "TRUE",        token_literal,    token_lit_bool },
        { "false",       token_literal,    token_lit_bool },
        { "NULL",        token_literal,    token_lit_null },
        { "'Alice'",     token_literal,    token_lit_text },
        { "'alice'",     token_literal,    token_lit_text },
        { "\"hi\"",      token_literal,    token_lit_text },
        { "0",           token_literal,    token_lit_int },
        { "42",          token_literal,    token_lit_int },
        { "3.14",        token_literal,    token_lit_float },
        { "0xFF01",      token_literal,    token_lit_blob },
        { "0Xdeadbeef",  token_literal,    token_lit_blob },

        { "1.2.3",       token_error,      token_desc_none },
        { "5.",          token_error,      token_desc_none },
        { "12abc",       token_error,      token_desc_none },
        { "0x",          token_error,      token_desc_none },
        { "0xF",         token_error,      token_desc_none },
        { "0xZZ",        token_error,      token_desc_none },
        { "'unclosed",   token_error,      token_desc_none },

        { "users",       token_identity,   token_desc_none },
        { "_col_1",      token_identity,   token_desc_none },

        { "==",          token_opr,        token_opr_eq },
        { "!=",          token_opr,        token_opr_neq },
        { "<=",          token_opr,        token_opr_lte },
        { ">=",          token_opr,        token_opr_gte },
        { "=",           token_opr,        token_opr_eq },
        { "<",           token_opr,        token_opr_lt },
        { ">",           token_opr,        token_opr_gt },
        { "+",           token_opr,        token_opr_add },
        { "-",           token_opr,        token_opr_sub },
        { "*",           token_opr,        token_opr_mul },
        { "/",           token_opr,        token_opr_div },
        { "%",           token_opr,        token_opr_mod },
        { ".",           token_opr,        token_opr_dot },

        { ",",           token_punc,       token_punc_comma },
        { ";",           token_punc,       token_punc_semicolon },
        { "(",           token_punc,       token_punc_lparen },
        { ")",           token_punc,       token_punc_rparen },
        { "[",           token_punc,       token_punc_lbracket },
        { "]",           token_punc,       token_punc_rbracket },

        { "@",           token_error,      token_desc_none },
        { "!",           token_error,      token_desc_none },
        { "\x01",        token_error,      token_desc_none }
    };

    constexpr uint32_t count = (uint32_t)(sizeof(cases) / sizeof(cases[0]));
    for (uint32_t i = 0; i < count; i++)
    {
        token_t tok = {
            .token = (char*)cases[i].raw,
            .len = (uint32_t)strlen(cases[i].raw),
            .type = token_type_none,
            .description = token_desc_none
        };
        token_analyzer(&tok);
        EXPECT(tok.type == cases[i].type);
        EXPECT(tok.description == cases[i].desc);
    }

    token_t empty = { .token = nullptr, .len = 0, .type = token_type_none, .description = token_desc_none };
    token_analyzer(&empty);
    EXPECT(empty.type == token_error);
    EXPECT(empty.description == token_desc_none);

    token_analyzer(nullptr);
    EXPECT(!identify_valid_literals(nullptr));

    const char* query =
        "SELECT a.name FROM d1.users a JOIN d2.orders b ON a.id=b.uid "
        "WHERE a.name='Alice' ORDER BY b.id DESC LIMIT 5;";
    const expect_tok_t exp_q[] = {
        { "SELECT",  token_query,    token_query_select },
        { "a",       token_identity, token_desc_none },
        { ".",       token_opr,      token_opr_dot },
        { "name",    token_identity, token_desc_none },
        { "FROM",    token_query,    token_query_from },
        { "d1",      token_identity, token_desc_none },
        { ".",       token_opr,      token_opr_dot },
        { "users",   token_identity, token_desc_none },
        { "a",       token_identity, token_desc_none },
        { "JOIN",    token_join,     token_join_join },
        { "d2",      token_identity, token_desc_none },
        { ".",       token_opr,      token_opr_dot },
        { "orders",  token_identity, token_desc_none },
        { "b",       token_identity, token_desc_none },
        { "ON",      token_join,     token_join_on },
        { "a",       token_identity, token_desc_none },
        { ".",       token_opr,      token_opr_dot },
        { "id",      token_identity, token_desc_none },
        { "=",       token_opr,      token_opr_eq },
        { "b",       token_identity, token_desc_none },
        { ".",       token_opr,      token_opr_dot },
        { "uid",     token_identity, token_desc_none },
        { "WHERE",   token_filter,   token_filter_where },
        { "a",       token_identity, token_desc_none },
        { ".",       token_opr,      token_opr_dot },
        { "name",    token_identity, token_desc_none },
        { "=",       token_opr,      token_opr_eq },
        { "'Alice'", token_literal,  token_lit_text },
        { "ORDER",   token_sort,     token_sort_order },
        { "BY",      token_sort,     token_sort_by },
        { "b",       token_identity, token_desc_none },
        { ".",       token_opr,      token_opr_dot },
        { "id",      token_identity, token_desc_none },
        { "DESC",    token_sort,     token_sort_desc },
        { "LIMIT",   token_filter,   token_filter_limit },
        { "5",       token_literal,  token_lit_int },
        { ";",       token_punc,     token_punc_semicolon }
    };
    constexpr uint32_t exp_q_len = (uint32_t)(sizeof(exp_q) / sizeof(exp_q[0]));

    token_vec_t vec = { 0 };
    EXPECT(token_vec_init(&vec, 64));
    EXPECT(tokenize(query, (uint32_t)strlen(query), &vec));
    EXPECT(vec.len == exp_q_len);

    for (uint32_t i = 0; i < exp_q_len; i++)
    {
        EXPECT(vec.tokens[i].type == exp_q[i].type);
        EXPECT(vec.tokens[i].description == exp_q[i].desc);
        EXPECT(vec.tokens[i].len == (uint32_t)strlen(exp_q[i].raw));
        EXPECT(memcmp(vec.tokens[i].token, exp_q[i].raw, vec.tokens[i].len) == 0);
    }

    free_token_vec(&vec);
    return PASS;
}

static const char* lit_type_name(token_type_t type)
{
    switch (type)
    {
        case token_literal: return "token_literal";
        case token_error:   return "token_error";
        default:            return "other";
    }
}

static const char* lit_desc_name(token_desc_t desc)
{
    switch (desc)
    {
        case token_desc_none:           return "token_desc_none";
        case token_lit_int:             return "token_lit_int";
        case token_lit_float:           return "token_lit_float";
        case token_lit_bool:            return "token_lit_bool";
        case token_lit_text:            return "token_lit_text";
        case token_lit_blob:            return "token_lit_blob";
        case token_lit_null:            return "token_lit_null";
        case token_err_invalid_number:  return "token_err_invalid_number";
        case token_err_number_overflow: return "token_err_number_overflow";
        case token_err_invalid_blob:    return "token_err_invalid_blob";
        default:                        return "other";
    }
}

static int test_decimals_and_literals(void)
{
    const expect_tok_t lit_cases[] = {
        { "0",                token_literal, token_lit_int },
        { "7",                token_literal, token_lit_int },
        { "999999999999",     token_literal, token_lit_int },
        { "9223372036854775807", token_literal, token_lit_int },
        { "00000000000000000000000042", token_literal, token_lit_int },
        { "0.0",              token_literal, token_lit_float },
        { "0.0001",           token_literal, token_lit_float },
        { "3.14",             token_literal, token_lit_float },
        { "19.99",            token_literal, token_lit_float },
        { "123456.789012345", token_literal, token_lit_float },

        { "''",               token_literal, token_lit_text },
        { "\"\"",             token_literal, token_lit_text },
        { "'0.5'",            token_literal, token_lit_text },
        { "'Alice'",          token_literal, token_lit_text },
        { "'it\\'s\\n100%'",  token_literal, token_lit_text },
        { "\"path\\\\file\\t\\r\\0\"", token_literal, token_lit_text },

        { "true",             token_literal, token_lit_bool },
        { "TRUE",             token_literal, token_lit_bool },
        { "false",            token_literal, token_lit_bool },
        { "FALSE",            token_literal, token_lit_bool },
        { "null",             token_literal, token_lit_null },
        { "NULL",             token_literal, token_lit_null },

        { "0x00",             token_literal, token_lit_blob },
        { "0x0A1B",           token_literal, token_lit_blob },
        { "0XdeadBEEF",       token_literal, token_lit_blob },

        { "9223372036854775808",           token_error, token_err_number_overflow },
        { "99999999999999999999999999999", token_error, token_err_number_overflow },

        { "1.2.3",            token_error,   token_err_invalid_number },
        { "0..1",             token_error,   token_err_invalid_number },
        { "5.",               token_error,   token_err_invalid_number },
        { "0.",               token_error,   token_err_invalid_number },
        { "12.34a",           token_error,   token_err_invalid_number },
        { "1e5",              token_error,   token_err_invalid_number },
        { "99_00",            token_error,   token_err_invalid_number },
        { "00abc",            token_error,   token_err_invalid_number },

        { "0x",               token_error,   token_err_invalid_blob },
        { "0X",               token_error,   token_err_invalid_blob },
        { "0xF",              token_error,   token_err_invalid_blob },
        { "0xABC",            token_error,   token_err_invalid_blob },
        { "0x1G",             token_error,   token_err_invalid_blob },
        { "0x12.34",          token_error,   token_err_invalid_blob },
        { "0xZZ",             token_error,   token_err_invalid_blob }
    };

    printf("--- decimals / literals / overflow ---\n");
    constexpr uint32_t lit_count = (uint32_t)(sizeof(lit_cases) / sizeof(lit_cases[0]));
    for (uint32_t i = 0; i < lit_count; i++)
    {
        token_t tok = {
            .token = (char*)lit_cases[i].raw,
            .len = (uint32_t)strlen(lit_cases[i].raw),
            .type = token_type_none,
            .description = token_desc_none
        };
        token_analyzer(&tok);
        error_analyzer(&tok);
        printf("  %-30s -> %-13s / %s\n", lit_cases[i].raw, lit_type_name(tok.type), lit_desc_name(tok.description));
        EXPECT(tok.type == lit_cases[i].type);
        EXPECT(tok.description == lit_cases[i].desc);
    }

    char huge_float[314];
    huge_float[0] = '1';
    memset(huge_float + 1, '0', 309);
    huge_float[310] = '.';
    huge_float[311] = '5';
    huge_float[312] = '\0';
    token_t huge_tok = {
        .token = huge_float,
        .len = 312,
        .type = token_type_none,
        .description = token_desc_none
    };
    token_analyzer(&huge_tok);
    error_analyzer(&huge_tok);
    printf("  %-30s -> %-13s / %s\n", "1<309 zeros>.5", lit_type_name(huge_tok.type), lit_desc_name(huge_tok.description));
    EXPECT(huge_tok.type == token_error);
    EXPECT(huge_tok.description == token_err_number_overflow);

    token_vec_t vec = { 0 };
    EXPECT(token_vec_init(&vec, 64));

    const char* ins = "INSERT INTO prices VALUES (1, 19.99, 0.05, -42.5, 'USD', true, NULL, 0x0A1B);";
    const expect_tok_t exp_ins[] = {
        { "INSERT", token_query,    token_query_insert },
        { "INTO",   token_query,    token_query_into },
        { "prices", token_identity, token_desc_none },
        { "VALUES", token_query,    token_query_values },
        { "(",      token_punc,     token_punc_lparen },
        { "1",      token_literal,  token_lit_int },
        { ",",      token_punc,     token_punc_comma },
        { "19.99",  token_literal,  token_lit_float },
        { ",",      token_punc,     token_punc_comma },
        { "0.05",   token_literal,  token_lit_float },
        { ",",      token_punc,     token_punc_comma },
        { "-",      token_opr,      token_opr_sub },
        { "42.5",   token_literal,  token_lit_float },
        { ",",      token_punc,     token_punc_comma },
        { "'USD'",  token_literal,  token_lit_text },
        { ",",      token_punc,     token_punc_comma },
        { "true",   token_literal,  token_lit_bool },
        { ",",      token_punc,     token_punc_comma },
        { "NULL",   token_literal,  token_lit_null },
        { ",",      token_punc,     token_punc_comma },
        { "0x0A1B", token_literal,  token_lit_blob },
        { ")",      token_punc,     token_punc_rparen },
        { ";",      token_punc,     token_punc_semicolon }
    };
    constexpr uint32_t exp_ins_len = (uint32_t)(sizeof(exp_ins) / sizeof(exp_ins[0]));

    EXPECT(tokenize(ins, (uint32_t)strlen(ins), &vec));
    EXPECT(vec.len == exp_ins_len);
    for (uint32_t i = 0; i < exp_ins_len; i++)
    {
        EXPECT(vec.tokens[i].type == exp_ins[i].type);
        EXPECT(vec.tokens[i].description == exp_ins[i].desc);
        EXPECT(vec.tokens[i].len == (uint32_t)strlen(exp_ins[i].raw));
        EXPECT(memcmp(vec.tokens[i].token, exp_ins[i].raw, vec.tokens[i].len) == 0);
    }

    token_vec_reset(&vec);
    const char* bad_lits = "SELECT 1.2.3, 5., 0xF, 0xZZ FROM t;";
    uint32_t bad_lits_len = (uint32_t)strlen(bad_lits);
    EXPECT(split_input(bad_lits, bad_lits_len, &vec));
    EXPECT(vec.len == 11);
    for (uint32_t i = 0; i < vec.len; i++)
    {
        token_analyzer(&vec.tokens[i]);
        error_analyzer(&vec.tokens[i]);
    }
    EXPECT(vec.tokens[1].type == token_error && vec.tokens[1].description == token_err_invalid_number);
    EXPECT(vec.tokens[3].type == token_error && vec.tokens[3].description == token_err_invalid_number);
    EXPECT(vec.tokens[5].type == token_error && vec.tokens[5].description == token_err_invalid_blob);
    EXPECT(vec.tokens[7].type == token_error && vec.tokens[7].description == token_err_invalid_blob);

    token_vec_reset(&vec);
    EXPECT(!tokenize(bad_lits, bad_lits_len, &vec));
    EXPECT(vec.len == 0);

    token_vec_reset(&vec);
    const char* q_err1 = "SELECT 'unclosed;";
    EXPECT(!tokenize(q_err1, (uint32_t)strlen(q_err1), &vec));
    EXPECT(vec.len == 0);

    const char* q_err2 = "SELECT 'bad\\q';";
    EXPECT(!tokenize(q_err2, (uint32_t)strlen(q_err2), &vec));
    EXPECT(vec.len == 0);

    free_token_vec(&vec);
    return PASS;
}

static int test_error_analyzer(void)
{
    const expect_tok_t err_cases[] = {
        { ".unknown",            token_error, token_err_cmd_inv },
        { "'unclosed",           token_error, token_err_unterminated_text },
        { "\"unclosed",          token_error, token_err_unterminated_text },
        { "1.2.3",               token_error, token_err_invalid_number },
        { "5.",                  token_error, token_err_invalid_number },
        { "12abc",               token_error, token_err_invalid_number },
        { "9223372036854775808", token_error, token_err_number_overflow },
        { "0x",                  token_error, token_err_invalid_blob },
        { "0xF",                 token_error, token_err_invalid_blob },
        { "0xZZ",                token_error, token_err_invalid_blob },
        { "@",                   token_error, token_err_invalid_char },
        { "!",                   token_error, token_err_invalid_char },
        { "\x01",                token_error, token_err_invalid_char }
    };
    constexpr uint32_t err_count = (uint32_t)(sizeof(err_cases) / sizeof(err_cases[0]));

    for (uint32_t i = 0; i < err_count; i++)
    {
        token_t tok = {
            .token = (char*)err_cases[i].raw,
            .len = (uint32_t)strlen(err_cases[i].raw),
            .type = token_type_none,
            .description = token_desc_none
        };
        token_analyzer(&tok);
        EXPECT(tok.type == token_error);
        EXPECT(tok.description == token_desc_none);
        error_analyzer(&tok);
        EXPECT(tok.type == err_cases[i].type);
        EXPECT(tok.description == err_cases[i].desc);
    }

    char huge_float[314];
    huge_float[0] = '1';
    memset(huge_float + 1, '0', 309);
    huge_float[310] = '.';
    huge_float[311] = '5';
    huge_float[312] = '\0';
    token_t huge_tok = { .token = huge_float, .len = 312, .type = token_type_none, .description = token_desc_none };
    token_analyzer(&huge_tok);
    error_analyzer(&huge_tok);
    EXPECT(huge_tok.type == token_error);
    EXPECT(huge_tok.description == token_err_number_overflow);

    token_t empty = { .token = nullptr, .len = 0, .type = token_type_none, .description = token_desc_none };
    token_analyzer(&empty);
    error_analyzer(&empty);
    EXPECT(empty.type == token_error);
    EXPECT(empty.description == token_err_empty_token);
    display_token_error(nullptr, 0, &empty);

    token_t valid = { .token = (char*)"SELECT", .len = 6, .type = token_type_none, .description = token_desc_none };
    token_analyzer(&valid);
    error_analyzer(&valid);
    EXPECT(valid.type == token_query);
    EXPECT(valid.description == token_query_select);

    error_analyzer(nullptr);
    display_token_error(nullptr, 0, nullptr);

    token_vec_t vec = { 0 };
    EXPECT(token_vec_init(&vec, 64));
    uint32_t saved_cap = vec.cap;

    const char* bad_query = "SELECT 1.2.3, 5., 0xF, 9223372036854775808, @ FROM t;";
    EXPECT(!tokenize(bad_query, (uint32_t)strlen(bad_query), &vec));
    EXPECT(vec.len == 0);
    EXPECT(vec.cap == saved_cap);

    const char* bad_cmd = ".unknown_cmd;";
    EXPECT(!tokenize(bad_cmd, (uint32_t)strlen(bad_cmd), &vec));
    EXPECT(vec.len == 0);
    EXPECT(vec.cap == saved_cap);

    free_token_vec(&vec);
    return PASS;
}

static int test_invalid_args(void)
{
    token_vec_t vec = { 0 };
    EXPECT(token_vec_init(&vec, 4));
    EXPECT(!split_input(nullptr, 5, &vec));
    EXPECT(!split_input("SELECT 1;", 0, &vec));
    EXPECT(!split_input("SELECT 1;", 9, nullptr));
    EXPECT(vec.len == 0);
    free_token_vec(&vec);
    return PASS;
}

int main(void)
{
    RUN_TEST(test_split_cases);
    RUN_TEST(test_vec_growth_and_reuse);
    RUN_TEST(test_partial_tokens_on_error);
    RUN_TEST(test_split_errors_and_overflow);
    RUN_TEST(test_token_analyzer);
    RUN_TEST(test_decimals_and_literals);
    RUN_TEST(test_error_analyzer);
    RUN_TEST(test_invalid_args);
    return PASS;
}
