/**
 * @file    tokenizer.hpp
 * @brief   Splits SQL text into classified, zero-copy tokens.
 * @author  Rushin-Mod
 * @date    2026-12-29
 * @version 0.1.0
 */

 #pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace helios{
    enum class TokenType{
        CommandWord,
        Query,
        Filter,
        Sort,
        Data,
        Identity,
        Operator,
        Punctuation,
        Error
    };
    enum class TokenDesc{
        Identifier,
        
        //Commands
        Exit, Help,

        //Queries
        Use, Create, Select, Database, Databases, Table, Tables, From, Insert, Into, Values, Show, Desc, Delete, Update, Set, Drop, Primary, Key, Unique, As,

        // Filters
        Where, And, Or, Not, Is,

        // Sorting
        Order, By, Asc,

        // Data type names
        TypeInt, TypeFloat, TypeDecimal, TypeDatetime, TypeBool, TypeText, TypeBlob,

        // Data values
        Integer, Real, String, True, False, Null,

        // Operators
        Plus, Minus, Star, Slash, Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual, Bang,

        // Punctuation
        LeftParen, RightParen, Comma, Dot, Semicolon,

        // Errors
        UnterminatedString, MalformedNumber, UnknownCharacter
    };

    struct Token {
        std::string_view text;  ///< Slice of the input. Valid only while the input is alive.
        std::size_t offset;     ///< Byte offset of the token in the input.
        TokenType type;
        TokenDesc desc;
    };
    
    /**
     * @brief   Tokenizes a whole input, which may include several commands.
     *
     * Never fails: text that is not valid becomes a token of type Error, so the
     * caller can report it with its position. Whitespace and "--" comments are
     * dropped.
     */

    std::vector<Token> tokenize(std::string_view input);
    std::string_view to_string(TokenType type);
} //namespace helios