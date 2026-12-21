/**
 * @file Scanner.cpp
 * @brief Implementation of the Scanner. See Scanner.hpp for the documentation of each member.
 */
#include "lexer/Scanner.hpp"

#include <cctype>
#include <iostream>
#include <string_view>
#include <unordered_map>

/**
 * @brief Tells whether @p c is an ASCII digit `0`-`9`.
 *
 * Wraps std::isdigit, which is undefined for negative `char` values.
 */
static bool isDigit(char c)
{
    return std::isdigit(static_cast<unsigned char>(c));
}

/**
 * @brief Reserved words and their token types.
 *
 * Any identifier whose text appears here is scanned as that keyword
 * instead of as an IDENTIFIER.
 */
static const std::unordered_map<std::string_view, TokenType> keywords = {
    {"and", TokenType::AND},
    {"class", TokenType::CLASS},
    {"else", TokenType::ELSE},
    {"false", TokenType::FALSE},
    {"for", TokenType::FOR},
    {"fun", TokenType::FUN},
    {"if", TokenType::IF},
    {"nil", TokenType::NIL},
    {"or", TokenType::OR},
    {"print", TokenType::PRINT},
    {"return", TokenType::RETURN},
    {"super", TokenType::SUPER},
    {"this", TokenType::THIS},
    {"true", TokenType::TRUE},
    {"var", TokenType::VAR},
    {"while", TokenType::WHILE},
};

/**
 * @brief Tells whether @p c can start an identifier: an ASCII letter or `_`.
 */
static bool isAlpha(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

/**
 * @brief Tells whether @p c can continue an identifier: a letter, digit or `_`.
 */
static bool isAlphaNumeric(char c)
{
    return isAlpha(c) || isDigit(c);
}

Scanner::Scanner(std::string source) : source_(std::move(source)) {}

std::vector<Token> Scanner::scanTokens()
{
    while (!isAtEnd())
    {
        start_ = current_;
        scanToken();
    }

    tokens_.push_back(Token{TokenType::END_OF_FILE, "", {}, line_});
    return tokens_;
}

void Scanner::scanToken()
{
    char c = advance();
    switch (c)
    {
    // Single-character tokens
    case '(':
        addToken(TokenType::LEFT_PAREN);
        break;
    case ')':
        addToken(TokenType::RIGHT_PAREN);
        break;
    case '{':
        addToken(TokenType::LEFT_BRACE);
        break;
    case '}':
        addToken(TokenType::RIGHT_BRACE);
        break;
    case ',':
        addToken(TokenType::COMMA);
        break;
    case '.':
        addToken(TokenType::DOT);
        break;
    case '-':
        addToken(TokenType::MINUS);
        break;
    case '+':
        addToken(TokenType::PLUS);
        break;
    case ';':
        addToken(TokenType::SEMICOLON);
        break;
    case '*':
        addToken(TokenType::STAR);
        break;

    // One- or two-character tokens
    case '!':
        addToken(match('=') ? TokenType::BANG_EQUAL : TokenType::BANG);
        break;
    case '=':
        addToken(match('=') ? TokenType::EQUAL_EQUAL : TokenType::EQUAL);
        break;
    case '<':
        addToken(match('=') ? TokenType::LESS_EQUAL : TokenType::LESS);
        break;
    case '>':
        addToken(match('=') ? TokenType::GREATER_EQUAL : TokenType::GREATER);
        break;

    // Slash or comment
    case '/':
        if (match('/'))
            skipLineComment();
        else
            addToken(TokenType::SLASH);
        break;

    // Whitespace
    case ' ':
    case '\t':
    case '\r':
        break;
    case '\n':
        line_++;
        break;

    // Literals
    case '"':
        scanString();
        break;

    default:
        if (isDigit(c))
            scanNumber();
        else if (isAlpha(c))
            scanIdentifier();
        else
            error(std::string("Unexpected character: ") + c);
        break;
    }
}

void Scanner::scanString()
{
    while (peek() != '"' && !isAtEnd())
    {
        if (peek() == '\n')
            line_++; // strings may span lines
        advance();
    }

    if (isAtEnd())
    {
        error("Unterminated string.");
        return;
    }

    advance(); // the closing '"'

    // The value is the lexeme without its surrounding quotes.
    std::string value = source_.substr(start_ + 1, current_ - start_ - 2);
    addToken(TokenType::STRING, value);
}

void Scanner::scanNumber()
{
    while (isDigit(peek()))
        advance();

    // A '.' belongs to the number only if a digit follows it: "123." is NUMBER then DOT.
    if (peek() == '.' && isDigit(peekNext()))
    {
        advance(); // the '.'
        while (isDigit(peek()))
            advance();
    }

    double value = std::stod(source_.substr(start_, current_ - start_));
    addToken(TokenType::NUMBER, value);
}

void Scanner::scanIdentifier()
{
    while (isAlphaNumeric(peek()))
        advance();

    // "Maximal munch": read the whole word first, then check whether it is reserved,
    // so that "orchid" is an identifier rather than OR followed by "chid".
    std::string_view text(source_.data() + start_, current_ - start_);
    auto keyword = keywords.find(text);
    addToken(keyword != keywords.end() ? keyword->second : TokenType::IDENTIFIER);
}

void Scanner::skipLineComment()
{
    while (peek() != '\n' && !isAtEnd())
        advance();
}

bool Scanner::isAtEnd() const
{
    return current_ >= source_.size();
}

char Scanner::advance()
{
    return source_[current_++];
}

bool Scanner::match(char expected)
{
    if (isAtEnd() || source_[current_] != expected)
        return false;
    current_++;
    return true;
}

char Scanner::peek() const
{
    return isAtEnd() ? '\0' : source_[current_];
}

char Scanner::peekNext() const
{
    return current_ + 1 >= source_.size() ? '\0' : source_[current_ + 1];
}

void Scanner::addToken(TokenType type, Literal literal)
{
    std::string lexeme = source_.substr(start_, current_ - start_);
    tokens_.push_back(Token{type, std::move(lexeme), std::move(literal), line_});
}

void Scanner::error(const std::string &message)
{
    std::cerr << "[line " << line_ << "] Error: " << message << std::endl;
    hadError_ = true;
}
