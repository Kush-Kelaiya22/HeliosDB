/**
 * @file    parser.cpp
 * @brief   Recursive descent parser: tokens to commands.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#include <parser/parser.hpp>

#include <algorithm>
#include <charconv>
#include <span>
#include <system_error>
#include <utility>

#include <token/tokenizer.hpp>

namespace helios {
namespace {

// Limits that keep hostile input from overflowing the stack.
constexpr std::size_t max_nesting = 200;
constexpr std::size_t max_height = 1000;

/** Internal. Unwinds to parse(), which turns it into a Diagnostic. */
struct ParseError {
	Diagnostic diagnostic;
};

[[noreturn]] void fail(std::string message, std::size_t offset) {
	throw ParseError{{std::move(message), offset}};
}

/** Token text that is safe to print inside a message. */
std::string quote(std::string_view text) {
	constexpr std::size_t limit = 40;
	std::string out = "'";
	for (char c : text.substr(0, limit)) out += static_cast<unsigned char>(c) < 0x20 || c == 0x7f ? '?' : c;
	if (text.size() > limit) out += "...";
	return out + "'";
}

std::string describe_error(const Token& token) {
	switch (token.desc) {
	case TokenDesc::UnterminatedString: return "this string has no closing quote";
	case TokenDesc::MalformedNumber: return quote(token.text) + " is not a valid number or name";
	default: return "unexpected character " + quote(token.text);
	}
}

/** Removes the quotes and resolves the escapes of a string token. */
std::string decode_string(std::string_view text) {
	const char quote_char = text.front();
	text = text.substr(1, text.size() - 2);

	std::string out;
	out.reserve(text.size());
	for (std::size_t i = 0; i < text.size(); i++) {
		char c = text[i];
		if (c == quote_char) {
			i++; // Doubled quote: keep one.
		} else if (c == '\\') {
			c = text[++i];
			if (c == 'n') c = '\n';
			else if (c == 't') c = '\t';
			else if (c == 'r') c = '\r';
		}
		out += c;
	}
	return out;
}

Literal decode_number(const Token& token, bool negative) {
	std::string text = (negative ? "-" : "") + std::string(token.text);
	const char* end = text.data() + text.size();

	auto convert = [&](auto value) -> Literal {
		if (std::from_chars(text.data(), end, value).ec != std::errc{}) {
			fail("number " + quote(text) + " is out of range", token.offset);
		}
		return {value, text};
	};
	return token.desc == TokenDesc::Integer ? convert(std::int64_t{}) : convert(double{});
}

std::optional<BinaryOp> comparison(TokenDesc desc) {
	switch (desc) {
	case TokenDesc::Equal: return BinaryOp::Equal;
	case TokenDesc::NotEqual: return BinaryOp::NotEqual;
	case TokenDesc::Less: return BinaryOp::Less;
	case TokenDesc::LessEqual: return BinaryOp::LessEqual;
	case TokenDesc::Greater: return BinaryOp::Greater;
	case TokenDesc::GreaterEqual: return BinaryOp::GreaterEqual;
	default: return std::nullopt;
	}
}

std::optional<DataType> data_type(TokenDesc desc) {
	switch (desc) {
	case TokenDesc::TypeInt: return DataType::Int;
	case TokenDesc::TypeFloat: return DataType::Float;
	case TokenDesc::TypeDecimal: return DataType::Decimal;
	case TokenDesc::TypeDatetime: return DataType::Datetime;
	case TokenDesc::TypeBool: return DataType::Bool;
	case TokenDesc::TypeText: return DataType::Text;
	case TokenDesc::TypeBlob: return DataType::Blob;
	default: return std::nullopt;
	}
}

/** Keywords that are also allowed as names, because nothing is ambiguous. */
bool usable_as_name(TokenDesc desc) {
	switch (desc) {
	case TokenDesc::Identifier:
	case TokenDesc::Exit:
	case TokenDesc::Help:
	case TokenDesc::Use:
	case TokenDesc::Show:
	case TokenDesc::Database:
	case TokenDesc::Databases:
	case TokenDesc::Key:
	case TokenDesc::Tables: return true;
	default: return data_type(desc).has_value();
	}
}

/** Parses the tokens of a single command, without its semicolon. */
class CommandParser {
public:
	/** @param end Offset just past the command, for "unexpected end" errors. */
	CommandParser(std::span<const Token> tokens, std::size_t end) : tokens_(tokens), end_(end) {}

