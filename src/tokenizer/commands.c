/**
 * @file    commands.c
 * @brief   Command definitions and lookup implementation for HeliosDB tokenizer.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#include <tokenizer/commands.h>
#include <ctype.h>

/* All entries are lowercase with compile-time lengths for ASCII tolower() matching. */
#define KW_ENTRY(str, t, d) { (str), (uint32_t)(sizeof(str) - 1), (t), (d) }

static const keyword_entry_t keywords[] = {
	KW_ENTRY(".exit",          token_command,    token_cmd_exit),
	KW_ENTRY(".help",          token_command,    token_cmd_help),
	KW_ENTRY(".clear",         token_command,    token_cmd_clear),
	KW_ENTRY(".status",        token_command,    token_cmd_status),
	KW_ENTRY(".tables",        token_command,    token_cmd_tables),
	KW_ENTRY(".dbs",           token_command,    token_cmd_dbs),

	KW_ENTRY("use",            token_query,      token_query_use),
	KW_ENTRY("create",         token_query,      token_query_create),
	KW_ENTRY("drop",           token_query,      token_query_drop),
	KW_ENTRY("alter",          token_query,      token_query_alter),
	KW_ENTRY("select",         token_query,      token_query_select),
	KW_ENTRY("insert",         token_query,      token_query_insert),
	KW_ENTRY("update",         token_query,      token_query_update),
	KW_ENTRY("delete",         token_query,      token_query_delete),
	KW_ENTRY("show",           token_query,      token_query_show),
	KW_ENTRY("describe",       token_query,      token_query_describe),
	KW_ENTRY("database",       token_query,      token_query_database),
	KW_ENTRY("databases",      token_query,      token_query_databases),
	KW_ENTRY("table",          token_query,      token_query_table),
	KW_ENTRY("tables",         token_query,      token_query_tables),
	KW_ENTRY("view",           token_query,      token_query_view),
	KW_ENTRY("index",          token_query,      token_query_index),
	KW_ENTRY("from",           token_query,      token_query_from),
	KW_ENTRY("into",           token_query,      token_query_into),
	KW_ENTRY("values",         token_query,      token_query_values),
	KW_ENTRY("set",            token_query,      token_query_set),
	KW_ENTRY("as",             token_query,      token_query_as),
	KW_ENTRY("add",            token_query,      token_query_add),
	KW_ENTRY("column",         token_query,      token_query_column),
	KW_ENTRY("if",             token_query,      token_query_if),
	KW_ENTRY("exists",         token_query,      token_query_exists),

	KW_ENTRY("join",           token_join,       token_join_join),
	KW_ENTRY("inner",          token_join,       token_join_inner),
	KW_ENTRY("left",           token_join,       token_join_left),
	KW_ENTRY("right",          token_join,       token_join_right),
	KW_ENTRY("full",           token_join,       token_join_full),
	KW_ENTRY("cross",          token_join,       token_join_cross),
	KW_ENTRY("on",             token_join,       token_join_on),
	KW_ENTRY("using",          token_join,       token_join_using),

	KW_ENTRY("primary",        token_constraint, token_constraint_primary),
	KW_ENTRY("foreign",        token_constraint, token_constraint_foreign),
	KW_ENTRY("key",            token_constraint, token_constraint_key),
	KW_ENTRY("references",     token_constraint, token_constraint_references),
	KW_ENTRY("unique",         token_constraint, token_constraint_unique),
	KW_ENTRY("default",        token_constraint, token_constraint_default),
	KW_ENTRY("check",          token_constraint, token_constraint_check),
	KW_ENTRY("auto_increment", token_constraint, token_constraint_auto_increment),

	KW_ENTRY("where",          token_filter,     token_filter_where),
	KW_ENTRY("and",            token_filter,     token_filter_and),
	KW_ENTRY("or",             token_filter,     token_filter_or),
	KW_ENTRY("not",            token_filter,     token_filter_not),
	KW_ENTRY("in",             token_filter,     token_filter_in),
	KW_ENTRY("between",        token_filter,     token_filter_between),
	KW_ENTRY("like",           token_filter,     token_filter_like),
	KW_ENTRY("is",             token_filter,     token_filter_is),
	KW_ENTRY("having",         token_filter,     token_filter_having),
	KW_ENTRY("distinct",       token_filter,     token_filter_distinct),
	KW_ENTRY("limit",          token_filter,     token_filter_limit),
	KW_ENTRY("offset",         token_filter,     token_filter_offset),

	KW_ENTRY("order",          token_sort,       token_sort_order),
	KW_ENTRY("by",             token_sort,       token_sort_by),
	KW_ENTRY("asc",            token_sort,       token_sort_asc),
	KW_ENTRY("desc",           token_sort,       token_sort_desc),
	KW_ENTRY("group",          token_sort,       token_sort_group),

	KW_ENTRY("count",          token_func,       token_func_count),
	KW_ENTRY("sum",            token_func,       token_func_sum),
	KW_ENTRY("avg",            token_func,       token_func_avg),
	KW_ENTRY("min",            token_func,       token_func_min),
	KW_ENTRY("max",            token_func,       token_func_max),

	KW_ENTRY("int",            token_datatype,   token_data_int),
	KW_ENTRY("bigint",         token_datatype,   token_data_bigint),
	KW_ENTRY("float",          token_datatype,   token_data_float),
	KW_ENTRY("decimal",        token_datatype,   token_data_decimal),
	KW_ENTRY("datetime",       token_datatype,   token_data_datetime),
	KW_ENTRY("bool",           token_datatype,   token_data_bool),
	KW_ENTRY("text",           token_datatype,   token_data_text),
	KW_ENTRY("varchar",        token_datatype,   token_data_varchar),
	KW_ENTRY("blob",           token_datatype,   token_data_blob),

	KW_ENTRY("true",           token_literal,    token_lit_bool),
	KW_ENTRY("false",          token_literal,    token_lit_bool),
	KW_ENTRY("null",           token_literal,    token_lit_null)
};

const keyword_entry_t* lookup_keyword(const char* word, uint32_t len)
{
	if (!word || len == 0) return nullptr;

	constexpr uint32_t count = (uint32_t)(sizeof(keywords) / sizeof(keywords[0]));
	for (uint32_t i = 0; i < count; i++)
	{
		if (keywords[i].len != len) continue;

		bool match = true;
		for (uint32_t j = 0; j < len; j++)
		{
			if (tolower((unsigned char)word[j]) != (unsigned char)keywords[i].word[j])
			{
				match = false;
				break;
			}
		}

		if (match) return &keywords[i];
	}

	return nullptr;
}