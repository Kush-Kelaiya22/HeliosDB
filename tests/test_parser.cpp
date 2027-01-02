/**
 * @file    test_parser.cpp
 * @brief   Parser and verifier tests.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#include <cstdint>
#include <limits>
#include <string>

#include <parser/parser.hpp>

#include "test_util.hpp"

using namespace helios;

namespace {

/** All results of an input: commands as text, errors as "error@offset: message". */
std::string run(std::string_view input) {
	std::string out;
	for (const ParseResult& result : parse(input)) {
		if (!out.empty()) out += "\n";
		if (const auto* error = std::get_if<Diagnostic>(&result)) {
			out += "error@" + std::to_string(error->offset) + ": " + error->message;
		} else {
			out += to_string(std::get<Command>(result));
		}
	}
	return out;
}

void accepts(std::string_view input, std::string_view expected) { expect_equal(run(input), expected, input); }

/** The error must be at the given offset and contain the given words. */
void rejects(std::string_view input, std::size_t offset, std::string_view words) {
	const std::string actual = run(input);
	const std::string prefix = "error@" + std::to_string(offset) + ": ";
	const bool ok = actual.starts_with(prefix) && actual.find(words) != std::string::npos;
	expect_equal(ok ? "" : actual, "", std::string(input.substr(0, 60)) + "  <- " + prefix + std::string(words));
}

std::string where(const std::string& condition) {
	const std::string out = run("SELECT * FROM t WHERE " + condition);
	const std::string label = "where:    ";
	const std::size_t at = out.find(label);
	return at == std::string::npos ? out : out.substr(at + label.size());
}

std::string repeat(std::string_view text, int count) {
	std::string out;
	for (int i = 0; i < count; i++) out += text;
	return out;
}

/** The value of the single literal in an INSERT. The result must stay alive. */
template <typename T>
void inserts(const std::string& value, const T& expected) {
	const auto results = parse("INSERT INTO t VALUES (" + value + ")");
	const auto* command = std::get_if<Command>(&results.at(0));
	expect_equal(command != nullptr, true, value);
	if (!command) return;
	const auto& literal = std::get<Literal>(std::get<Insert>(*command).rows[0].values[0]->node);
	const T* actual = std::get_if<T>(&literal.value);
	expect_equal(actual != nullptr, true, value + " has the right type");
	if (actual) expect_equal(*actual, expected, value);
}

void test_commands() {
	accepts("EXIT", "EXIT");
	accepts("help;", "HELP");
	accepts("use shop;", "USE shop");
	accepts("SHOW TABLES; show databases", "SHOW TABLES\nSHOW DATABASES");
	accepts("DESC users;", "DESC users");
	accepts("CREATE DATABASE shop;", "CREATE DATABASE shop");
	accepts("CREATE TABLE t(a INT,b FLOAT,c DECIMAL,d DATETIME,e BOOL,f TEXT,g BLOB);",
	        "CREATE TABLE t\n  columns:  a INT, b FLOAT, c DECIMAL, d DATETIME, e BOOL, f TEXT, g BLOB");
	accepts("CREATE TABLE t(text TEXT)", "CREATE TABLE t\n  columns:  text TEXT");
	accepts("INSERT INTO t(a,b)VALUES(1,'x'),(-2,NULL);",
	        "INSERT INTO t\n  columns:  a, b\n  row:      1, 'x'\n  row:      -2, NULL");
	accepts("DELETE FROM t;", "DELETE FROM t");
	accepts("DELETE FROM t WHERE id = 3 AND a IS NULL", "DELETE FROM t\n  where:    ((id = 3) AND (a IS NULL))");
	accepts("UPDATE t SET a = 1;", "UPDATE t\n  set:      a = 1");
	accepts("UPDATE t SET a = a + 1, b = 'x' WHERE id = 3",
	        "UPDATE t\n  set:      a = (a + 1), b = 'x'\n  where:    (id = 3)");
	accepts("DROP TABLE users;", "DROP TABLE users");
	accepts("drop database shop;", "DROP DATABASE shop");
	accepts("SELECT age AS years, u.age + 1 AS next FROM users AS u ORDER BY years;",
	        "SELECT FROM users AS u\n  columns:  age AS years, (u.age + 1) AS next\n  order by: years ASC");
	accepts("SELECT a, b AS c FROM t", "SELECT FROM t\n  columns:  a, b AS c");
	accepts("CREATE TABLE t (id INT PRIMARY KEY, mail TEXT UNIQUE NOT NULL, age INT);",
	        "CREATE TABLE t\n  columns:  id INT PRIMARY KEY, mail TEXT UNIQUE NOT NULL, age INT");
	accepts("CREATE TABLE t (key TEXT NOT NULL UNIQUE)", "CREATE TABLE t\n  columns:  key TEXT UNIQUE NOT NULL");
	accepts("SELECT*FROM t;", "SELECT FROM t\n  columns:  *");
	accepts("SELECT(a+b)*(c-d),u.x FROM t WHERE a>=21 ORDER BY t.a DESC,b;",
	        "SELECT FROM t\n  columns:  ((a + b) * (c - d)), u.x\n  where:    (a >= 21)\n  order by: t.a DESC, b ASC");
	accepts("", "");
	accepts(" ;; -- nothing\n;", "");
}

