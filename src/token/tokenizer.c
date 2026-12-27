/**
 * @file    tokenizer.c
 * @brief   Zero-copy query tokenizer and dynamic token vector implementation.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#include <token/tokenizer.h>
#include <stdlib.h>
#include <ctype.h>

bool split_input(const char* buffer, uint32_t len, token_vec_t* const token_vec)
{
	if (!token_vec) return false;
	if (!buffer || len == 0) return false;

	uint32_t i = 0;
	while (i < len)
	{
		unsigned char c = (unsigned char)buffer[i];

		if (isspace(c))
		{
			i++;
			continue;
		}

		uint32_t start = i;

		if (c == '\'' || c == '"')
		{
			char quote = (char)c;
			i++;
			while (i < len)
			{
				if (buffer[i] == '\\' && i + 1 < len)
				{
					i += 2;
					continue;
				}
				if (buffer[i] == quote)
				{
					i++;
					break;
				}
				i++;
			}
		}
		else if (isdigit(c))
		{
			while (i < len && (isalnum((unsigned char)buffer[i]) || buffer[i] == '.'))
			{
				i++;
			}
		}
		else if (isalpha(c) || c == '_')
		{
			while (i < len && (isalnum((unsigned char)buffer[i]) || buffer[i] == '_'))
			{
				i++;
			}
		}
		else if ((c == '!' || c == '<' || c == '>' || c == '=') &&
				 (i + 1 < len && buffer[i + 1] == '='))
		{
			i += 2;
		}
		else
		{
			i++;
		}

		token_t tok = {
			.token = (char*)(buffer + start),
			.len = i - start,
			.type = 0,
			.description = token_desc_none
		};

		if (!token_vec_push_back(token_vec, &tok))
		{
			free_token_vec(token_vec);
			return false;
		}
	}

	return true;
}

void token_type_analyzer(token_t* const token)
{
}

void token_desc_analyzer(token_t* const token)
{
}

void token_err_analyzer(token_t* const token)
{
}

bool tokenize(const char* const buffer, uint32_t len, token_vec_t* const token_vec)
{
	if (!split_input(buffer, len, token_vec)) return false;

	for (uint32_t i = 0; i < token_vec->len; i++)
	{
		token_type_analyzer(&token_vec->tokens[i]);
		token_desc_analyzer(&token_vec->tokens[i]);
		token_err_analyzer(&token_vec->tokens[i]);
	}

	return true;
}

bool token_vec_init(token_vec_t* const token_vec, uint32_t cap)
{
	if (!token_vec) return false;
	if (cap == 0) cap = 64;
	if ((size_t)cap > SIZE_MAX / sizeof(token_t))
	{
		token_vec->tokens = nullptr;
		token_vec->cap = 0;
		token_vec->len = 0;
		return false;
	}

	token_t* mem = malloc(sizeof(token_t) * (size_t)cap);
	if (!mem)
	{
		token_vec->tokens = nullptr;
		token_vec->cap = 0;
		token_vec->len = 0;
		return false;
	}

	token_vec->tokens = mem;
	token_vec->cap = cap;
	token_vec->len = 0;
	return true;
}

bool token_vec_push_back(token_vec_t* const token_vec, token_t* const token)
{
	if (!token_vec || !token) return false;

	if (token_vec->len == token_vec->cap)
	{
		if (token_vec->cap > UINT32_MAX / 2) return false;
		uint32_t new_cap = token_vec->cap ? token_vec->cap * 2 : 64;
		if ((size_t)new_cap > SIZE_MAX / sizeof(token_t)) return false;

		token_t* mem = realloc(token_vec->tokens, sizeof(token_t) * (size_t)new_cap);
		if (!mem) return false;

		token_vec->tokens = mem;
		token_vec->cap = new_cap;
	}

	token_vec->tokens[token_vec->len] = *token;
	token_vec->len++;
	return true;
}

void free_token_vec(token_vec_t* const token_vec)
{
	if (!token_vec) return;
	free(token_vec->tokens);
	token_vec->tokens = nullptr;
	token_vec->cap = 0;
	token_vec->len = 0;
}