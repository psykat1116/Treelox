/**
 * @file Parser.hpp
 * @brief The Parser, which turns tokens into a syntax tree (book chapters 6–13).
 */
#pragma once

#include "ast/Expr.hpp"
#include "ast/Stmt.hpp"
#include "lexer/Token.hpp"

#include <string>
#include <vector>
#include <stdexcept>
#include <initializer_list>

/**
 * @brief A recursive descent parser for Lox programs and expressions.
 *
 * Grammar. Each rule is one member function. Statements:
 *
 * `program -> declaration* EOF ;`
 *
 * `declaration -> classDecl | funDecl | varDecl | statement ;`
 *
 * `classDecl -> "class" IDENTIFIER ( "<" IDENTIFIER )? "{" function* "}" ;`
 *
 * `funDecl -> "fun" function ;`
 *
 * `function -> IDENTIFIER "(" parameters? ")" block ;`
 *
 * `parameters -> IDENTIFIER ( "," IDENTIFIER )* ;`
 *
 * `varDecl -> "var" IDENTIFIER ( "=" expression )? ";" ;`
 *
 * `statement -> exprStmt | forStmt | ifStmt | printStmt | returnStmt | whileStmt | block ;`
 *
 * `returnStmt -> "return" expression? ";" ;`
 *
 * `ifStmt -> "if" "(" expression ")" statement ( "else" statement )? ;`
 *
 * `whileStmt -> "while" "(" expression ")" statement ;`
 *
 * `forStmt -> "for" "(" ( varDecl | exprStmt | ";" ) expression? ";" expression? ")" statement ;`
 *
 * `block -> "{" declaration* "}" ;`
 *
 * `exprStmt -> expression ";" ;`
 *
 * `printStmt -> "print" expression ";" ;`
 *
 * Expressions, from lowest to highest precedence:
 *
 * `expression -> assignment ;`
 *
 * `assignment -> ( call "." )? IDENTIFIER "=" assignment | logic_or ;`
 *
 * `logic_or -> logic_and ( "or" logic_and )* ;`
 *
 * `logic_and -> equality ( "and" equality )* ;`
 *
 * `equality -> comparison ( ( "!=" | "==" ) comparison )* ;`
 *
 * `comparison -> term ( ( ">" | ">=" | "<" | "<=" ) term )* ;`
 *
 * `term -> factor ( ( "-" | "+" ) factor )* ;`
 *
 * `factor -> unary ( ( "/" | "*" ) unary )* ;`
 *
 * `unary -> ( "!" | "-" ) unary | call ;`
 *
 * `call -> primary ( "(" arguments? ")" | "." IDENTIFIER )* ;`
 *
 * `arguments -> expression ( "," expression )* ;`
 *
 * `primary -> "true" | "false" | "nil" | "this" | NUMBER | STRING | IDENTIFIER | "(" expression ")" | "super" "." IDENTIFIER ;`
 *
 * Usage: construct it with the scanner's tokens, call parseProgram() for a
 * whole program (the `run` command) or parse() for a single expression (the
 * `parse` and `evaluate` commands), then check hadError().
 *
 * See docs/parser.md for how the grammar maps onto this code.
 */
class Parser
{
public:
    /**
     * @brief Creates a parser over a token list.
     * @param tokens Tokens from the Scanner; must end with an EOF token.
     */
    explicit Parser(std::vector<Token> tokens);

    /**
     * @brief Parses one expression.
     *
     * On a syntax error, prints `[line N] Error at '<lexeme>': <message>`
     * (or `Error at end: ...`) to stderr and returns `nullptr`.
     *
     * @return The expression tree, or `nullptr` on a syntax error.
     */
    ExprPtr parse();

    /**
     * @brief Parses a whole program: statements until EOF.
     *
     * On a syntax error, reports it, skips ahead to the next statement
     * (see synchronize()) and keeps parsing, so every error is reported.
     *
     * @return The statements that parsed correctly; check hadError().
     */
    Program parseProgram();

    /**
     * @brief Tells whether a syntax error was reported.
     * @return `true` if parse() or parseProgram() reported an error.
     */
    bool hadError() const { 
        return hadError_; 
    }

private:
    /**
     * @brief Thrown to unwind out of the recursive calls when a syntax error is found.
     *
     * The error has already been printed when this is thrown; parse() catches it.
     */
    struct ParseError : std::runtime_error
    {
        using std::runtime_error::runtime_error;
    };

    /// @name Statement rules
    /// @{

    /**
     * @brief `declaration -> classDecl | funDecl | varDecl | statement ;`
     *
     * This is also where error recovery happens: on a syntax error it calls
     * synchronize() and returns `nullptr`.
     */
    StmtPtr declaration();

    /** @brief `varDecl -> "var" IDENTIFIER ( "=" expression )? ";" ;` (called after `var` is consumed) */
    StmtPtr varDeclaration();

    /**
     * @brief `function -> IDENTIFIER "(" parameters? ")" block ;` (called after `fun` is consumed)
     *
     * Reports `Can't have more than 255 parameters.` but keeps parsing.
     *
     * @param kind What is being declared, used in error messages: "function" or "method".
     * @return The declaration, not yet wrapped in a Stmt (methods are stored directly in a ClassStmt).
     */
    FunctionStmt function(const std::string &kind);

    /** @brief `classDecl -> "class" IDENTIFIER ( "<" IDENTIFIER )? "{" function* "}" ;` (called after `class` is consumed) */
    StmtPtr classDeclaration();

