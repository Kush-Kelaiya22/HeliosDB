/**
 * @file    tokenizer.c
 * @brief   Zero-copy query tokenizer and dynamic token vector implementation.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#include <tokenizer/tokenizer.h>
#include <tokenizer/commands.h>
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
			/* Strict escape whitelist; push trailing token_error without resetting so split_input_error() can report col. */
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
			/* Absorb alnum/'.' so malformed numbers (1.2.3, 12abc) and 0x blobs stay single slices for Stage 2/3. */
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
			/* Only keep leading .cmd whole; non-leading '.' (db.table.col) splits as its own operator token. */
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

bool identify_valid_literals(token_t* const token)
{
	if (!token || !token->token || token->len == 0) return false;

	unsigned char c = (unsigned char)token->token[0];

	if (c == '\'' || c == '"')
	{
		if (token->len >= 2 && token->token[token->len - 1] == token->token[0])
		{
			token->type = token_literal;
			token->description = token_lit_text;
		}
		else
		{
			token->type = token_error;
			token->description = token_desc_none;
		}
		return true;
	}

	if (isdigit(c))
	{
		if (token->len >= 2 && token->token[0] == '0' &&
			(token->token[1] == 'x' || token->token[1] == 'X'))
		{
			/* Blobs store whole bytes, so require 0x plus an even count of hex digits. */
			bool valid = (token->len >= 4) && (((token->len - 2) % 2) == 0);
			if (valid)
			{
				for (uint32_t i = 2; i < token->len; i++)
				{
					if (!isxdigit((unsigned char)token->token[i]))
					{
						valid = false;
						break;
					}
				}
			}
			if (valid)
			{
				token->type = token_literal;
				token->description = token_lit_blob;
			}
			else
			{
				token->type = token_error;
				token->description = token_desc_none;
			}
			return true;
		}

		bool valid = true;
		uint32_t dots = 0;
		for (uint32_t i = 0; i < token->len; i++)
		{
			if (token->token[i] == '.')
			{
				dots++;
				if (dots > 1 || i + 1 == token->len)
				{
					valid = false;
					break;
				}
			}
			else if (!isdigit((unsigned char)token->token[i]))
			{
				valid = false;
				break;
			}
		}

		if (valid)
		{
			if (dots == 0)
			{
				/* Pre-check against INT64_MAX; leave description unset for Stage 3 error_analyzer(). */
				uint64_t val = 0;
				bool overflow = false;
				for (uint32_t i = 0; i < token->len; i++)
				{
					uint64_t digit = (uint64_t)(token->token[i] - '0');
					if (val > ((uint64_t)INT64_MAX - digit) / 10)
					{
						overflow = true;
						break;
					}
					val = val * 10 + digit;
				}
				if (overflow)
				{
					token->type = token_error;
					token->description = token_desc_none;
					return true;
				}
				token->type = token_literal;
				token->description = token_lit_int;
			}
			else
			{
				uint32_t i = 0;
				while (i < token->len && token->token[i] == '0')
				{
					i++;
				}
				uint32_t int_digits = 0;
				while (i < token->len && token->token[i] != '.')
				{
					int_digits++;
					i++;
				}
				/* Reject > 308 non-leading-zero integer digits (exceeds IEEE-754 double DBL_MAX). */
				if (int_digits > 308)
				{
					token->type = token_error;
					token->description = token_desc_none;
					return true;
				}
				token->type = token_literal;
				token->description = token_lit_float;
			}
		}
		else
		{
			token->type = token_error;
			token->description = token_desc_none;
		}
		return true;
	}

	return false;
}

void token_analyzer(token_t* const token)
{
	if (!token) return;
	if (!token->token || token->len == 0)
	{
		token->type = token_error;
		token->description = token_desc_none;
		return;
	}

	unsigned char c = (unsigned char)token->token[0];

	if (c == '.' && token->len > 1)
	{
		const keyword_entry_t* kw = lookup_keyword(token->token, token->len);
		if (kw)
		{
			token->type = kw->type;
			token->description = kw->desc;
		}
		else
		{
			token->type = token_error;
			token->description = token_desc_none;
		}
		return;
	}

	if (identify_valid_literals(token)) return;

	if (isalpha(c) || c == '_')
	{
		const keyword_entry_t* kw = lookup_keyword(token->token, token->len);
		if (kw)
		{
			token->type = kw->type;
			token->description = kw->desc;
		}
		else
		{
			token->type = token_identity;
			token->description = token_desc_none;
		}
		return;
	}

	if (token->len == 2 && token->token[1] == '=')
	{
		switch (c)
		{
			case '=': token->type = token_opr; token->description = token_opr_eq;  return;
			case '!': token->type = token_opr; token->description = token_opr_neq; return;
			case '<': token->type = token_opr; token->description = token_opr_lte; return;
			case '>': token->type = token_opr; token->description = token_opr_gte; return;
			default:  break;
		}
	}

	if (token->len == 1)
	{
		switch (c)
		{
			case '=': token->type = token_opr;  token->description = token_opr_eq;         return;
			case '<': token->type = token_opr;  token->description = token_opr_lt;         return;
			case '>': token->type = token_opr;  token->description = token_opr_gt;         return;
			case '+': token->type = token_opr;  token->description = token_opr_add;        return;
			case '-': token->type = token_opr;  token->description = token_opr_sub;        return;
			case '*': token->type = token_opr;  token->description = token_opr_mul;        return;
			case '/': token->type = token_opr;  token->description = token_opr_div;        return;
			case '%': token->type = token_opr;  token->description = token_opr_mod;        return;
			case '.': token->type = token_opr;  token->description = token_opr_dot;        return;
			case ',': token->type = token_punc; token->description = token_punc_comma;     return;
			case ';': token->type = token_punc; token->description = token_punc_semicolon; return;
			case '(': token->type = token_punc; token->description = token_punc_lparen;    return;
			case ')': token->type = token_punc; token->description = token_punc_rparen;    return;
			case '[': token->type = token_punc; token->description = token_punc_lbracket;  return;
			case ']': token->type = token_punc; token->description = token_punc_rbracket;  return;
			default:  break;
		}
	}

	token->type = token_error;
	token->description = token_desc_none;
}