void test_precedence() {
	expect_equal(where("a=1 OR b=2 AND NOT c=3"), "((a = 1) OR ((b = 2) AND (NOT (c = 3))))", "logic");
	expect_equal(where("1+2*3-4/5 > -x"), "(((1 + (2 * 3)) - (4 / 5)) > (- x))", "arithmetic");
	expect_equal(where("8-4-2 = 2"), "(((8 - 4) - 2) = 2)", "left to right");
	expect_equal(where("a-1 <> 0"), "((a - 1) != 0)", "minus without spaces");
	expect_equal(where("(a OR b) AND !c"), "((a OR b) AND (NOT c))", "parentheses");
	expect_equal(where("a IS NULL OR b IS NOT NULL"), "((a IS NULL) OR (b IS NOT NULL))", "null checks");
}

void test_data() {
	inserts<std::int64_t>("9223372036854775807", std::numeric_limits<std::int64_t>::max());
	inserts<std::int64_t>("-9223372036854775808", std::numeric_limits<std::int64_t>::min());
	inserts<double>("-2.5", -2.5);
	inserts<double>(".5", 0.5);
	inserts<double>("1.5e-3", 0.0015);
	inserts<bool>("true", true);
	inserts<bool>("FALSE", false);
	inserts<std::string>("'it''s'", "it's");
	inserts<std::string>("'it\\'s'", "it's");
	inserts<std::string>("\"say \"\"hi\"\"\"", "say \"hi\"");
	inserts<std::string>("'a\\\\b\\nc'", "a\\b\nc");
	inserts<std::string>("''", "");
	inserts<std::string>("'a;b -- c'", "a;b -- c");
}

void test_syntax_errors() {
	rejects("FROB x;", 0, "unknown command 'FROB'");
	rejects("DELETE t", 7, "expected FROM");
	rejects("UPDATE t a = 1", 9, "expected SET");
	rejects("UPDATE t SET a > 1", 15, "expected '='");
	rejects("DROP users", 5, "expected DATABASE or TABLE");
	rejects("DROP TABLE", 10, "expected a table name");
	rejects("DROP TABLE a, b", 12, "the end of the command");
	rejects("SELECT a AS FROM t", 12, "reserved word");
	rejects("SELECT * FROM t AS", 18, "a name after AS");
	rejects("SELECT * AS x FROM t", 9, "expected FROM");
	rejects("CREATE TABLE t (a INT PRIMARY)", 29, "expected KEY");
	rejects("CREATE TABLE t (a INT NOT b)", 26, "expected NULL");
	rejects("SELECT FROM t", 7, "expected a value or a column, but found 'FROM'");
	rejects("SELECT a", 8, "expected FROM, but the command ended");
	rejects("SELECT * t", 9, "expected FROM");
	rejects("SELECT a, FROM t", 10, "expected a value");
	rejects("SELECT * FROM t WHERE", 21, "the command ended");
	rejects("SELECT * FROM t ORDER a", 22, "expected BY");
	rejects("SELECT * FROM t WHERE (a=1", 26, "expected ')'");
	rejects("SELECT * FROM t WHERE a<b<c", 25, "AND");
	rejects("SELECT * FROM t extra", 16, "expected the end of the command");
	rejects("SHOW users", 5, "TABLES or DATABASES");
	rejects("CREATE users", 7, "DATABASE or TABLE");
	rejects("CREATE TABLE t()", 15, "a column name, but found ')'");
	rejects("CREATE TABLE select(a INT)", 13, "reserved word");
	rejects("CREATE TABLE t(a STRING)", 17, "a type (INT");
	rejects("CREATE TABLE 'x'(a INT)", 13, "found ''x''");
	rejects("INSERT t VALUES(1)", 7, "expected INTO");
	rejects("INSERT INTO t VALUES()", 21, "a value");
	rejects("EXIT now", 5, "the end of the command");
}

