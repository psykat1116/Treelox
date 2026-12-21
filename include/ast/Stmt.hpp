/**
 * @file Stmt.hpp
 * @brief Statement nodes for Lox programs (book chapter 8).
 *
 * An expression produces a value; a statement produces an effect (printing,
 * and later defining variables, looping, ...). A program is a list of
 * statements.
 *
 * Same representation as Expr.hpp: plain structs held in a `std::variant`,
 * walked with `std::visit`. See docs/statements.md.
 */
#pragma once

#include "ast/Expr.hpp"

#include <memory>
#include <variant>
#include <vector>

struct Stmt;

/// Owning pointer to a statement.
using StmtPtr = std::unique_ptr<Stmt>;

/**
 * @brief An expression followed by `;`, evaluated only for its side effects.
 *
 * Grammar: `exprStmt -> expression ";" ;`
 *
 * Example: `1 + 2;` evaluates to 3 and throws the result away.
 */
struct ExpressionStmt
{
    ExprPtr expression; ///< The expression to evaluate.
};

/**
 * @brief `print <expression>;`: evaluates the expression and prints its value.
 *
 * Grammar: `printStmt -> "print" expression ";" ;`
 */
struct PrintStmt
{
    ExprPtr expression; ///< The expression whose value is printed.
};

/**
 * @brief `var <name> = <initializer>;`: declares a variable.
 *
 * Grammar: `varDecl -> "var" IDENTIFIER ( "=" expression )? ";" ;`
 *
 * The initializer is optional: `var a;` gives `a` the value `nil`.
 */
struct VarStmt
{
    Token name;          ///< The IDENTIFIER token for the variable's name.
    ExprPtr initializer; ///< The initial value's expression, or `nullptr` if there is none.
};

/**
 * @brief `{ ... }`: a list of statements with its own scope.
 *
 * Grammar: `block -> "{" declaration* "}" ;`
 *
 * Variables declared inside the block exist only until its closing `}`.
 */
struct BlockStmt
{
    std::vector<StmtPtr> statements; ///< The statements inside the braces, in order.
};

/**
 * @brief `if (condition) thenBranch else elseBranch`.
 *
 * Grammar: `ifStmt -> "if" "(" expression ")" statement ( "else" statement )? ;`
 *
 * `else if` needs no node of its own: it is an IfStmt whose elseBranch is
 * another IfStmt.
 */
struct IfStmt
{
    ExprPtr condition;  ///< Decides which branch runs (by truthiness).
    StmtPtr thenBranch; ///< Runs when the condition is truthy.
    StmtPtr elseBranch; ///< Runs when it is falsey; `nullptr` if there is no `else`.
};

/**
 * @brief `while (condition) body`.
 *
 * Grammar: `whileStmt -> "while" "(" expression ")" statement ;`
 *
 * Also used for `for` loops, which the parser rewrites into a while loop.
 */
struct WhileStmt
{
    ExprPtr condition; ///< Checked before each iteration; the loop stops when it is falsey.
    StmtPtr body;      ///< Runs once per iteration.
};

/**
 * @brief `fun name(params) { body }`: declares a function.
 *
 * Grammar: `funDecl -> "fun" function ;` and
 * `function -> IDENTIFIER "(" parameters? ")" block ;`
 */
struct FunctionStmt
{
    Token name;                 ///< The function's name.
    std::vector<Token> params;  ///< Parameter names, in order.
    std::vector<StmtPtr> body;  ///< The statements of the body block.
};

/**
 * @brief `class Name { methods }`: declares a class.
 *
 * Grammar: `classDecl -> "class" IDENTIFIER ( "<" IDENTIFIER )? "{" function* "}" ;`
 */
struct ClassStmt
{
    Token name;                        ///< The class name.
    ExprPtr superclass;                ///< A VariableExpr naming the superclass, or `nullptr` if none.
    std::vector<FunctionStmt> methods; ///< The methods, in source order.
};

/**
 * @brief `return value;` or `return;`: ends the current function call.
 *
 * Grammar: `returnStmt -> "return" expression? ";" ;`
 */
struct ReturnStmt
{
    Token keyword; ///< The `return` token, for error line numbers.
    ExprPtr value; ///< The returned expression, or `nullptr` for a bare `return;`.
};

/**
 * @brief Any statement: exactly one of the statement types above.
 *
 * Use `std::visit(visitor, stmt.node)` to handle each statement type.
 */
struct Stmt
{
    std::variant<ExpressionStmt, PrintStmt, VarStmt, BlockStmt, IfStmt, WhileStmt, FunctionStmt, ReturnStmt, ClassStmt> node; ///< The actual statement.
};

/// A whole program: statements in source order.
using Program = std::vector<StmtPtr>;

/// @name Statement constructors
/// @{

/** @brief Makes an ExpressionStmt. */
inline StmtPtr makeExpressionStmt(ExprPtr expression)
{
    return std::make_unique<Stmt>(Stmt{ExpressionStmt{std::move(expression)}});
}

/** @brief Makes a PrintStmt. */
inline StmtPtr makePrintStmt(ExprPtr expression)
{
    return std::make_unique<Stmt>(Stmt{PrintStmt{std::move(expression)}});
}

/** @brief Makes a VarStmt. @p initializer may be `nullptr`. */
inline StmtPtr makeVarStmt(Token name, ExprPtr initializer)
{
    return std::make_unique<Stmt>(Stmt{VarStmt{std::move(name), std::move(initializer)}});
}

/** @brief Makes a BlockStmt. */
inline StmtPtr makeBlockStmt(std::vector<StmtPtr> statements)
{
    return std::make_unique<Stmt>(Stmt{BlockStmt{std::move(statements)}});
}

/** @brief Makes an IfStmt. @p elseBranch may be `nullptr`. */
inline StmtPtr makeIfStmt(ExprPtr condition, StmtPtr thenBranch, StmtPtr elseBranch)
{
    return std::make_unique<Stmt>(Stmt{IfStmt{std::move(condition), std::move(thenBranch), std::move(elseBranch)}});
}

/** @brief Makes a WhileStmt. */
inline StmtPtr makeWhileStmt(ExprPtr condition, StmtPtr body)
{
    return std::make_unique<Stmt>(Stmt{WhileStmt{std::move(condition), std::move(body)}});
}

/** @brief Wraps a FunctionStmt (as returned by Parser::function()) as a statement. */
inline StmtPtr makeFunctionStmt(FunctionStmt function)
{
    return std::make_unique<Stmt>(Stmt{std::move(function)});
}

/** @brief Makes a ClassStmt. */
inline StmtPtr makeClassStmt(Token name, ExprPtr superclass, std::vector<FunctionStmt> methods)
{
    return std::make_unique<Stmt>(Stmt{ClassStmt{std::move(name), std::move(superclass), std::move(methods)}});
}

/** @brief Makes a ReturnStmt. @p value may be `nullptr`. */
inline StmtPtr makeReturnStmt(Token keyword, ExprPtr value)
{
    return std::make_unique<Stmt>(Stmt{ReturnStmt{std::move(keyword), std::move(value)}});
}

/// @}
