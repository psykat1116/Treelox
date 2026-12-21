/**
 * @file Parser.cpp
 * @brief Implementation of the Parser. See Parser.hpp for the documentation of each member.
 *
 * Reading guide: every grammar rule becomes one function, and each part of a
 * rule becomes one piece of code:
 *
 * - terminal `"+"`: `match({TokenType::PLUS})`, or consume() if it is required
 * - nonterminal: a call, e.g. `factor()`
 * - `( ... )*`: a `while` loop
 * - `a | b`: an `if` / `else`
 */
#include "parser/Parser.hpp"

#include "common/ErrorReporter.hpp"


Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

ExprPtr Parser::parse()
{
    try
    {
        return expression();
    }
    catch (const ParseError &)
    {
        return nullptr; // the error was already reported
    }
}

Program Parser::parseProgram()
{
    // program -> declaration* EOF ;
    Program statements;
    while (!isAtEnd())
    {
        StmtPtr stmt = declaration();
        if (stmt) // nullptr means a syntax error that was already reported
            statements.push_back(std::move(stmt));
    }
    return statements;
}

// ---------------------------------------------------------------------------
// Statement rules
// ---------------------------------------------------------------------------

StmtPtr Parser::declaration()
{
    try
    {
        if (match({TokenType::CLASS}))
            return classDeclaration();
        if (match({TokenType::FUN}))
            return makeFunctionStmt(function("function"));
        if (match({TokenType::VAR}))
            return varDeclaration();

        return statement();
    }
    catch (const ParseError &)
    {
        synchronize(); // the error was already reported; skip to the next statement
        return nullptr;
    }
}

StmtPtr Parser::varDeclaration()
{
    Token name = consume(TokenType::IDENTIFIER, "Expect variable name.");

    ExprPtr initializer = nullptr; // ( "=" expression )? : optional
    if (match({TokenType::EQUAL}))
        initializer = expression();

    consume(TokenType::SEMICOLON, "Expect ';' after variable declaration.");
    return makeVarStmt(std::move(name), std::move(initializer));
}

StmtPtr Parser::classDeclaration()
{
    Token name = consume(TokenType::IDENTIFIER, "Expect class name.");

    // ( "<" IDENTIFIER )? : the superclass is stored as a variable use, so the
    // resolver and interpreter treat it like any other name lookup.
    ExprPtr superclass = nullptr;
    if (match({TokenType::LESS}))
    {
        consume(TokenType::IDENTIFIER, "Expect superclass name.");
        superclass = makeVariable(previous());
    }

    consume(TokenType::LEFT_BRACE, "Expect '{' before class body.");

    // function* : methods look like functions without the `fun` keyword.
    std::vector<FunctionStmt> methods;
    while (!check(TokenType::RIGHT_BRACE) && !isAtEnd())
        methods.push_back(function("method"));

    consume(TokenType::RIGHT_BRACE, "Expect '}' after class body.");
    return makeClassStmt(std::move(name), std::move(superclass), std::move(methods));
}

FunctionStmt Parser::function(const std::string &kind)
{
    Token name = consume(TokenType::IDENTIFIER, "Expect " + kind + " name.");
    consume(TokenType::LEFT_PAREN, "Expect '(' after " + kind + " name.");

    // parameters -> IDENTIFIER ( "," IDENTIFIER )* ;   (optional, hence the check)
    std::vector<Token> params;
    if (!check(TokenType::RIGHT_PAREN))
    {
        do
        {
            if (params.size() >= 255)
                error(peek(), "Can't have more than 255 parameters."); // report, don't throw
            params.push_back(consume(TokenType::IDENTIFIER, "Expect parameter name."));
        } while (match({TokenType::COMMA}));
    }
    consume(TokenType::RIGHT_PAREN, "Expect ')' after parameters.");

    // The body is a block, but block() expects its '{' to be consumed already.
    consume(TokenType::LEFT_BRACE, "Expect '{' before " + kind + " body.");

    std::vector<StmtPtr> body = block();
    return FunctionStmt{std::move(name), std::move(params), std::move(body)};
}

