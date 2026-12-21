/**
 * @file Expr.hpp
 * @brief The abstract syntax tree (AST) for Lox expressions (book chapter 5).
 *
 * Each node type corresponds to one alternative in the expression grammar:
 *
 * - LiteralExpr:  `NUMBER | STRING | "true" | "false" | "nil"`
 * - GroupingExpr: `"(" expression ")"`
 * - UnaryExpr:    `( "!" | "-" ) unary`
 * - BinaryExpr:   `expression operator expression`
 *
 * Instead of the book's class hierarchy with a Visitor interface, nodes are
 * plain structs held in a `std::variant`; code that walks the tree uses
 * `std::visit` (see AstPrinter). See docs/parser.md for the reasoning.
 */
#pragma once

#include "lexer/Token.hpp"
#include "common/Value.hpp"

#include <memory>
#include <string>
#include <variant>
#include <vector>

struct Expr;

/// Owning pointer to a child expression. Each node owns its children.
using ExprPtr = std::unique_ptr<Expr>;

/** @brief A literal value written in the source, e.g. `123`, `"hi"`, `true`, `nil`. */
struct LiteralExpr
{
    Value value; ///< The value the literal stands for.
};

/** @brief A parenthesized expression, e.g. `(1 + 2)`. */
struct GroupingExpr
{
    ExprPtr expression; ///< The expression inside the parentheses.
};

/** @brief A prefix operator applied to one operand, e.g. `-x` or `!ok`. */
struct UnaryExpr
{
    Token op;      ///< The operator: MINUS or BANG.
    ExprPtr right; ///< The operand.
};

/** @brief An infix operator applied to two operands, e.g. `a + b` or `x == y`. */
struct BinaryExpr
{
    ExprPtr left;  ///< The left operand.
    Token op;      ///< The operator, e.g. PLUS, STAR, EQUAL_EQUAL.
    ExprPtr right; ///< The right operand.
};

/** @brief A use of a variable by name, e.g. `a` in `print a;`. */
struct VariableExpr
{
    Token name; ///< The IDENTIFIER token naming the variable.
};

/**
 * @brief Assigning to an existing variable, e.g. `a = 1`.
 *
 * An expression, not a statement: its value is the assigned value, so
 * `print a = 2;` prints 2 and `a = b = 1` sets both.
 */
struct AssignExpr
{
    Token name;    ///< The IDENTIFIER token naming the variable.
    ExprPtr value; ///< The expression for the new value.
};

/**
 * @brief `a and b` or `a or b`.
 *
 * Kept separate from BinaryExpr because it short-circuits: the right
 * operand is evaluated only if the left one does not decide the result.
 */
struct LogicalExpr
{
    ExprPtr left;  ///< The left operand, always evaluated.
    Token op;      ///< AND or OR.
    ExprPtr right; ///< The right operand, evaluated only when needed.
};

/**
 * @brief A function call, e.g. `add(1, 2)` or `makeCounter()()`.
 *
 * Grammar: `call -> primary ( "(" arguments? ")" )* ;`
 */
struct CallExpr
{
    ExprPtr callee;                 ///< What is being called, e.g. the variable `add`.
    Token paren;                    ///< The closing `)`, for runtime error line numbers.
    std::vector<ExprPtr> arguments; ///< The argument expressions, in order.
};

/**
 * @brief Reading a property, e.g. `point.x` or `obj.method`.
 *
 * Grammar: part of `call -> primary ( "(" arguments? ")" | "." IDENTIFIER )* ;`
 */
struct GetExpr
{
    ExprPtr object; ///< The expression before the `.`; must evaluate to an instance.
    Token name;     ///< The property name after the `.`.
};

/**
 * @brief Assigning to a field, e.g. `point.x = 1`.
 *
 * Grammar: `assignment -> ( call "." )? IDENTIFIER "=" assignment | logic_or ;`
 */
struct SetExpr
{
    ExprPtr object; ///< The expression before the `.`; must evaluate to an instance.
    Token name;     ///< The field name.
    ExprPtr value;  ///< The new value.
};

