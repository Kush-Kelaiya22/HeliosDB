/**
 * @file    commands.h
 * @brief   Command definitions and lookup interface for HeliosDB tokenizer.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#pragma once

#ifndef __COMMANDS__
#define __COMMANDS__
#include <tokenizer/tokenizer.h>

#ifdef __cplusplus
extern "C" {
#endif

	/**
	 * @brief   Read-only registry entry mapping a keyword or command to its token metadata.
	 */
	typedef struct
	{
		const char*  word;
		uint32_t     len;
		token_type_t type;
		token_desc_t desc;
	} keyword_entry_t;

	/**
	 * @brief      Performs a case-insensitive ASCII lookup in the keyword/command registry.
	 * @param[in]  word Pointer to the token slice to look up.
	 * @param[in]  len  Length of the token slice in bytes.
	 * @return     Pointer to matching keyword_entry_t, or nullptr if not found.
	 */
	const keyword_entry_t* lookup_keyword(const char* word, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif // __COMMANDS__