StmtPtr Parser::statement()
{
    if (match({TokenType::FOR}))
        return forStatement();
    if (match({TokenType::IF}))
        return ifStatement();
    if (match({TokenType::PRINT}))
        return printStatement();
    if (match({TokenType::RETURN}))
        return returnStatement();
    if (match({TokenType::WHILE}))
        return whileStatement();
    if (match({TokenType::LEFT_BRACE}))
        return makeBlockStmt(block());

    return expressionStatement();
}

StmtPtr Parser::returnStatement()
{
    Token keyword = previous(); // `return` outside a function is caught by the Resolver

    // expression? : a `;` right away means `return;`, which returns nil.
    ExprPtr value = nullptr;
    if (!check(TokenType::SEMICOLON))
        value = expression();

    consume(TokenType::SEMICOLON, "Expect ';' after return value.");
    return makeReturnStmt(std::move(keyword), std::move(value));
}

StmtPtr Parser::ifStatement()
{
    consume(TokenType::LEFT_PAREN, "Expect '(' after 'if'.");
    ExprPtr condition = expression();
    consume(TokenType::RIGHT_PAREN, "Expect ')' after if condition.");

    // The branches are `statement`, not `declaration`: `if (x) var y = 1;` is an error.
    StmtPtr thenBranch = statement();

    // ( "else" statement )? : grabbed eagerly, so an `else` binds to the nearest `if`.
    StmtPtr elseBranch = nullptr;
    if (match({TokenType::ELSE}))
        elseBranch = statement();

    return makeIfStmt(std::move(condition), std::move(thenBranch), std::move(elseBranch));
}

StmtPtr Parser::whileStatement()
{
    consume(TokenType::LEFT_PAREN, "Expect '(' after 'while'.");
    ExprPtr condition = expression();
    consume(TokenType::RIGHT_PAREN, "Expect ')' after condition.");
    StmtPtr body = statement();

    return makeWhileStmt(std::move(condition), std::move(body));
}

StmtPtr Parser::forStatement()
{
    consume(TokenType::LEFT_PAREN, "Expect '(' after 'for'.");

    // 1. Initializer: a declaration, an expression statement, or nothing.
    StmtPtr initializer = nullptr;
    if (match({TokenType::SEMICOLON}))
        initializer = nullptr;
    else if (match({TokenType::VAR}))
        initializer = varDeclaration();
    else
        initializer = expressionStatement();

    // 2. Condition: optional.
    ExprPtr condition = nullptr;
    if (!check(TokenType::SEMICOLON))
        condition = expression();
    consume(TokenType::SEMICOLON, "Expect ';' after loop condition.");

    // 3. Increment: optional.
    ExprPtr increment = nullptr;
    if (!check(TokenType::RIGHT_PAREN))
        increment = expression();
    consume(TokenType::RIGHT_PAREN, "Expect ')' after for clauses.");

    StmtPtr body = statement();

    // Desugar
    //     for (init; cond; incr) body
    // into
    //     { init; while (cond) { body; incr; } }

    if (increment)
    {
        std::vector<StmtPtr> statements;
        statements.push_back(std::move(body));
        statements.push_back(makeExpressionStmt(std::move(increment)));
        body = makeBlockStmt(std::move(statements));
    }

    if (!condition) // no condition means loop forever
        condition = makeLiteral(true);
    body = makeWhileStmt(std::move(condition), std::move(body));

    if (initializer) // the outer block keeps the loop variable local to the loop
    {
        std::vector<StmtPtr> statements;
        statements.push_back(std::move(initializer));
        statements.push_back(std::move(body));
        body = makeBlockStmt(std::move(statements));
    }

    return body;
}

std::vector<StmtPtr> Parser::block()
{
    std::vector<StmtPtr> statements;

    // declaration* : stop at the closing '}', or at EOF if it is missing.
    while (!check(TokenType::RIGHT_BRACE) && !isAtEnd())
    {
        StmtPtr stmt = declaration();
        if (stmt) // nullptr means a syntax error that was already reported
            statements.push_back(std::move(stmt));
    }

    consume(TokenType::RIGHT_BRACE, "Expect '}' after block.");
    return statements;
}

StmtPtr Parser::printStatement()
{
    ExprPtr value = expression();
    consume(TokenType::SEMICOLON, "Expect ';' after value.");
    return makePrintStmt(std::move(value));
}

