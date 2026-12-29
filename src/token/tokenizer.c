/**
 * @file    tokenizer.c
 * @brief   Zero-copy query tokenizer and dynamic token vector implementation.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#include <token/tokenizer.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

bool split_input(const char* const buffer, uint32_t len, token_vec_t* const token_vec)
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
			bool closed = false;
			i++;
			while (i < len)
			{
				if (buffer[i] == '\\')
				{
					if (i + 1 >= len)
					{
						token_t err_tok = {
							.token = (char*)(buffer + i),
							.len = 1,
							.type = token_error,
							.description = token_err_dangling_escape
						};
						token_vec_push_back(token_vec, &err_tok);
						return false;
					}
					char esc = buffer[i + 1];
					if (esc != '\\' && esc != '\'' && esc != '"' &&
						esc != 'n' && esc != 't' && esc != 'r' && esc != '0')
					{
						token_t err_tok = {
							.token = (char*)(buffer + i),
							.len = 2,
							.type = token_error,
							.description = token_err_invalid_escape
						};
						token_vec_push_back(token_vec, &err_tok);
						return false;
					}
					i += 2;
					continue;
				}
				if (buffer[i] == quote)
				{
					closed = true;
					i++;
					break;
				}
				i++;
			}
			if (!closed)
			{
				token_t err_tok = {
					.token = (char*)(buffer + start),
					.len = i - start,
					.type = token_error,
					.description = token_err_unterminated_text
				};
				token_vec_push_back(token_vec, &err_tok);
				return false;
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
		else if (c == '.' && token_vec->len == 0 && i + 1 < len && isalpha((unsigned char)buffer[i + 1]))
		{
			i++;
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
			.type = token_type_none,
			.description = token_desc_none
		};

		if (!token_vec_push_back(token_vec, &tok))
		{
			return false;
		}
	}

	return true;
}

void split_input_error(const char* buffer, uint32_t len, const token_vec_t* const token_vec)
{
	if (!buffer || len == 0)
	{
		fprintf(stderr, "Split error: empty or null input buffer\n");
		return;
	}
	if (!token_vec)
	{
		fprintf(stderr, "Split error: null token vector\n");
		return;
	}
	if (token_vec->tokens && token_vec->len > 0 &&
		token_vec->tokens[token_vec->len - 1].type == token_error)
	{
		const token_t* err = &token_vec->tokens[token_vec->len - 1];
		const char* msg = "unknown split error";
		switch (err->description)
		{
			case token_err_unterminated_text:
				msg = "unterminated string literal";
				break;
			case token_err_invalid_escape:
				msg = "invalid escape sequence";
				break;
			case token_err_dangling_escape:
				msg = "dangling escape at end of input";
				break;
			default:
				break;
		}

		uint32_t col = 1;
		if (err->token >= buffer && err->token <= buffer + len)
		{
			col = (uint32_t)(err->token - buffer) + 1;
		}

		fprintf(stderr, "Split error at col %u: %s\n  %.*s\n  ", col, msg, (int)len, buffer);
		for (uint32_t s = 1; s < col; s++)
		{
			fputc(' ', stderr);
		}
		fputc('^', stderr);
		for (uint32_t t = 1; t < err->len; t++)
		{
			fputc('~', stderr);
		}
		fputc('\n', stderr);
		return;
	}

	fprintf(stderr, "Split error: token vector allocation failed (OOM or capacity overflow)\n");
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
	if (!split_input(buffer, len, token_vec))
	{
		split_input_error(buffer, len, token_vec);
		token_vec_reset(token_vec);
		return false;
	}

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
		uint32_t new_cap = 64;
		if (token_vec->cap > 0)
		{
			uint32_t grow = token_vec->cap >> 1;
			if (grow == 0) grow = 1;
			if (token_vec->cap > UINT32_MAX - grow) return false;
			new_cap = token_vec->cap + grow;
		}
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

void token_vec_reset(token_vec_t* const token_vec)
{
	if (!token_vec) return;
	token_vec->len = 0;

	constexpr uint32_t max_retain = 4096U;
	constexpr uint32_t reset_cap = 64U;
	if (token_vec->cap > max_retain)
	{
		token_t* mem = realloc(token_vec->tokens, sizeof(token_t) * (size_t)reset_cap);
		if (mem)
		{
			token_vec->tokens = mem;
			token_vec->cap = reset_cap;
		}
	}
}

void free_token_vec(token_vec_t* const token_vec)
{
	if (!token_vec) return;
	free(token_vec->tokens);
	token_vec->tokens = nullptr;
	token_vec->cap = 0;
	token_vec->len = 0;
}