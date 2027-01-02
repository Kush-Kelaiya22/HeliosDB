/**
 * @file    printer.cpp
 * @brief   Text output for commands and errors.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#include <parser/parser.hpp>

#include <algorithm>

namespace helios {
namespace {

std::string_view symbol(BinaryOp op) {
	switch (op) {
	case BinaryOp::Add: return "+";
	case BinaryOp::Subtract: return "-";
	case BinaryOp::Multiply: return "*";
	case BinaryOp::Divide: return "/";
	case BinaryOp::Equal: return "=";
	case BinaryOp::NotEqual: return "!=";
	case BinaryOp::Less: return "<";
	case BinaryOp::LessEqual: return "<=";
	case BinaryOp::Greater: return ">";
	case BinaryOp::GreaterEqual: return ">=";
	case BinaryOp::And: return "AND";
	case BinaryOp::Or: return "OR";
	}
	return "?";
}

std::string to_text(const ColumnRef& ref) {
	return ref.table.empty() ? ref.column : ref.table + "." + ref.column;
}

/** Joins the text of each item with ", ". */
template <typename Items, typename ToText>
std::string join(const Items& items, ToText to_text_fn) {
	std::string out;
	for (const auto& item : items) {
		if (!out.empty()) out += ", ";
		out += to_text_fn(item);
	}
	return out;
}

std::string join(const std::vector<ExprPtr>& exprs) {
	return join(exprs, [](const ExprPtr& e) { return to_string(*e); });
}

struct ExprPrinter {
	std::string operator()(const Literal& literal) const { return literal.text; }
	std::string operator()(const ColumnRef& ref) const { return to_text(ref); }

	std::string operator()(const Unary& unary) const {
		std::string operand = to_string(*unary.operand);
		switch (unary.op) {
		case UnaryOp::Negate: return "(- " + operand + ")";
		case UnaryOp::Not: return "(NOT " + operand + ")";
		case UnaryOp::IsNull: return "(" + operand + " IS NULL)";
		case UnaryOp::IsNotNull: return "(" + operand + " IS NOT NULL)";
		}
		return operand;
	}

	std::string operator()(const Binary& binary) const {
		return "(" + to_string(*binary.left) + " " + std::string(symbol(binary.op)) + " " + to_string(*binary.right) + ")";
	}
};

std::string to_text(const ColumnDef& column) {
	std::string out = column.name + " " + std::string(to_string(column.type));
	if (column.primary_key) return out + " PRIMARY KEY";
	if (column.unique) out += " UNIQUE";
	if (column.not_null) out += " NOT NULL";
	return out;
}

/** " AS name", or nothing if there is no alias. */
std::string as_text(const std::string& alias) { return alias.empty() ? "" : " AS " + alias; }

struct CommandPrinter {
	std::string operator()(const Exit&) const { return "EXIT"; }
	std::string operator()(const Help&) const { return "HELP"; }
	std::string operator()(const UseDatabase& c) const { return "USE " + c.database; }
	std::string operator()(const ShowDatabases&) const { return "SHOW DATABASES"; }
	std::string operator()(const ShowTables&) const { return "SHOW TABLES"; }
	std::string operator()(const DescribeTable& c) const { return "DESC " + c.table; }
	std::string operator()(const CreateDatabase& c) const { return "CREATE DATABASE " + c.database; }

	std::string operator()(const CreateTable& c) const {
		return "CREATE TABLE " + c.table + "\n  columns:  " + join(c.columns, [](const ColumnDef& d) { return to_text(d); });
	}

	std::string operator()(const Insert& c) const {
		std::string out = "INSERT INTO " + c.table;
		if (!c.columns.empty()) out += "\n  columns:  " + join(c.columns, [](const InsertColumn& i) { return i.name; });
		for (const InsertRow& row : c.rows) out += "\n  row:      " + join(row.values);
		return out;
	}

	std::string operator()(const Delete& c) const {
		std::string out = "DELETE FROM " + c.table;
		if (c.where) out += "\n  where:    " + to_string(*c.where);
		return out;
	}

	std::string operator()(const Update& c) const {
		std::string out = "UPDATE " + c.table;
		out += "\n  set:      " + join(c.assignments, [](const Assignment& a) { return a.name + " = " + to_string(*a.value); });
		if (c.where) out += "\n  where:    " + to_string(*c.where);
		return out;
	}

	std::string operator()(const DropDatabase& c) const { return "DROP DATABASE " + c.database; }
	std::string operator()(const DropTable& c) const { return "DROP TABLE " + c.table; }

	std::string operator()(const Select& c) const {
		std::string out = "SELECT FROM " + c.from.table + as_text(c.from.alias);
		out += "\n  columns:  " + (c.projection.empty() ? "*" : join(c.projection, [](const SelectItem& i) { return to_string(*i.expr) + as_text(i.alias); }));
		if (c.where) out += "\n  where:    " + to_string(*c.where);
		if (!c.order_by.empty()) {
			out += "\n  order by: " +
			       join(c.order_by, [](const OrderKey& k) { return to_text(k.column) + (k.descending ? " DESC" : " ASC"); });
		}
		return out;
	}
};

} // namespace

std::string_view to_string(DataType type) {
	switch (type) {
	case DataType::Int: return "INT";
	case DataType::Float: return "FLOAT";
	case DataType::Decimal: return "DECIMAL";
	case DataType::Datetime: return "DATETIME";
	case DataType::Bool: return "BOOL";
	case DataType::Text: return "TEXT";
	case DataType::Blob: return "BLOB";
	}
	return "?";
}

std::string to_string(const Expr& expr) { return std::visit(ExprPrinter{}, expr.node); }
std::string to_string(const Command& command) { return std::visit(CommandPrinter{}, command); }

std::string format_error(std::string_view input, const Diagnostic& error) {
	const std::string_view before = input.substr(0, error.offset);
	const std::size_t newline = before.rfind('\n');
	const std::size_t line_start = newline == std::string_view::npos ? 0 : newline + 1;
	const std::size_t line_number = 1 + static_cast<std::size_t>(std::count(before.begin(), before.end(), '\n'));

	std::string_view line = input.substr(line_start);
	line = line.substr(0, line.find_first_of("\r\n"));

	// Repeat tabs so the marker lines up, and count a UTF-8 character once.
	std::string padding;
	for (char c : before.substr(line_start)) {
		if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) padding += c == '\t' ? '\t' : ' ';
	}

	return "error at line " + std::to_string(line_number) + ", column " + std::to_string(padding.size() + 1) + ": " +
	       error.message + "\n  " + std::string(line) + "\n  " + padding + "^";
}

} // namespace helios