void error_analyzer(token_t* const token)
{
	if (!token || token->type != token_error || token->description != token_desc_none) return;
	if (!token->token || token->len == 0)
	{
		token->description = token_err_empty_token;
		return;
	}

	unsigned char c = (unsigned char)token->token[0];

	if (c == '.' && token->len > 1)
	{
		token->description = token_err_cmd_inv;
		return;
	}

	if (c == '\'' || c == '"')
	{
		token->description = token_err_unterminated_text;
		return;
	}

	if (isdigit(c))
	{
		if (token->len >= 2 && token->token[0] == '0' &&
			(token->token[1] == 'x' || token->token[1] == 'X'))
		{
			token->description = token_err_invalid_blob;
			return;
		}

		bool syntactically_valid = true;
		uint32_t dots = 0;
		for (uint32_t i = 0; i < token->len; i++)
		{
			if (token->token[i] == '.')
			{
				dots++;
				if (dots > 1 || i + 1 == token->len)
				{
					syntactically_valid = false;
					break;
				}
			}
			else if (!isdigit((unsigned char)token->token[i]))
			{
				syntactically_valid = false;
				break;
			}
		}

		/* Syntactically valid digits already flagged token_error by Stage 2 must be numeric overflows. */
		token->description = syntactically_valid ? token_err_number_overflow : token_err_invalid_number;
		return;
	}

	token->description = token_err_invalid_char;
}

void display_token_error(const char* buffer, uint32_t len, const token_t* const token)
{
	if (!token || token->type != token_error) return;

	const char* msg = "unknown token error";
	switch (token->description)
	{
		case token_err_cmd_inv:           msg = "invalid command"; break;
		case token_err_query_inv:         msg = "invalid query"; break;
		case token_err_unterminated_text: msg = "unterminated string literal"; break;
		case token_err_invalid_escape:    msg = "invalid escape sequence"; break;
		case token_err_dangling_escape:   msg = "dangling escape at end of input"; break;
		case token_err_invalid_number:    msg = "invalid numeric literal"; break;
		case token_err_number_overflow:   msg = "numeric literal overflow"; break;
		case token_err_invalid_blob:      msg = "invalid hex blob literal"; break;
		case token_err_invalid_char:      msg = "invalid character or symbol"; break;
		case token_err_empty_token:       msg = "empty token"; break;
		default:                          break;
	}

	if (buffer && len > 0 && token->token && token->token >= buffer && token->token <= buffer + len)
	{
		uint32_t col = (uint32_t)(token->token - buffer) + 1;
		fprintf(stderr, "Token error at col %u: %s\n  %.*s\n  ", col, msg, (int)len, buffer);
		for (uint32_t s = 1; s < col; s++)
		{
			fputc(' ', stderr);
		}
		fputc('^', stderr);
		for (uint32_t t = 1; t < token->len; t++)
		{
			fputc('~', stderr);
		}
		fputc('\n', stderr);
		return;
	}

	fprintf(stderr, "Token error: %s\n", msg);
}

bool tokenize(const char* const buffer, uint32_t len, token_vec_t* const token_vec)
{
	if (!split_input(buffer, len, token_vec))
	{
		split_input_error(buffer, len, token_vec);
		token_vec_reset(token_vec);
		return false;
	}

	bool has_error = false;
	for (uint32_t i = 0; i < token_vec->len; i++)
	{
		token_analyzer(&token_vec->tokens[i]);
		error_analyzer(&token_vec->tokens[i]);
		if (token_vec->tokens[i].type == token_error)
		{
			display_token_error(buffer, len, &token_vec->tokens[i]);
			has_error = true;
		}
	}

	if (has_error)
	{
		token_vec_reset(token_vec);
		return false;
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
		/* Overflow-safe 1.5x growth (cap + cap/2) using a temp pointer to preserve the old buffer on failure. */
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

	/* Keep hot buffers <= 4096 tokens (64 KB); shrink oversized spikes back to 64. */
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