void test_bad_tokens() {
	rejects("SELECT 1.2.3 FROM t", 7, "'1.2.3' is not a valid number");
	rejects("USE 1db", 4, "'1db' is not a valid number or name");
	rejects("SELECT 'abc FROM t;", 7, "no closing quote");
	rejects("SELECT @ FROM t", 7, "unexpected character '@'");
	rejects("INSERT INTO t VALUES(9223372036854775808)", 21, "out of range");
	rejects("INSERT INTO t VALUES(1e999)", 21, "out of range");
}

void test_verification() {
	rejects("CREATE TABLE t(id INT, ID TEXT)", 23, "listed twice");
	rejects("INSERT INTO t(a, a) VALUES(1, 2)", 17, "listed twice");
	rejects("INSERT INTO t(a, b) VALUES(1)", 26, "1 value(s), but 2");
	rejects("INSERT INTO t VALUES(1, 2), (3)", 28, "1 value(s), but 2");
	rejects("INSERT INTO t VALUES(bob)", 21, "'bob' is a name");
	rejects("DELETE FROM t WHERE 'x' + 1 = 2", 20, "arithmetic needs numbers");
	rejects("UPDATE t SET a = 1, A = 2", 20, "listed twice");
	rejects("UPDATE t SET a = 'x' + 1", 17, "arithmetic needs numbers");
	rejects("CREATE TABLE t (a INT PRIMARY KEY, b INT PRIMARY KEY)", 35, "only one PRIMARY KEY");
	rejects("SELECT a + 'x' FROM t", 11, "arithmetic needs numbers");
	rejects("SELECT * FROM t WHERE -true = a", 23, "arithmetic needs numbers");
}

void test_recovery_and_limits() {
	accepts("USE a; SELEC 1; USE b;", "USE a\nerror@7: unknown command 'SELEC', type HELP to see the commands\nUSE b");

	const std::string prefix = "SELECT * FROM t WHERE ";
	rejects(prefix + repeat("(", 100000), prefix.size() + 200, "nested too deeply");
	rejects(prefix + repeat("NOT ", 100000) + "a", prefix.size() + 199 * 4, "nested too deeply");
	rejects(prefix + repeat("- ", 100000) + "a", prefix.size() + 199 * 2, "nested too deeply");
	rejects(prefix + "a" + repeat("+a", 100000), prefix.size() + 1 + 999 * 2, "too long");
	expect_equal(where(repeat("(", 150) + "a" + repeat(")", 150)), "a", "150 parentheses are fine");

	expect_equal(format_error("USE a;\n\tSHOW x;", {"oops", 13}),
	             "error at line 2, column 7: oops\n  \tSHOW x;\n  \t     ^", "error with position");
	expect_equal(format_error("'é' @", {"oops", 5}), "error at line 1, column 5: oops\n  'é' @\n      ^", "UTF-8 column");
}

} // namespace

int main() {
	test_commands();
	test_precedence();
	test_data();
	test_syntax_errors();
	test_bad_tokens();
	test_verification();
	test_recovery_and_limits();
	return summary();
}
