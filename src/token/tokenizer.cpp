/**
 * @file    tokenizer.cpp
 * @brief   Tokenizer implementation.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#include <token/tokenizer.hpp>
#include <algorithm>
#include <array>
#include <utility>

namespace helios {
namespace {
// ASCII-only checks. The <cctype> versions depend on the locale.
bool is_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool is_word(char c) { return is_alpha(c) || is_digit(c) || c == '_'; }
bool is_ascii(char c) { return static_cast<unsigned char>(c) < 0x80; }
char to_upper(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

struct Keyword {
	std::string_view name;
	TokenType type;
	TokenDesc desc;
};

constexpr std::array keywords{
	Keyword{"EXIT", TokenType::CommandWord, TokenDesc::Exit},
	Keyword{"HELP", TokenType::CommandWord, TokenDesc::Help},
	Keyword{"USE", TokenType::Query, TokenDesc::Use},
	Keyword{"CREATE", TokenType::Query, TokenDesc::Create},
	Keyword{"SELECT", TokenType::Query, TokenDesc::Select},
	Keyword{"DATABASE", TokenType::Query, TokenDesc::Database},
	Keyword{"DATABASES", TokenType::Query, TokenDesc::Databases},
	Keyword{"TABLE", TokenType::Query, TokenDesc::Table},
	Keyword{"TABLES", TokenType::Query, TokenDesc::Tables},
	Keyword{"FROM", TokenType::Query, TokenDesc::From},
	Keyword{"INSERT", TokenType::Query, TokenDesc::Insert},
	Keyword{"INTO", TokenType::Query, TokenDesc::Into},
	Keyword{"VALUES", TokenType::Query, TokenDesc::Values},
	Keyword{"SHOW", TokenType::Query, TokenDesc::Show},
	Keyword{"DESC", TokenType::Query, TokenDesc::Desc},
	Keyword{"WHERE", TokenType::Filter, TokenDesc::Where},
	Keyword{"AND", TokenType::Filter, TokenDesc::And},
	Keyword{"OR", TokenType::Filter, TokenDesc::Or},
	Keyword{"NOT", TokenType::Filter, TokenDesc::Not},
	Keyword{"IS", TokenType::Filter, TokenDesc::Is},
	Keyword{"ORDER", TokenType::Sort, TokenDesc::Order},
	Keyword{"BY", TokenType::Sort, TokenDesc::By},
	Keyword{"ASC", TokenType::Sort, TokenDesc::Asc},
	Keyword{"INT", TokenType::Data, TokenDesc::TypeInt},
	Keyword{"FLOAT", TokenType::Data, TokenDesc::TypeFloat},
	Keyword{"DECIMAL", TokenType::Data, TokenDesc::TypeDecimal},
	Keyword{"DATETIME", TokenType::Data, TokenDesc::TypeDatetime},
	Keyword{"BOOL", TokenType::Data, TokenDesc::TypeBool},
	Keyword{"TEXT", TokenType::Data, TokenDesc::TypeText},
	Keyword{"BLOB", TokenType::Data, TokenDesc::TypeBlob},
	Keyword{"TRUE", TokenType::Data, TokenDesc::True},
	Keyword{"FALSE", TokenType::Data, TokenDesc::False},
	Keyword{"NULL", TokenType::Data, TokenDesc::Null},
	Keyword{"DELETE", TokenType::Query, TokenDesc::Delete},
	Keyword{"UPDATE", TokenType::Query, TokenDesc::Update},
	Keyword{"SET", TokenType::Query, TokenDesc::Set},
	Keyword{"DROP", TokenType::Query, TokenDesc::Drop},
	Keyword{"PRIMARY", TokenType::Query, TokenDesc::Primary},
	Keyword{"KEY", TokenType::Query, TokenDesc::Key},
	Keyword{"UNIQUE", TokenType::Query, TokenDesc::Unique},
	Keyword{"AS", TokenType::Query, TokenDesc::As},
};

struct Kind {
	TokenType type;
	TokenDesc desc;
};

Kind classify_word(std::string_view word) {
	auto matches = [word](const Keyword& k) {
		return std::equal(word.begin(), word.end(), k.name.begin(), k.name.end(),[](char a, char b) { return to_upper(a) == b; });
	};
	auto it = std::find_if(keywords.begin(), keywords.end(), matches);
	if (it == keywords.end()) return {TokenType::Identity, TokenDesc::Identifier};
	return {it->type, it->desc};
}

/** Accepts 42, 4.2, .5, 5. and an exponent such as 1e9 or 1.5e-3. */
Kind classify_number(std::string_view text) {
	std::size_t i=0;
	auto skip_digits=[&] {
		std::size_t start = i;
		while (i < text.size() && is_digit(text[i])) i++;
		return i - start;
	};

	bool real = false;
	std::size_t digits = skip_digits();
	if (i < text.size() && text[i] == '.') {
		real = true;
		i++;
		digits += skip_digits();
	}
	bool valid = digits > 0;
	if (valid && i < text.size() && to_upper(text[i]) == 'E') {
		real = true;
		i++;
		if (i < text.size() && (text[i] == '+' || text[i] == '-')) i++;
		valid = skip_digits() > 0;
	}
	if (!valid || i != text.size()) return {TokenType::Error, TokenDesc::MalformedNumber};
	return {TokenType::Data, real ? TokenDesc::Real : TokenDesc::Integer};
}

class Tokenizer {
public:
	explicit Tokenizer(std::string_view input) : input_(input) {}

