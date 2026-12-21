/**
 * @file ErrorReporter.hpp
 * @brief Printing of static errors (found before the program runs), shared by Parser and Resolver.
 */
#pragma once

#include "lexer/Token.hpp"

#include <string>

/**
 * @brief Prints an error found at @p token to stderr, in the book's format.
 *
 * `[line N] Error at 'lexeme': message`, or `[line N] Error at end: message`
 * when the token is EOF.
 *
 * @param token   Where the error is.
 * @param message What went wrong, e.g. `Expect expression.`
 */
void reportError(const Token &token, const std::string &message);
