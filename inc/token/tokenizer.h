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
	 */
	typedef enum : uint16_t
	{
		token_type_none = 0,
		token_command,
		token_query,
		token_filter,
		token_sort,
		token_data,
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

		token_query_use,
		token_query_create,
		token_query_select,
		token_query_database,
		token_query_table,
		token_query_from,
		token_query_insert,
		token_query_show,
		token_query_desc,

		token_data_int,
		token_data_float,
		token_data_decimal,
		token_data_datetime,
		token_data_bool,
		token_data_text,
		token_data_blob,


		token_err_cmd_inv,
		token_err_query_inv,
		token_err_query_,
		token_err_unterminated_text,
		token_err_invalid_escape,
		token_err_dangling_escape,

		token_err_data_type_mismatch,
		token_err_data_argument_mismatch
	} token_desc_t;

	/**
	 * @brief   Zero-copy token slice referencing the caller's input buffer.
	 */
	typedef struct
	{
		char* token;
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
	 * @brief         Assigns the high-level token type for a single token.
	 * @param[in,out] token Token to analyze and update.
	 */
	void token_type_analyzer(token_t* const token);

	/**
	 * @brief         Assigns the detailed description for a single token.
	 * @param[in,out] token Token to analyze and update.
	 */
	void token_desc_analyzer(token_t* const token);

	/**
	 * @brief         Validates a single token and marks lexical errors if present.
	 * @param[in,out] token Token to validate and update.
	 */
	void token_err_analyzer(token_t* const token);

	/**
	 * @brief         Runs the full tokenization pipeline over an input buffer.
	 * @param[in]     buffer    Pointer to the input buffer to tokenize.
	 * @param[in]     len       Length of the input buffer in bytes.
	 * @param[in,out] token_vec Destination token vector to populate.
	 * @return        true on success, false if splitting fails.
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