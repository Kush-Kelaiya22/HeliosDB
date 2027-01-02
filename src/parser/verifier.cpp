/**
 * @file    verifier.cpp
 * @brief   Checks that need the whole command but not the stored tables.
 * 			Whether a table or column exists, and whether a value fits its column, can
 * 			only be checked once there is a catalog to ask.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

#include <parser/parser.hpp>

#include <algorithm>
#include <set>

namespace helios {
namespace {

std::string lowercase(std::string text) {
	std::transform(text.begin(), text.end(), text.begin(),
	               [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
	return text;
}

/** Column names are compared without case, like keywords. */
template <typename Column>
std::optional<Diagnostic> find_duplicate(const std::vector<Column>& columns) {
	std::set<std::string> seen;
	for (const Column& column : columns) {
		if (!seen.insert(lowercase(column.name)).second) {
			return Diagnostic{"column '" + column.name + "' is listed twice", column.offset};
		}
	}
	return std::nullopt;
}

bool is_arithmetic(BinaryOp op) {
	return op == BinaryOp::Add || op == BinaryOp::Subtract || op == BinaryOp::Multiply || op == BinaryOp::Divide;
}

/** Finds arithmetic on text or booleans, and columns where none are allowed. */
std::optional<Diagnostic> check(const Expr& expr, bool allow_columns) {
	auto check_number = [](const Expr& operand) -> std::optional<Diagnostic> {
		const auto* literal = std::get_if<Literal>(&operand.node);
		if (literal && (std::holds_alternative<std::string>(literal->value) || std::holds_alternative<bool>(literal->value))) {
			return Diagnostic{"arithmetic needs numbers, but this is " + literal->text, operand.offset};
		}
		return std::nullopt;
	};

	if (const auto* column = std::get_if<ColumnRef>(&expr.node)) {
		if (allow_columns) return std::nullopt;
		return Diagnostic{"'" + column->column + "' is a name, not a value. Put text in quotes", expr.offset};
	}
	if (const auto* unary = std::get_if<Unary>(&expr.node)) {
		if (unary->op == UnaryOp::Negate) {
			if (auto problem = check_number(*unary->operand)) return problem;
		}
		return check(*unary->operand, allow_columns);
	}
	if (const auto* binary = std::get_if<Binary>(&expr.node)) {
		for (const Expr* side : {binary->left.get(), binary->right.get()}) {
			if (is_arithmetic(binary->op)) {
				if (auto problem = check_number(*side)) return problem;
			}
			if (auto problem = check(*side, allow_columns)) return problem;
		}
	}
	return std::nullopt;
}

struct Verifier {
		std::optional<Diagnostic> operator()(const CreateTable& command) const {
		if (auto problem = find_duplicate(command.columns)) return problem;

		bool has_key = false;
		for (const ColumnDef& column : command.columns) {
			if (!column.primary_key) continue;
			if (has_key) return Diagnostic{"a table can have only one PRIMARY KEY", column.offset};
			has_key = true;
		}
		return std::nullopt;
	}

	std::optional<Diagnostic> operator()(const Insert& command) const {
		if (auto problem = find_duplicate(command.columns)) return problem;

		// Without a column list, at least all rows must have the same length.
		const std::size_t expected = command.columns.empty() ? command.rows.front().values.size() : command.columns.size();
		for (const InsertRow& row : command.rows) {
			if (row.values.size() != expected) {
				return Diagnostic{"this row has " + std::to_string(row.values.size()) + " value(s), but " +
				                      std::to_string(expected) + " were expected",
				                  row.offset};
			}
			for (const ExprPtr& value : row.values) {
				if (auto problem = check(*value, false)) return problem;
			}
		}
		return std::nullopt;
	}

	std::optional<Diagnostic> operator()(const Select& command) const {
		for (const SelectItem& item : command.projection) {
			if (auto problem = check(*item.expr, true)) return problem;
		}
		return command.where ? check(*command.where, true) : std::nullopt;
	}

	std::optional<Diagnostic> operator()(const Delete& command) const {
		return command.where ? check(*command.where, true) : std::nullopt;
	}

	std::optional<Diagnostic> operator()(const Update& command) const {
		if (auto problem = find_duplicate(command.assignments)) return problem;
		for (const Assignment& assignment : command.assignments) {
			if (auto problem = check(*assignment.value, true)) return problem;
		}
		return command.where ? check(*command.where, true) : std::nullopt;
	}

	template <typename Other>
	std::optional<Diagnostic> operator()(const Other&) const { return std::nullopt; }
};

} // namespace

std::optional<Diagnostic> verify(const Command& command) {
	return std::visit(Verifier{}, command);
}

} // namespace helios
