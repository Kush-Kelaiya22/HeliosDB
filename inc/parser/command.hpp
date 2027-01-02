/**
 * @file    command.hpp
 * @brief   The commands that the parser produces and the executor will run.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace helios{
    enum DataType{Int, Float, Decimal, Datetime, Bool, Text, Blob};
    struct Null{};

    // input data converted from its token.
    struct Literal{
        std::variant<Null, std::int64_t, bool, double, std::string> value;
        std::string text;
    };

    struct ColumnRef{
        std::string table;
        std::string column;
    };

    enum class UnaryOp { Negate, Not, IsNull, IsNotNull };
    enum class BinaryOp { Add, Subtract, Multiply, Divide, Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual, And, Or };
    struct Expr;
    using ExprPtr = std::unique_ptr<Expr>;

    struct Unary {
	    UnaryOp op;
	    ExprPtr operand;
    };

    struct Binary{
        BinaryOp op;
        ExprPtr left;
        ExprPtr right;
    };

    struct Expr{
        std::variant<Literal, ColumnRef, Unary, Binary> node;
        std::size_t offset;
        std::size_t height;
    };

    struct ColumnDef{
        std::string name;
        DataType type;
        std::size_t offset;
        bool primary_key = false;
        bool unique = false;
        bool not_null = false;
    };

    struct InsertColumn{
        std::string name;
        std::size_t offset;
    };

    struct InsertRow{
        std::vector<ExprPtr> values;
        std::size_t offset;
    };

    struct OrderKey{
        ColumnRef column;
        bool descending;
    };

    struct Exit{};
    struct Help{};
    struct UseDatabase{std::string database;};
    struct ShowDatabases{};
    struct ShowTables{};
    struct DescribeTable{ std::string table; };
    struct CreateDatabase{ std::string database; };
    struct CreateTable{
        std::string table;
        std::vector<ColumnDef> columns;
    };
    struct Insert {
        std::string table;
        std::vector<InsertColumn> columns;  ///< Empty if the command names none.
        std::vector<InsertRow> rows;
    };
    struct Delete {
	    std::string table;
	    ExprPtr where;                      ///< Null if there is no WHERE.
    };
    struct Assignment {
        std::string name;
        ExprPtr value;
        std::size_t offset;
    };
    struct Update {
        std::string table;
        std::vector<Assignment> assignments;
        ExprPtr where;                      ///< Null if there is no WHERE.
    };
    struct DropDatabase { std::string database; };
    struct DropTable { std::string table; };
    struct SelectItem {
        ExprPtr expr;
        std::string alias;                  ///< Empty if there is no AS.
    };
    struct TableRef {
        std::string table;
        std::string alias;                  ///< Empty if there is no AS.
    };
    struct Select {
        std::vector<SelectItem> projection; ///< Empty means SELECT *.
        TableRef from;
        ExprPtr where;                      ///< Null if there is no WHERE.
        std::vector<OrderKey> order_by;
    };

    using Command = std::variant<Exit, Help, UseDatabase, ShowDatabases, ShowTables, DescribeTable, CreateDatabase, CreateTable, Insert, Select, Delete, Update, DropTable, DropDatabase>;

}; // namespace helios