/**
 * @brief `super.method`: a method looked up on the superclass, bound to the current instance.
 *
 * Grammar: part of `primary -> ... | "super" "." IDENTIFIER ;`
 */
struct SuperExpr
{
    Token keyword; ///< The `super` token, for error line numbers.
    Token method;  ///< The method name after the `.`.
};

/** @brief `this` inside a method: the instance the method was called on. */
struct ThisExpr
{
    Token keyword; ///< The `this` token, for error line numbers.
};

/**
 * @brief Any expression: exactly one of the node types above.
 *
 * Use `std::visit(visitor, expr.node)` to handle each node type, or
 * `std::get_if<BinaryExpr>(&expr.node)` to test for one type.
 */
struct Expr {
    std::variant<LiteralExpr, GroupingExpr, UnaryExpr, BinaryExpr, VariableExpr, AssignExpr, LogicalExpr, CallExpr, GetExpr, SetExpr, ThisExpr, SuperExpr> node; ///< The actual node.
};

/// @name Node constructors
/// Short helpers so the parser reads like the grammar.
/// @{

/** @brief Makes a LiteralExpr node. */
inline ExprPtr makeLiteral(Value value)
{
    return std::make_unique<Expr>(Expr{LiteralExpr{std::move(value)}});
}

/** @brief Makes a GroupingExpr node. */
inline ExprPtr makeGrouping(ExprPtr expression)
{
    return std::make_unique<Expr>(Expr{GroupingExpr{std::move(expression)}});
}

/** @brief Makes a UnaryExpr node. */
inline ExprPtr makeUnary(Token op, ExprPtr right)
{
    return std::make_unique<Expr>(Expr{UnaryExpr{std::move(op), std::move(right)}});
}

/** @brief Makes a BinaryExpr node. */
inline ExprPtr makeBinary(ExprPtr left, Token op, ExprPtr right)
{
    return std::make_unique<Expr>(Expr{BinaryExpr{std::move(left), std::move(op), std::move(right)}});
}

/** @brief Makes a VariableExpr node. */
inline ExprPtr makeVariable(Token name)
{
    return std::make_unique<Expr>(Expr{VariableExpr{std::move(name)}});
}

/** @brief Makes an AssignExpr node. */
inline ExprPtr makeAssign(Token name, ExprPtr value)
{
    return std::make_unique<Expr>(Expr{AssignExpr{std::move(name), std::move(value)}});
}

/** @brief Makes a LogicalExpr node. */
inline ExprPtr makeLogical(ExprPtr left, Token op, ExprPtr right)
{
    return std::make_unique<Expr>(Expr{LogicalExpr{std::move(left), std::move(op), std::move(right)}});
}

/** @brief Makes a CallExpr node. */
inline ExprPtr makeCall(ExprPtr callee, Token paren, std::vector<ExprPtr> arguments)
{
    return std::make_unique<Expr>(Expr{CallExpr{std::move(callee), std::move(paren), std::move(arguments)}});
}

/** @brief Makes a GetExpr node. */
inline ExprPtr makeGet(ExprPtr object, Token name)
{
    return std::make_unique<Expr>(Expr{GetExpr{std::move(object), std::move(name)}});
}

/** @brief Makes a SetExpr node. */
inline ExprPtr makeSet(ExprPtr object, Token name, ExprPtr value)
{
    return std::make_unique<Expr>(Expr{SetExpr{std::move(object), std::move(name), std::move(value)}});
}

/** @brief Makes a ThisExpr node. */
inline ExprPtr makeThis(Token keyword)
{
    return std::make_unique<Expr>(Expr{ThisExpr{std::move(keyword)}});
}

/** @brief Makes a SuperExpr node. */
inline ExprPtr makeSuper(Token keyword, Token method)
{
    return std::make_unique<Expr>(Expr{SuperExpr{std::move(keyword), std::move(method)}});
}

/// @}
