/**
 * @file Token.cpp
 * @brief Printing of tokens: type names and literal formatting.
 */
#include "lexer/Token.hpp"

#include <charconv>

std::string_view tokenTypeName(TokenType type)
{
    switch (type)
    {
    case TokenType::LEFT_PAREN:    return "LEFT_PAREN";
    case TokenType::RIGHT_PAREN:   return "RIGHT_PAREN";
    case TokenType::LEFT_BRACE:    return "LEFT_BRACE";
    case TokenType::RIGHT_BRACE:   return "RIGHT_BRACE";
    case TokenType::COMMA:         return "COMMA";
    case TokenType::DOT:           return "DOT";
    case TokenType::MINUS:         return "MINUS";
    case TokenType::PLUS:          return "PLUS";
    case TokenType::SEMICOLON:     return "SEMICOLON";
    case TokenType::SLASH:         return "SLASH";
    case TokenType::STAR:          return "STAR";
    case TokenType::BANG:          return "BANG";
    case TokenType::BANG_EQUAL:    return "BANG_EQUAL";
    case TokenType::EQUAL:         return "EQUAL";
    case TokenType::EQUAL_EQUAL:   return "EQUAL_EQUAL";
    case TokenType::GREATER:       return "GREATER";
    case TokenType::GREATER_EQUAL: return "GREATER_EQUAL";
    case TokenType::LESS:          return "LESS";
    case TokenType::LESS_EQUAL:    return "LESS_EQUAL";
    case TokenType::IDENTIFIER:    return "IDENTIFIER";
    case TokenType::STRING:        return "STRING";
    case TokenType::NUMBER:        return "NUMBER";
    case TokenType::AND:           return "AND";
    case TokenType::CLASS:         return "CLASS";
    case TokenType::ELSE:          return "ELSE";
    case TokenType::FALSE:         return "FALSE";
    case TokenType::FOR:           return "FOR";
    case TokenType::FUN:           return "FUN";
    case TokenType::IF:            return "IF";
    case TokenType::NIL:           return "NIL";
    case TokenType::OR:            return "OR";
    case TokenType::PRINT:         return "PRINT";
    case TokenType::RETURN:        return "RETURN";
    case TokenType::SUPER:         return "SUPER";
    case TokenType::THIS:          return "THIS";
    case TokenType::TRUE:          return "TRUE";
    case TokenType::VAR:           return "VAR";
    case TokenType::WHILE:         return "WHILE";
    case TokenType::END_OF_FILE:   return "EOF";
    }
    return "UNKNOWN";
}

std::string formatNumber(double value)
{
    char buffer[64];
    auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed);
    std::string text(buffer, end);
    if (text.find('.') == std::string::npos)
        text += ".0";
    return text;
}

/**
 * @brief Formats a literal value for printing.
 * @param literal The literal to format.
 * @return The string itself, the formatted number, or `null` if there is no value.
 */
static std::string formatLiteral(const Literal &literal)
{
    if (const auto *text = std::get_if<std::string>(&literal))
        return *text;
    if (const auto *number = std::get_if<double>(&literal))
        return formatNumber(*number);
    return "null";
}

std::string toString(const Token &token)
{
    return std::string(tokenTypeName(token.type)) + " " + token.lexeme + " " + formatLiteral(token.literal);
}