	Command run() {
		Command command = parse_command();
		if (peek()) unexpected("the end of the command");
		return command;
	}

private:
	// --- Token helpers ---

	const Token* peek() const { return pos_ < tokens_.size() ? &tokens_[pos_] : nullptr; }
	bool next_is(TokenDesc desc) const { return peek() && peek()->desc == desc; }
	std::size_t offset() const { return peek() ? peek()->offset : end_; }

	bool accept(TokenDesc desc) {
		if (!next_is(desc)) return false;
		pos_++;
		return true;
	}

	void expect(TokenDesc desc, const std::string& what) {
		if (!accept(desc)) unexpected(what);
	}

	[[noreturn]] void unexpected(const std::string& expected) const {
		std::string found = peek() ? quote(peek()->text) : "the command ended";
		fail("expected " + expected + ", but " + (peek() ? "found " : "") + found, offset());
	}

	std::string name(const std::string& what) {
		const Token* token = peek();
		if (!token) unexpected(what);
		if (!usable_as_name(token->desc)) {
			const bool is_keyword = (token->text.front() | 0x20) >= 'a'; // Starts with a letter.
			if (is_keyword) {
				fail("expected " + what + ", but " + quote(token->text) + " is a reserved word", token->offset);
			}
			unexpected(what);
		}
		pos_++;
		return std::string(token->text);
	}

	/** Parses "item, item, ..." by calling the given function for each item. */
	template <typename Item>
	void comma_list(Item item) {
		do item();
		while (accept(TokenDesc::Comma));
	}

	// --- Commands ---

	Command parse_command() {
		const Token* first = peek();
		pos_++;
		switch (first->desc) {
		case TokenDesc::Exit: return Exit{};
		case TokenDesc::Help: return Help{};
		case TokenDesc::Use: return UseDatabase{name("a database name")};
		case TokenDesc::Desc: return DescribeTable{name("a table name")};
		case TokenDesc::Show:
			if (accept(TokenDesc::Tables)) return ShowTables{};
			if (accept(TokenDesc::Databases)) return ShowDatabases{};
			unexpected("TABLES or DATABASES");
		case TokenDesc::Create:
			if (accept(TokenDesc::Database)) return CreateDatabase{name("a database name")};
			if (accept(TokenDesc::Table)) return create_table();
			unexpected("DATABASE or TABLE");
		case TokenDesc::Insert: return insert();
		case TokenDesc::Delete: return delete_rows();
		case TokenDesc::Update: return update();
		case TokenDesc::Drop:
			if (accept(TokenDesc::Database)) return DropDatabase{name("a database name")};
			if (accept(TokenDesc::Table)) return DropTable{name("a table name")};
			unexpected("DATABASE or TABLE");
		case TokenDesc::Select: return select();
		default: fail("unknown command " + quote(first->text) + ", type HELP to see the commands", first->offset);
		}
	}

		CreateTable create_table() {
		CreateTable command{name("a table name"), {}};
		expect(TokenDesc::LeftParen, "'(' and the columns");
		comma_list([&] {
			std::size_t at = offset();
			std::string column = name("a column name");
			std::optional<DataType> type = peek() ? data_type(peek()->desc) : std::nullopt;
			if (!type) unexpected("a type (INT, FLOAT, DECIMAL, DATETIME, BOOL, TEXT or BLOB)");
			pos_++;
			command.columns.push_back({std::move(column), *type, at});
			constraints(command.columns.back());
		});
		expect(TokenDesc::RightParen, "',' or ')'");
		return command;
	}

		/** Reads any number of constraints after a column's type, in any order. */
	void constraints(ColumnDef& column) {
		while (true) {
			if (accept(TokenDesc::Primary)) {
				expect(TokenDesc::Key, "KEY");
				column.primary_key = true;
				column.unique = true;
				column.not_null = true;
			} else if (accept(TokenDesc::Unique)) {
				column.unique = true;
			} else if (accept(TokenDesc::Not)) {
				expect(TokenDesc::Null, "NULL");
				column.not_null = true;
			} else {
				return;
			}
		}
	}