StmtPtr Parser::expressionStatement()
{
    ExprPtr expr = expression();
    consume(TokenType::SEMICOLON, "Expect ';' after expression.");
    return makeExpressionStmt(std::move(expr));
}

// ---------------------------------------------------------------------------
// Expression rules
// ---------------------------------------------------------------------------

ExprPtr Parser::expression()
{
    return assignment();
}

ExprPtr Parser::assignment()
{
    // We can't tell `a = 1` from `a + 1` until we reach the '='. So parse the
    // left side as an ordinary expression first, then check whether a '=' follows.
    ExprPtr expr = logicOr();

    if (match({TokenType::EQUAL}))
    {
        Token equals = previous();
        ExprPtr value = assignment(); // recursion: right-associative, a = (b = 1)

        // Only a variable or a field can be assigned to. The left side was
        // parsed as an expression, so turn it into the matching target.
        if (const auto *variable = std::get_if<VariableExpr>(&expr->node))
            return makeAssign(variable->name, std::move(value));

        // `obj.field = value`: the left side parsed as a GetExpr; reuse its parts.
        if (auto *get = std::get_if<GetExpr>(&expr->node))
            return makeSet(std::move(get->object), get->name, std::move(value));

        // Report but don't throw: the parser is not confused, so it can carry on.
        error(equals, "Invalid assignment target.");
    }

    return expr;
}

// The four binary rules below share one shape:
//
//     rule -> next ( ( OP | OP ) next )* ;
//
// Parse the left operand, then while an operator follows, parse the right
// operand and fold both into a BinaryExpr that becomes the new left operand.
// Folding into `expr` is what makes the operators left-associative:
// 1 - 2 - 3 becomes ((1 - 2) - 3).

// `or` binds more loosely than `and`, so `a or b and c` is `a or (b and c)`.
// Same loop shape as the binary rules, but building LogicalExpr nodes.

ExprPtr Parser::logicOr()
{
    ExprPtr expr = logicAnd();

    while (match({TokenType::OR}))
    {
        Token op = previous();
        ExprPtr right = logicAnd();
        expr = makeLogical(std::move(expr), op, std::move(right));
    }

    return expr;
}

ExprPtr Parser::logicAnd()
{
    ExprPtr expr = equality();

    while (match({TokenType::AND}))
    {
        Token op = previous();
        ExprPtr right = equality();
        expr = makeLogical(std::move(expr), op, std::move(right));
    }

    return expr;
}

ExprPtr Parser::equality()
{
    ExprPtr expr = comparison();

    while (match({TokenType::BANG_EQUAL, TokenType::EQUAL_EQUAL}))
    {
        Token op = previous();
        ExprPtr right = comparison();
        expr = makeBinary(std::move(expr), op, std::move(right));
    }

    return expr;
}

ExprPtr Parser::comparison()
{
    ExprPtr expr = term();

    while (match({TokenType::GREATER, TokenType::GREATER_EQUAL, TokenType::LESS, TokenType::LESS_EQUAL}))
    {
        Token op = previous();
        ExprPtr right = term();
        expr = makeBinary(std::move(expr), op, std::move(right));
    }

    return expr;
}

ExprPtr Parser::term()
{
    ExprPtr expr = factor();

    while (match({TokenType::MINUS, TokenType::PLUS}))
    {
        Token op = previous();
        ExprPtr right = factor();
        expr = makeBinary(std::move(expr), op, std::move(right));
    }

    return expr;
}

ExprPtr Parser::factor()
{
    ExprPtr expr = unary();

    while (match({TokenType::SLASH, TokenType::STAR}))
    {
        Token op = previous();
        ExprPtr right = unary();
        expr = makeBinary(std::move(expr), op, std::move(right));
    }

    return expr;
}

ExprPtr Parser::unary()
{
    // unary -> ( "!" | "-" ) unary : recursion (not a loop) makes it right-associative, e.g. !!x
    if (match({TokenType::BANG, TokenType::MINUS}))
    {
        Token op = previous();
        ExprPtr right = unary();
        return makeUnary(op, std::move(right));
    }

    // | call
    return call();
}

