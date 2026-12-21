/**
 * @file ErrorReporter.cpp
 * @brief Implementation of reportError(). See ErrorReporter.hpp.
 */
#include "common/ErrorReporter.hpp"

#include <iostream>

void reportError(const Token &token, const std::string &message)
{
    if (token.type == TokenType::END_OF_FILE)
        std::cerr << "[line " << token.line << "] Error at end: " << message << std::endl;
    else
        std::cerr << "[line " << token.line << "] Error at '" << token.lexeme << "': " << message << std::endl;
}
