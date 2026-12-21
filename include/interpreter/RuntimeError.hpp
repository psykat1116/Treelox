/**
 * @file RuntimeError.hpp
 * @brief The exception thrown when a Lox program fails while running (book 7.3).
 */
#pragma once

#include "lexer/Token.hpp"

#include <stdexcept>
#include <string>

/**
 * @brief An error found while running, e.g. `-"hi"`, `1 + true` or an undefined variable.
 *
 * Carries the token where it happened so the error can say which line it is on.
 * Interpreter::interpret() catches it, prints it and sets the exit code to 70.
 */
struct RuntimeError : std::runtime_error
{
    /**
     * @brief Creates a runtime error.
     * @param where   The token where the error happened (an operator or a variable name).
     * @param message What went wrong, e.g. `Operand must be a number.`
     */
    RuntimeError(Token where, const std::string &message)
        : std::runtime_error(message), token(std::move(where)) {}

    Token token; ///< The token where the error happened.
};
