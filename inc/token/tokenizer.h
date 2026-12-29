/**
 * @file    tokenizer.h
 * @brief   Zero-copy query tokenizer types and public API for HeliosDB.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#pragma once


#ifndef __TOKENIZER__
#define __TOKENIZER__
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

	/**
	 * @brief   High-level token category produced by the tokenizer.
	 * @note    uint16_t keeps token_t at 16 bytes (4 per 64B cache line);
	 *          token_type_none = 0 prevents unanalyzed tokens from matching token_command.
	 */
	typedef enum : uint16_t
	{
		token_type_none = 0,
		token_command,
		token_query,
		token_join,
		token_constraint,
		token_filter,
		token_sort,
		token_func,
		token_datatype,
		token_literal,
		token_identity,
		token_opr,
		token_punc,
		token_error
	} token_type_t;

	/**
	 * @brief   Fine-grained token descriptor or error classification.
	 */
	typedef enum : uint16_t
	{
		token_desc_none = 0,

		token_cmd_exit,
		token_cmd_help,
		token_cmd_clear,
		token_cmd_status,
		token_cmd_tables,
		token_cmd_dbs,

		token_query_use,
		token_query_create,
		token_query_drop,
		token_query_alter,
		token_query_select,
		token_query_insert,
		token_query_update,
		token_query_delete,
		token_query_show,
		token_query_describe,
		token_query_database,
		token_query_databases,
		token_query_table,
		token_query_tables,
		token_query_view,
		token_query_index,
		token_query_from,
		token_query_into,
		token_query_values,
		token_query_set,
		token_query_as,
		token_query_add,
		token_query_column,
		token_query_if,
		token_query_exists,

		token_join_join,
		token_join_inner,
		token_join_left,
		token_join_right,
		token_join_full,
		token_join_cross,
		token_join_on,
		token_join_using,

		token_constraint_primary,
		token_constraint_foreign,
		token_constraint_key,
		token_constraint_references,
		token_constraint_unique,
		token_constraint_default,
		token_constraint_check,
		token_constraint_auto_increment,

		token_filter_where,
		token_filter_and,
		token_filter_or,
		token_filter_not,
		token_filter_in,
		token_filter_between,
		token_filter_like,
		token_filter_is,
		token_filter_having,
		token_filter_distinct,
		token_filter_limit,
		token_filter_offset,

		token_sort_order,
		token_sort_by,
		token_sort_asc,
		token_sort_desc,
		token_sort_group,

		token_func_count,
		token_func_sum,
		token_func_avg,
		token_func_min,
		token_func_max,

		token_data_int,
		token_data_bigint,
		token_data_float,
		token_data_decimal,
		token_data_datetime,
		token_data_bool,
		token_data_text,
		token_data_varchar,
		token_data_blob,

		token_lit_int,
		token_lit_float,
		token_lit_bool,
		token_lit_text,
		token_lit_blob,
		token_lit_null,

		token_opr_eq,
		token_opr_neq,
		token_opr_lt,
		token_opr_gt,
		token_opr_lte,
		token_opr_gte,
		token_opr_add,
		token_opr_sub,
		token_opr_mul,
		token_opr_div,
		token_opr_mod,
		token_opr_dot,

		token_punc_comma,
		token_punc_semicolon,
		token_punc_lparen,
		token_punc_rparen,
		token_punc_lbracket,
		token_punc_rbracket,

		token_err_cmd_inv,
		token_err_query_inv,
		token_err_unterminated_text,
		token_err_invalid_escape,
		token_err_dangling_escape,
		token_err_invalid_number,
		token_err_number_overflow,
		token_err_invalid_blob,
		token_err_invalid_char,
		token_err_empty_token
	} token_desc_t;

	/**
	 * @brief   Zero-copy token slice referencing the caller's input buffer.
	 */
	typedef struct
	{
		char* token; /* Non-null-terminated view into the caller's input buffer. */
		uint32_t len;
		token_type_t type;
		token_desc_t description;
	} token_t;

	/**
	 * @brief   Growable dynamic array of tokenized slices.
	 */
	typedef struct
	{
		token_t* tokens;
		uint32_t len;
		uint32_t cap;
	} token_vec_t;

	/**
	 * @brief         Splits a raw input buffer into zero-copy token slices.
	 * @param[in]     buffer    Pointer to the input buffer to slice.
	 * @param[in]     len       Length of the input buffer in bytes.
	 * @param[in,out] token_vec Destination token vector to populate.
	 * @return        true on success, false on invalid arguments or push failure.
	 */
	bool split_input(const char* buffer, uint32_t len, token_vec_t* const token_vec);

	/**
	 * @brief     Prints diagnostic details and caret location for a split_input() failure.
	 * @param[in] buffer    Input buffer passed to split_input().
	 * @param[in] len       Length of the input buffer in bytes.
	 * @param[in] token_vec Token vector populated up to the point of failure.
	 */
	void split_input_error(const char* buffer, uint32_t len, const token_vec_t* const token_vec);

	/**
	 * @brief         Classifies quoted text, integer/float, and even-length hex blob literals.
	 * @param[in,out] token Token to inspect and update.
	 * @return        true if the token was handled as a literal (valid or invalid), false otherwise.
	 */
	bool identify_valid_literals(token_t* const token);

	/**
	 * @brief         Assigns both type and descriptor for a single untyped token slice.
	 * @param[in,out] token Token to analyze and update.
	 */
	void token_analyzer(token_t* const token);

	/**
	 * @brief         Performs post-analysis lexical error processing on a single token.
	 * @param[in,out] token Token to validate and update.
	 */
	void error_analyzer(token_t* const token);

	/**
	 * @brief     Prints diagnostic details and caret location for a lexical token error.
	 * @param[in] buffer Input buffer containing the token slice (may be NULL).
	 * @param[in] len    Length of the input buffer in bytes.
	 * @param[in] token  Token to report (no-op if NULL or not token_error).
	 */
	void display_token_error(const char* buffer, uint32_t len, const token_t* const token);

	/**
	 * @brief         Runs the full tokenization pipeline over an input buffer.
	 * @param[in]     buffer    Pointer to the input buffer to tokenize.
	 * @param[in]     len       Length of the input buffer in bytes.
	 * @param[in,out] token_vec Destination token vector to populate.
	 * @return        true on success, false if splitting fails or any token has a lexical error.
	 */
	bool tokenize(const char* const buffer, uint32_t len, token_vec_t* const token_vec);

	/**
	 * @brief      Initializes a token vector with an initial capacity.
	 * @param[out] token_vec Token vector to initialize.
	 * @param[in]  cap       Initial element capacity (defaults to 64 if 0).
	 * @return     true on success, false on invalid pointer, overflow, or OOM.
	 */
	bool token_vec_init(token_vec_t* const token_vec, uint32_t cap);

	/**
	 * @brief         Appends a token to a token vector, growing storage if needed.
	 * @param[in,out] token_vec Destination token vector.
	 * @param[in]     token     Token value to copy into the vector.
	 * @return        true on success, false on invalid pointer, overflow, or OOM.
	 */
	bool token_vec_push_back(token_vec_t* const  token_vec, token_t* const token);

	/**
	 * @brief         Clears active tokens and shrinks capacity back to 64 if capacity exceeds 4096.
	 * @param[in,out] token_vec Token vector to reset (safe if NULL).
	 */
	void token_vec_reset(token_vec_t* const token_vec);

	/**
	 * @brief         Releases memory owned by a token vector and resets its state.
	 * @param[in,out] token_vec Token vector to free (safe if NULL).
	 */
	void free_token_vec(token_vec_t* const token_vec);

#ifdef __cplusplus
}
#endif

#endif // __TOKENIZER__