    /** @brief `statement -> exprStmt | forStmt | ifStmt | printStmt | returnStmt | whileStmt | block ;` */
    StmtPtr statement();

    /**
     * @brief `ifStmt -> "if" "(" expression ")" statement ( "else" statement )? ;`
     *
     * Called after `if` is consumed. An `else` belongs to the nearest `if`
     * (the "dangling else" rule).
     */
    StmtPtr ifStatement();

    /** @brief `whileStmt -> "while" "(" expression ")" statement ;` (called after `while` is consumed) */
    StmtPtr whileStatement();

    /**
     * @brief `forStmt -> "for" "(" ( varDecl | exprStmt | ";" ) expression? ";" expression? ")" statement ;`
     *
     * Called after `for` is consumed. Does not create a for node: it rewrites
     * the loop into an equivalent block and while loop ("desugaring").
     */
    StmtPtr forStatement();

    /**
     * @brief `block -> "{" declaration* "}" ;` (called after `{` is consumed)
     * @return The statements inside the braces.
     * @throws ParseError `Expect '}' after block.` if the input ends first.
     */
    std::vector<StmtPtr> block();

    /** @brief `printStmt -> "print" expression ";" ;` (called after `print` is consumed) */
    StmtPtr printStatement();

    /**
     * @brief `returnStmt -> "return" expression? ";" ;` (called after `return` is consumed)
     *
     * A `return` outside any function parses fine; the Resolver reports it.
     */
    StmtPtr returnStatement();

    /** @brief `exprStmt -> expression ";" ;` */
    StmtPtr expressionStatement();

    /// @}

    /// @name Expression rules (one function per rule, lowest precedence first)
    /// @{

    /** @brief `expression -> assignment ;` */
    ExprPtr expression();

    /**
     * @brief `assignment -> ( call "." )? IDENTIFIER "=" assignment | logic_or ;`
     *
     * Right-associative, so `a = b = 1` is `a = (b = 1)`. Reports
     * `Invalid assignment target.` for things like `1 = 2`.
     */
    ExprPtr assignment();

    /** @brief `logic_or -> logic_and ( "or" logic_and )* ;` */
    ExprPtr logicOr();

    /** @brief `logic_and -> equality ( "and" equality )* ;` */
    ExprPtr logicAnd();

    /** @brief `equality -> comparison ( ( "!=" | "==" ) comparison )* ;` */
    ExprPtr equality();

    /** @brief `comparison -> term ( ( ">" | ">=" | "<" | "<=" ) term )* ;` */
    ExprPtr comparison();

    /** @brief `term -> factor ( ( "-" | "+" ) factor )* ;` */
    ExprPtr term();

    /** @brief `factor -> unary ( ( "/" | "*" ) unary )* ;` */
    ExprPtr factor();

    /** @brief `unary -> ( "!" | "-" ) unary | call ;` */
    ExprPtr unary();

    /**
     * @brief `call -> primary ( "(" arguments? ")" | "." IDENTIFIER )* ;`
     *
     * The loop allows chained calls such as `makeAdder(1)(2)`.
     */
    ExprPtr call();

    /**
     * @brief Parses the arguments and `)` of a call whose `(` was just consumed.
     *
     * Reports `Can't have more than 255 arguments.` but keeps parsing.
     *
     * @param callee The expression being called.
     */
    ExprPtr finishCall(ExprPtr callee);

    /**
     * @brief `primary -> "true" | "false" | "nil" | "this" | NUMBER | STRING | IDENTIFIER | "(" expression ")" | "super" "." IDENTIFIER ;`
     * @throws ParseError if the current token cannot start an expression.
     */
    ExprPtr primary();

    /// @}

    /// @name Reading tokens
    /// @{

    /**
     * @brief Consumes the current token if it has any of the given types.
     * @param types The token types to accept.
     * @return `true` if a token was consumed; it is then available as previous().
     */
    bool match(std::initializer_list<TokenType> types);

    /**
     * @brief Tells whether the current token has the given type, without consuming it.
     * @param type The token type to test for.
     * @return `false` at EOF.
     */
    bool check(TokenType type) const;

    /**
     * @brief Consumes the current token (unless at EOF).
     * @return The token just consumed.
     */
    const Token &advance();

    /**
     * @brief Consumes a token that must be there, e.g. a closing `)`.
     * @param type    The required token type.
     * @param message Error message if the token is missing.
     * @return The consumed token.
     * @throws ParseError if the current token has a different type.
     */
    const Token &consume(TokenType type, const std::string &message);

    /** @brief Tells whether the current token is EOF. */
    bool isAtEnd() const;

    /** @brief Returns the current (not yet consumed) token. */
    const Token &peek() const;

    /** @brief Returns the most recently consumed token. */
    const Token &previous() const;

    /// @}

    /**
     * @brief Reports a syntax error at @p token and returns an exception to throw.
     * @param token   Where the error is.
     * @param message What went wrong, e.g. `Expect expression.`
     * @return A ParseError for the caller to `throw`.
     */
    ParseError error(const Token &token, const std::string &message);

    /**
     * @brief Error recovery: skips tokens until the start of the next statement.
     *
     * Stops after a `;`, or before a keyword that begins a statement (`print`,
     * `var`, `if`, ...). Called after a syntax error so parsing can continue.
     */
    void synchronize();

    std::vector<Token> tokens_; ///< The tokens being parsed; the last one is EOF.
    std::size_t current_ = 0;   ///< Index of the next token to read.
    bool hadError_ = false;     ///< Set once any syntax error is reported.
};
