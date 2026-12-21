/**
 * @file Scanner.hpp
 * @brief The Scanner (lexer), which turns Lox source text into tokens.
 */
#pragma once

#include "lexer/Token.hpp"

#include <string>
#include <vector>

/**
 * @brief Turns source text into a list of tokens (Crafting Interpreters, chapter 4).
 *
 * The scanner walks the source with two indexes:
 *
 * #start_: first character of the token being scanned.
 *
 * #current_: next character to read.
 *
 * So the token being scanned is always `source_[start_, current_)`.
 *
 * Usage: construct it with the source text, call scanTokens(), then check
 * hadError().
 */
class Scanner
{
public:
    /**
     * @brief Creates a scanner over the given source.
     * @param source Full Lox source text.
     */
    explicit Scanner(std::string source);

    /**
     * @brief Scans the whole source into tokens.
     *
     * Scanning does not stop at errors: each lexical error is printed to
     * stderr as `[line N] Error: <message>` and the scanner moves on.
     *
     * @return All valid tokens in order, always ending with an EOF token.
     */
    std::vector<Token> scanTokens();

    /**
     * @brief Tells whether any lexical error was reported.
     * @return `true` if scanTokens() reported at least one error.
     */
    bool hadError() const { return hadError_; }

private:
    /// @name Scanning
    /// @{

    /** @brief Scans one token starting at #start_ (may also skip whitespace or a comment). */
    void scanToken();

    /**
     * @brief Scans a string literal and adds a STRING token.
     * @pre The opening `"` has already been consumed.
     *
     * Strings may span lines. Reports `Unterminated string.` if the input
     * ends before the closing `"`.
     */
    void scanString();

    /**
     * @brief Scans a number literal and adds a NUMBER token.
     * @pre The first digit has already been consumed.
     *
     * A `.` is part of the number only if a digit follows it, so `123.`
     * scans as NUMBER then DOT.
     */
    void scanNumber();

    /**
     * @brief Scans an identifier or keyword and adds its token.
     * @pre The first character (a letter or `_`) has already been consumed.
     *
     * An identifier is a letter or `_` followed by any letters, digits or `_`.
     * If the whole word is a reserved word (`and`, `class`, ..., `while`), the
     * token gets that keyword's type; otherwise it is an IDENTIFIER.
     */
    void scanIdentifier();

    /**
     * @brief Skips a `//` comment up to, but not including, the newline.
     * @pre The `//` has already been consumed.
     *
     * The newline is left for scanToken() so the line count stays correct.
     */
    void skipLineComment();

    /// @}

    /// @name Reading characters
    /// @{

    /** @brief Tells whether all input has been consumed. */
    bool isAtEnd() const;

    /**
     * @brief Consumes the next character.
     * @pre !isAtEnd()
     * @return The consumed character.
     */
    char advance();

    /**
     * @brief Consumes the next character only if it is @p expected.
     * @param expected The character to look for.
     * @return `true` if it matched and was consumed.
     */
    bool match(char expected);

    /**
     * @brief Looks at the next character without consuming it.
     * @return The next character, or `'\0'` at end of input.
     */
    char peek() const;

    /**
     * @brief Looks one character past peek() without consuming anything.
     * @return That character, or `'\0'` if it is past the end of input.
     */
    char peekNext() const;

    /// @}

    /// @name Producing output
    /// @{

    /**
     * @brief Adds a token whose lexeme is `source_[start_, current_)`.
     * @param type    The token type.
     * @param literal The literal value; empty for non-literal tokens.
     */
    void addToken(TokenType type, Literal literal = {});

    /**
     * @brief Reports a lexical error on the current line and sets #hadError_.
     * @param message Error text, e.g. `Unexpected character: $`.
     */
    void error(const std::string &message);

    /// @}

    std::string source_;        ///< The full source text.
    std::vector<Token> tokens_; ///< Tokens scanned so far.
    
    std::size_t start_ = 0;     ///< Index of the first character of the current token.
    std::size_t current_ = 0;   ///< Index of the next character to read.

    int line_ = 1;              ///< Current 1-based line number.
    bool hadError_ = false;     ///< Set once any lexical error is reported.
};