	std::vector<Token> run() {
		while (skip_blanks()) next();
		return std::move(tokens_);
	}

private:
	char at(std::size_t i) const {return i<input_.size()?input_[i]:'\0';}

	/** Skips whitespace and comments. Returns false at the end of the input. */
	bool skip_blanks(){
		while(pos_<input_.size()) {
			if(is_space(input_[pos_])) {
				pos_++;
			} else if(input_[pos_]=='-'&&at(pos_+1)=='-') {
				while (pos_<input_.size() && input_[pos_]!='\n') pos_++;
			} else {
				return true;
			}
		}
		return false;
	}

	void next() {
		char c = input_[pos_];
		if (c=='\'' || c=='"'){
			quoted(c);
		} else if (is_digit(c) || (c=='.' && is_digit(at(pos_+1)) && !follows_word())) {
			number();
		} else if (is_alpha(c) || c=='_') {
			word();
		} else {
			symbol(c);
		}
	}

	void push(std::size_t end, Kind kind) {
		tokens_.push_back({input_.substr(pos_, end - pos_), pos_, kind.type, kind.desc});
		pos_ = end;
	}

	/** True if the previous token is a name that touches this one, as in "t.5". */
	bool follows_word() const { return pos_ > 0 && is_word(input_[pos_ - 1]); }

	void quoted(char quote) {
		std::size_t i = pos_ + 1;
		while (i < input_.size()) {
			if (input_[i] == '\\' && i + 1 < input_.size()) {
				i += 2;
			} else if (input_[i] != quote) {
				i++;
			} else if (at(i + 1) == quote) {
				i += 2; // A doubled quote is an escaped quote.
			} else {
				push(i + 1, {TokenType::Data, TokenDesc::String});
				return;
			}
		}
		push(input_.size(), {TokenType::Error, TokenDesc::UnterminatedString});
	}

	void number() {
		// Take everything attached to the number, so "123abc" is one bad token
		// instead of a number followed by a name.
		std::size_t i = pos_;
		auto take_word = [&] {
			while (i<input_.size() && (is_word(input_[i]) || input_[i]=='.')) i++;
		};
		take_word();

		// The sign in "1e-5" belongs to the number, unlike the one in "1-5".
		bool signed_exponent = (at(i)=='+' || at(i)=='-') && is_digit(at(i+1)) && to_upper(input_[i-1])=='E' && classify_number(input_.substr(pos_, i-1-pos_)).type==TokenType::Data;
		if (signed_exponent) {
			i++;
			take_word();
		}
		push(i, classify_number(input_.substr(pos_, i - pos_)));
	}

	void word() {
		std::size_t end = pos_;
		while (end < input_.size() && is_word(input_[end])) end++;
		Kind kind = classify_word(input_.substr(pos_, end - pos_));

		// "DESC users" describes a table. Anywhere else DESC is a sort order.
		bool starts_command = tokens_.empty() || tokens_.back().desc == TokenDesc::Semicolon;
		if (kind.desc == TokenDesc::Desc && !starts_command) kind.type = TokenType::Sort;
		push(end, kind);
	}

	void symbol(char c) {
		char following = at(pos_ + 1);
		auto op = [this](std::size_t len, TokenDesc desc) { push(pos_ + len, {TokenType::Operator, desc}); };
		auto punc = [this](TokenDesc desc) { push(pos_ + 1, {TokenType::Punctuation, desc}); };

		switch (c) {
		case '+': return op(1, TokenDesc::Plus);
		case '-': return op(1, TokenDesc::Minus);
		case '*': return op(1, TokenDesc::Star);
		case '/': return op(1, TokenDesc::Slash);
		case '=': return op(following == '=' ? 2 : 1, TokenDesc::Equal);
		case '!': return following == '=' ? op(2, TokenDesc::NotEqual) : op(1, TokenDesc::Bang);
		case '<':
			if (following == '>') return op(2, TokenDesc::NotEqual);
			return following == '=' ? op(2, TokenDesc::LessEqual) : op(1, TokenDesc::Less);
		case '>': return following == '=' ? op(2, TokenDesc::GreaterEqual) : op(1, TokenDesc::Greater);
		case '(': return punc(TokenDesc::LeftParen);
		case ')': return punc(TokenDesc::RightParen);
		case ',': return punc(TokenDesc::Comma);
		case '.': return punc(TokenDesc::Dot);
		case ';': return punc(TokenDesc::Semicolon);
		default: break;
		}

		// Keep the bytes of a UTF-8 character together.
		std::size_t end = pos_ + 1;
		if (!is_ascii(c)) {
			while (end < input_.size() && !is_ascii(input_[end])) end++;
		}
		push(end, {TokenType::Error, TokenDesc::UnknownCharacter});
	}

	std::string_view input_;
	std::size_t pos_ = 0;
	std::vector<Token> tokens_;
};

} // namespace

std::vector<Token> tokenize(std::string_view input) {
	return Tokenizer(input).run();
}

std::string_view to_string(TokenType type) {
	switch (type) {
	case TokenType::CommandWord: return "command";
	case TokenType::Query: return "query";
	case TokenType::Filter: return "filter";
	case TokenType::Sort: return "sort";
	case TokenType::Data: return "data";
	case TokenType::Identity: return "identity";
	case TokenType::Operator: return "operator";
	case TokenType::Punctuation: return "punctuation";
	case TokenType::Error: return "error";
	}
	return "unknown";
}

} // namespace helios