/**
 * @file AstPrinter.hpp
 * @brief Prints an expression tree in Lisp-like prefix form (book section 5.4).
 */
#pragma once

#include "ast/Expr.hpp"

#include <string>
#include <initializer_list>

/**
 * @brief Turns an expression tree into a fully parenthesized string.
 *
 * Every operator is written before its operands, inside parentheses, so the
 * tree's shape is visible. Examples (source -> output):
 *
 * `true` -> `true`
 *
 * `2 + 3` -> `(+ 2.0 3.0)`
 *
 * `-1 * (2 + 3)` -> `(* (- 1.0) (group (+ 2.0 3.0)))`
 *
 * `"hi"` -> `hi`
 *
 * This is the C++ form of the book's Visitor: one `operator()` per node type,
 * dispatched by `std::visit`.
 */
class AstPrinter
{
public:
    /**
     * @brief Prints an expression tree.
     * @param expr The root of the tree.
     * @return The printed form, e.g. `(+ 2.0 3.0)`.
     */
    std::string print(const Expr &expr) const;

    /// @name Visitor cases (called by std::visit, one per node type)
    /// @{

    /** @brief `true`, `false`, `nil`, numbers as `2.0`, strings without quotes. */
    std::string operator()(const LiteralExpr &expr) const;

    /** @brief `(group <expression>)` */
    std::string operator()(const GroupingExpr &expr) const;

    /** @brief `(<op> <right>)`, e.g. `(- 1.0)` */
    std::string operator()(const UnaryExpr &expr) const;

    /** @brief `(<op> <left> <right>)`, e.g. `(+ 2.0 3.0)` */
    std::string operator()(const BinaryExpr &expr) const;

    /** @brief The variable's name, e.g. `a` */
    std::string operator()(const VariableExpr &expr) const;

    /** @brief `(= <name> <value>)`, e.g. `(= a 1.0)` */
    std::string operator()(const AssignExpr &expr) const;

    /** @brief `(<and|or> <left> <right>)`, e.g. `(or a b)` */
    std::string operator()(const LogicalExpr &expr) const;

    /** @brief `(call <callee> <args>...)`, e.g. `(call add 1.0 2.0)` */
    std::string operator()(const CallExpr &expr) const;

    /** @brief `(. <object> <name>)`, e.g. `(. point x)` */
    std::string operator()(const GetExpr &expr) const;

    /** @brief `(= (. <object> <name>) <value>)`, e.g. `(= (. point x) 1.0)` */
    std::string operator()(const SetExpr &expr) const;

    /** @brief `this` */
    std::string operator()(const ThisExpr &expr) const;

    /** @brief `(super <method>)`, e.g. `(super cook)` */
    std::string operator()(const SuperExpr &expr) const;

    /// @}

private:
    /**
     * @brief Builds `(name part1 part2 ...)`, printing each part recursively.
     * @param name  The operator or label, e.g. `+` or `group`.
     * @param parts The sub-expressions.
     */
    std::string parenthesize(const std::string &name, std::initializer_list<const Expr *> parts) const;
};