ExprPtr Parser::call()
{
    ExprPtr expr = primary();

    // ( "(" arguments? ")" | "." IDENTIFIER )* : calls and property accesses
    // chain left to right, e.g. f(1)(2) or a.b.c() or makePoint().x.
    while (true)
    {
        if (match({TokenType::LEFT_PAREN}))
        {
            expr = finishCall(std::move(expr));
        }
        else if (match({TokenType::DOT}))
        {
            Token name = consume(TokenType::IDENTIFIER, "Expect property name after '.'.");
            expr = makeGet(std::move(expr), std::move(name));
        }
        else
        {
            break;
        }
    }

    return expr;
}

ExprPtr Parser::finishCall(ExprPtr callee)
{
    // arguments -> expression ( "," expression )* ;   (optional, hence the check)
    std::vector<ExprPtr> arguments;
    if (!check(TokenType::RIGHT_PAREN))
    {
        do
        {
            if (arguments.size() >= 255)
                error(peek(), "Can't have more than 255 arguments."); // report, don't throw
            arguments.push_back(expression());
        } while (match({TokenType::COMMA}));
    }

    Token paren = consume(TokenType::RIGHT_PAREN, "Expect ')' after arguments.");
    return makeCall(std::move(callee), std::move(paren), std::move(arguments));
}

ExprPtr Parser::primary()
{
    if (match({TokenType::FALSE}))
        return makeLiteral(false);
    if (match({TokenType::TRUE}))
        return makeLiteral(true);
    if (match({TokenType::THIS}))
        return makeThis(previous());

    // "super" "." IDENTIFIER : `super` on its own is not an expression.
    if (match({TokenType::SUPER}))
    {
        Token keyword = previous();
        consume(TokenType::DOT, "Expect '.' after 'super'.");
        Token method = consume(TokenType::IDENTIFIER, "Expect superclass method name.");
        return makeSuper(std::move(keyword), std::move(method));
    }
    if (match({TokenType::NIL}))
        return makeLiteral(Nil{});

    // The scanner already converted the text to a value; reuse it.
    if (match({TokenType::NUMBER}))
        return makeLiteral(std::get<double>(previous().literal));
    if (match({TokenType::STRING}))
        return makeLiteral(std::get<std::string>(previous().literal));

    if (match({TokenType::IDENTIFIER}))
        return makeVariable(previous());

    if (match({TokenType::LEFT_PAREN}))
    {
        ExprPtr expr = expression();
        consume(TokenType::RIGHT_PAREN, "Expect ')' after expression.");
        return makeGrouping(std::move(expr));
    }

    // No rule matches: this token cannot start an expression.
    throw error(peek(), "Expect expression.");
}

// ---------------------------------------------------------------------------
// Reading tokens
// ---------------------------------------------------------------------------

bool Parser::match(std::initializer_list<TokenType> types)
{
    for (TokenType type : types)
    {
        if (check(type))
        {
            advance();
            return true;
        }
    }
    return false;
}

bool Parser::check(TokenType type) const
{
    if (isAtEnd())
        return false;
    return peek().type == type;
}

const Token &Parser::advance()
{
    if (!isAtEnd())
        current_++;
    return previous();
}

const Token &Parser::consume(TokenType type, const std::string &message)
{
    if (check(type))
        return advance();

    throw error(peek(), message);
}

bool Parser::isAtEnd() const
{
    return peek().type == TokenType::END_OF_FILE;
}

const Token &Parser::peek() const
{
    return tokens_[current_];
}

const Token &Parser::previous() const
{
    return tokens_[current_ - 1];
}

// ---------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------

Parser::ParseError Parser::error(const Token &token, const std::string &message)
{
    reportError(token, message);
    hadError_ = true;
    return ParseError(message);
}

void Parser::synchronize()
{
    advance(); // skip the token that caused the error

    while (!isAtEnd())
    {
        // Just finished a statement.
        if (previous().type == TokenType::SEMICOLON)
            return;

        // About to start a new one.
        switch (peek().type)
        {
        case TokenType::CLASS:
        case TokenType::FUN:
        case TokenType::VAR:
        case TokenType::FOR:
        case TokenType::IF:
        case TokenType::WHILE:
        case TokenType::PRINT:
        case TokenType::RETURN:
            return;
        default:
            break;
        }

        advance();
    }
}