	Insert insert() {
		expect(TokenDesc::Into, "INTO");
		Insert command{name("a table name"), {}, {}};
		if (accept(TokenDesc::LeftParen)) {
			comma_list([&] {
				std::size_t at = offset();
				command.columns.push_back({name("a column name"), at});
			});
			expect(TokenDesc::RightParen, "',' or ')'");
		}
		expect(TokenDesc::Values, "VALUES");
		comma_list([&] {
			InsertRow row{{}, offset()};
			expect(TokenDesc::LeftParen, "'(' and the values");
			comma_list([&] { row.values.push_back(expression()); });
			expect(TokenDesc::RightParen, "',' or ')'");
			command.rows.push_back(std::move(row));
		});

		return command;
	}

	Delete delete_rows() {
		expect(TokenDesc::From, "FROM");
		Delete command{name("a table name"), nullptr};
		if (accept(TokenDesc::Where)) command.where = expression();
		return command;
	}

	Update update() {
		Update command{name("a table name"), {}, nullptr};
		expect(TokenDesc::Set, "SET");
		comma_list([&] {
			std::size_t at = offset();
			std::string column = name("a column name");
			expect(TokenDesc::Equal, "'='");
			command.assignments.push_back({std::move(column), expression(), at});
		});
		if (accept(TokenDesc::Where)) command.where = expression();
		return command;
	}

	/** Reads "AS name". Returns an empty text if there is no AS. */
	std::string alias() {
		if (!accept(TokenDesc::As)) return "";
		return name("a name after AS");
	}

	Select select() {
		Select command{};
		if (!accept(TokenDesc::Star)) {
			comma_list([&] { command.projection.push_back({expression(), alias()}); });
		}
		expect(TokenDesc::From, "FROM");
			command.from = {name("a table name"), alias()};
		if (accept(TokenDesc::Where)) command.where = expression();
		if (accept(TokenDesc::Order)) {
			expect(TokenDesc::By, "BY");
			comma_list([&] {
				ColumnRef column = column_ref();
				bool descending = accept(TokenDesc::Desc);
				if (!descending) accept(TokenDesc::Asc);
				command.order_by.push_back({std::move(column), descending});
			});
		}
		return command;
	}

	// --- Expressions, from the loosest binding operator to the tightest ---

	ExprPtr expression() {
		if (++nesting_ > max_nesting) fail("expression is nested too deeply", offset());
		ExprPtr left = conjunction();
		while (next_is(TokenDesc::Or)) left = binary(BinaryOp::Or, std::move(left), &CommandParser::conjunction);
		nesting_--;
		return left;
	}

	ExprPtr conjunction() {
		ExprPtr left = negation();
		while (next_is(TokenDesc::And)) left = binary(BinaryOp::And, std::move(left), &CommandParser::negation);
		return left;
	}

	ExprPtr negation() {
		if (next_is(TokenDesc::Not)) return prefix(UnaryOp::Not, &CommandParser::negation);
		return predicate();
	}

	ExprPtr predicate() {
		ExprPtr left = sum();
		if (next_is(TokenDesc::Is)) {
			std::size_t at = offset();
			pos_++;
			UnaryOp op = accept(TokenDesc::Not) ? UnaryOp::IsNotNull : UnaryOp::IsNull;
			expect(TokenDesc::Null, op == UnaryOp::IsNull ? "NULL or NOT NULL" : "NULL");
			return unary(op, std::move(left), at);
		}
		if (auto op = peek() ? comparison(peek()->desc) : std::nullopt) {
			left = binary(*op, std::move(left), &CommandParser::sum);
			if (peek() && comparison(peek()->desc)) {
				fail("comparisons can't be chained, join them with AND", offset());
			}
		}
		return left;
	}

	ExprPtr sum() {
		ExprPtr left = product();
		while (next_is(TokenDesc::Plus) || next_is(TokenDesc::Minus)) {
			BinaryOp op = next_is(TokenDesc::Plus) ? BinaryOp::Add : BinaryOp::Subtract;
			left = binary(op, std::move(left), &CommandParser::product);
		}
		return left;
	}

	ExprPtr product() {
		ExprPtr left = factor();
		while (next_is(TokenDesc::Star) || next_is(TokenDesc::Slash)) {
			BinaryOp op = next_is(TokenDesc::Star) ? BinaryOp::Multiply : BinaryOp::Divide;
			left = binary(op, std::move(left), &CommandParser::factor);
		}
		return left;
	}

