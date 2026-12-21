/**
 * @file Token.hpp
 * @brief Token types and the Token struct produced by the Scanner.
 *
 * Output format used by the `tokenize` command (matches the book):
 * @code
 * <TOKEN_TYPE> <LEXEME> <LITERAL>
 * NUMBER 42 42.0
 * STRING "hi" hi
 * LEFT_PAREN ( null
 * @endcode
 */
#pragma once

#include <string>
#include <string_view>
#include <variant>

/**
 * @brief Every kind of token the scanner can produce.
 */
enum class TokenType
{
    // Single-character tokens
    LEFT_PAREN,  ///< `(`
    RIGHT_PAREN, ///< `)`
    LEFT_BRACE,  ///< `{`
    RIGHT_BRACE, ///< `}`
    COMMA,       ///< `,`
    DOT,         ///< `.`
    MINUS,       ///< `-`
    PLUS,        ///< `+`
    SEMICOLON,   ///< `;`
    SLASH,       ///< `/`
    STAR,        ///< `*`

    // One- or two-character tokens
    BANG,          ///< `!`
    BANG_EQUAL,    ///< `!=`
    EQUAL,         ///< `=`
    EQUAL_EQUAL,   ///< `==`
    GREATER,       ///< `>`
    GREATER_EQUAL, ///< `>=`
    LESS,          ///< `<`
    LESS_EQUAL,    ///< `<=`

    // Literals
    IDENTIFIER, ///< A name such as `foo` or `_hello`; no literal value
    STRING, ///< `"text"`; literal value is the text without quotes
    NUMBER, ///< `123` or `12.5`; literal value is a double

    // Keywords (reserved words; printed with the word as lexeme)
    AND, ///< `and`
    CLASS, ///< `class`
    ELSE, ///< `else`
    FALSE, ///< `false`
    FOR, ///< `for`
    FUN, ///< `fun`
    IF, ///< `if`
    NIL, ///< `nil`
    OR, ///< `or`
    PRINT, ///< `print`
    RETURN, ///< `return`
    SUPER, ///< `super`
    THIS, ///< `this`
    TRUE, ///< `true`
    VAR, ///< `var`
    WHILE, ///< `while`

    /// End of input. Printed as `EOF`; not named `EOF` because that is a macro in `<cstdio>`.
    END_OF_FILE,
};

/**
 * @brief The value carried by a literal token.
 *
 * `std::monostate`: no value (every non-literal token), printed as `null`.
 *
 * `std::string`: value of a STRING token.
 *
 * `double`: value of a NUMBER token.
 */
using Literal = std::variant<std::monostate, std::string, double>;

/**
 * @brief One token scanned from the source.
 */
struct Token
{
    TokenType type;     ///< What kind of token this is.
    std::string lexeme; ///< Exact source text, e.g. `"hi"` (with quotes) or `42.0000`.
    Literal literal;    ///< Parsed value, e.g. `hi` or `42.0`; empty for non-literals.
    int line;           ///< 1-based source line the token ends on.
};

/**
 * @brief Returns the printable name of a token type.
 * @param type The token type.
 * @return The name, e.g. `"LEFT_PAREN"`; `"EOF"` for TokenType::END_OF_FILE.
 */
std::string_view tokenTypeName(TokenType type);

/**
 * @brief Formats a number the way the book prints number literals.
 *
 * Uses the shortest decimal form that converts back to the same double, and
 * always includes a fractional part: `42` gives `42.0`, `42.5` gives `42.5`,
 * `2345.6789` gives `2345.6789`. Used by both `tokenize` and `parse` output.
 *
 * @param value The number to format.
 * @return The formatted number.
 */
std::string formatNumber(double value);

/**
 * @brief Formats a token as `<TYPE> <LEXEME> <LITERAL>`.
 *
 * Numbers always print with a fractional part (`42` becomes `42.0`), and
 * tokens without a literal print `null`.
 *
 * @param token The token to format.
 * @return The formatted line, without a trailing newline, e.g. `"NUMBER 42 42.0"`.
 */
std::string toString(const Token &token);