	ExprPtr factor() {
		if (next_is(TokenDesc::Bang)) return prefix(UnaryOp::Not, &CommandParser::factor);
		if (next_is(TokenDesc::Minus)) {
			// Fold the sign into a number, so the smallest INT is in range.
			const Token* number = pos_ + 1 < tokens_.size() ? &tokens_[pos_ + 1] : nullptr;
			if (number && (number->desc == TokenDesc::Integer || number->desc == TokenDesc::Real)) {
				std::size_t at = offset();
				pos_ += 2;
				return leaf(decode_number(*number, true), at);
			}
			return prefix(UnaryOp::Negate, &CommandParser::factor);
		}
		return primary();
	}

	ExprPtr primary() {
		const Token* token = peek();
		if (!token) unexpected("a value or a column");

		auto literal = [&](auto value) {
			pos_++;
			return leaf(Literal{std::move(value), std::string(token->text)}, token->offset);
		};
		switch (token->desc) {
		case TokenDesc::Integer:
		case TokenDesc::Real:
			pos_++;
			return leaf(decode_number(*token, false), token->offset);
		case TokenDesc::String: return literal(decode_string(token->text));
		case TokenDesc::True: return literal(true);
		case TokenDesc::False: return literal(false);
		case TokenDesc::Null: return literal(Null{});
		case TokenDesc::LeftParen: {
			pos_++;
			ExprPtr inner = expression();
			expect(TokenDesc::RightParen, "')'");
			return inner;
		}
		default:
			if (!usable_as_name(token->desc)) unexpected("a value or a column");
			return leaf(column_ref(), token->offset);
		}
	}

	ColumnRef column_ref() {
		std::string first = name("a column name");
		if (!accept(TokenDesc::Dot)) return {"", std::move(first)};
		return {std::move(first), name("a column name")};
	}

	// --- Tree building ---

	using Rule = ExprPtr (CommandParser::*)();

	template <typename Node>
	ExprPtr leaf(Node node, std::size_t at) {
		return std::make_unique<Expr>(Expr{std::move(node), at, 1});
	}

	ExprPtr unary(UnaryOp op, ExprPtr operand, std::size_t at) {
		std::size_t height = grow(operand->height, at);
		return std::make_unique<Expr>(Expr{Unary{op, std::move(operand)}, at, height});
	}

	/** Consumes a prefix operator, then its operand. */
	ExprPtr prefix(UnaryOp op, Rule operand_rule) {
		std::size_t at = offset();
		pos_++;
		if (++nesting_ > max_nesting) fail("expression is nested too deeply", at);
		ExprPtr operand = (this->*operand_rule)();
		nesting_--;
		return unary(op, std::move(operand), at);
	}

	/** Consumes a binary operator, then its right side. */
	ExprPtr binary(BinaryOp op, ExprPtr left, Rule right_rule) {
		std::size_t at = offset();
		pos_++;
		ExprPtr right = (this->*right_rule)();
		std::size_t height = grow(std::max(left->height, right->height), at);
		return std::make_unique<Expr>(Expr{Binary{op, std::move(left), std::move(right)}, at, height});
	}

	static std::size_t grow(std::size_t height, std::size_t at) {
		if (height >= max_height) fail("expression is too long", at);
		return height + 1;
	}

	std::span<const Token> tokens_;
	std::size_t end_;
	std::size_t pos_ = 0;
	std::size_t nesting_ = 0;
};

ParseResult parse_one(std::span<const Token> tokens, std::size_t end) {
	auto bad = std::find_if(tokens.begin(), tokens.end(), [](const Token& t) { return t.type == TokenType::Error; });
	if (bad != tokens.end()) return Diagnostic{describe_error(*bad), bad->offset};

	try {
		Command command = CommandParser(tokens, end).run();
		if (auto problem = verify(command)) return *std::move(problem);
		return command;
	} catch (ParseError& error) {
		return std::move(error.diagnostic);
	}
}

} // namespace

std::vector<ParseResult> parse(std::string_view input) {
	const std::vector<Token> tokens = tokenize(input);
	std::vector<ParseResult> results;

	auto start = tokens.begin();
	while (start != tokens.end()) {
		auto stop = std::find_if(start, tokens.end(), [](const Token& t) { return t.desc == TokenDesc::Semicolon; });
		if (start != stop) {
			const Token& last = *(stop - 1);
			results.push_back(parse_one({start, stop}, last.offset + last.text.size()));
		}
		start = stop == tokens.end() ? stop : stop + 1;
	}
	return results;
}

} // namespace helios
