/**
 * @file Resolver.hpp
 * @brief Static pass that binds each variable use to its declaration (book chapter 11).
 */
#pragma once

#include "ast/Expr.hpp"
#include "ast/Stmt.hpp"
#include "lexer/Token.hpp"

#include <vector>
#include <string>
#include <unordered_map>

class Interpreter;

/**
 * @brief Walks the whole program once, after parsing and before running.
 *
 * For every variable use and assignment, it works out how many scopes outward
 * the variable's declaration is, and tells the interpreter (Interpreter::resolve()).
 * A name it doesn't find in any local scope is left unresolved, which means global.
 *
 * It also reports errors that can be found without running the program:
 *
 * `Can't read local variable in its own initializer.` for `{ var a = a; }`
 *
 * `Already a variable with this name in this scope.` for `{ var a; var a; }`
 *
 * `Can't return from top-level code.` for `return` outside a function.
 *
 * `Can't use 'this' outside of a class.` for `this` in a plain function or at top level.
 *
 * `Can't return a value from an initializer.` for `return 1;` inside `init`.
 *
 * `A class can't inherit from itself.` for `class A < A {}`.
 *
 * `Can't use 'super' outside of a class.` and
 * `Can't use 'super' in a class with no superclass.`
 *
 * Unlike the interpreter, it visits every node exactly once: both branches of
 * an `if`, loop bodies once, and function bodies once even if never called.
 *
 * See docs/resolver.md.
 */
class Resolver
{
public:
    /**
     * @brief Creates a resolver that reports its results to @p interpreter.
     * @param interpreter The interpreter that will run the program.
     */
    explicit Resolver(Interpreter &interpreter);

    /**
     * @brief Resolves a whole program, or the statements of a block or function body.
     *
     * Errors are printed to stderr and do not stop the pass; check hadError().
     */
    void resolve(const std::vector<StmtPtr> &statements);

    /**
     * @brief Tells whether any error was reported.
     * @return `true` if the program must not be run.
     */
    bool hadError() const { return hadError_; }

    /// @name Statement cases (called by std::visit)
    /// @{

    /** @brief Opens a scope, resolves the statements, closes the scope. */
    void operator()(const BlockStmt &stmt);

    /** @brief Declares the name, resolves the initializer, then marks the name ready. */
    void operator()(const VarStmt &stmt);

    /** @brief Declares and defines the name, then resolves the body in a new scope. */
    void operator()(const FunctionStmt &stmt);

    /**
     * @brief Declares the class name, resolves the superclass, then resolves each method.
     *
     * Methods are resolved inside a scope that defines `this`; for a subclass,
     * that is itself inside a scope that defines `super`.
     */
    void operator()(const ClassStmt &stmt);

    /** @brief Resolves the expression. */
    void operator()(const ExpressionStmt &stmt);

    /** @brief Resolves the condition and both branches. */
    void operator()(const IfStmt &stmt);

    /** @brief Resolves the expression. */
    void operator()(const PrintStmt &stmt);

    /** @brief Reports a top-level `return` or a value returned from `init`, and resolves the value. */
    void operator()(const ReturnStmt &stmt);

    /** @brief Resolves the condition and the body (once). */
    void operator()(const WhileStmt &stmt);

    /// @}

    /// @name Expression cases (called by std::visit)
    /// @{

    /** @brief Reports reads in the variable's own initializer, then resolves the name. */
    void operator()(const VariableExpr &expr);

    /** @brief Resolves the value, then the name being assigned. */
    void operator()(const AssignExpr &expr);

    /** @brief Resolves both operands. */
    void operator()(const BinaryExpr &expr);

    /** @brief Resolves the callee and every argument. */
    void operator()(const CallExpr &expr);

    /** @brief Resolves the object. Property names are looked up at run time, not here. */
    void operator()(const GetExpr &expr);

    /** @brief Resolves the value and the object. */
    void operator()(const SetExpr &expr);

    /** @brief Reports `this` outside a class, then resolves it like a variable. */
    void operator()(const ThisExpr &expr);

    /** @brief Reports `super` outside a subclass, then resolves it like a variable named "super". */
    void operator()(const SuperExpr &expr);

    /** @brief Resolves the inner expression. */
    void operator()(const GroupingExpr &expr);

    /** @brief Nothing to resolve. */
    void operator()(const LiteralExpr &expr);

    /** @brief Resolves both operands (both, unlike at run time). */
    void operator()(const LogicalExpr &expr);

    /** @brief Resolves the operand. */
    void operator()(const UnaryExpr &expr);

    /// @}

private:
    /** @brief Whether the code being resolved is inside a function, for checking `return`. */
    enum class FunctionType
    {
        NONE,        ///< Top-level code.
        FUNCTION,    ///< Inside a `fun` body.
        METHOD,      ///< Inside a method.
        INITIALIZER, ///< Inside a class's `init` method.
    };

    /** @brief Whether the code being resolved is inside a class, for checking `this`. */
    enum class ClassType
    {
        NONE,     ///< Not inside any class.
        CLASS,    ///< Inside a class with no superclass.
        SUBCLASS, ///< Inside a class that has a superclass, where `super` is allowed.
    };

    /** @brief Resolves one statement. */
    void resolve(const Stmt &stmt);

    /** @brief Resolves one expression. */
    void resolve(const Expr &expr);

    /**
     * @brief Resolves a function's parameters and body in a new scope.
     * @param function The declaration.
     * @param type     The kind of function, to allow `return` inside it.
     */
    void resolveFunction(const FunctionStmt &function, FunctionType type);

    /** @brief Pushes a new, empty innermost scope. */
    void beginScope();

    /** @brief Pops the innermost scope. */
    void endScope();

    /**
     * @brief Adds @p name to the innermost scope as "declared, not ready yet".
     *
     * Reports `Already a variable with this name in this scope.` if it is
     * already there. Does nothing at global scope, where redeclaring is allowed.
     */
    void declare(const Token &name);

    /** @brief Marks @p name in the innermost scope as "ready to use". */
    void define(const Token &name);

    /**
     * @brief Finds the innermost scope that declares @p name and tells the interpreter its distance.
     * @param node The VariableExpr or AssignExpr being resolved (its address is the key).
     * @param name The variable's name.
     */
    void resolveLocal(const void *node, const Token &name);

    /** @brief Prints an error at @p token and sets #hadError_. */
    void error(const Token &token, const std::string &message);

    Interpreter &interpreter_; ///< Receives the resolved distances.

    /**
     * @brief The stack of local scopes, innermost last. Global scope is not on it.
     *
     * Each maps a name to whether its declaration has finished (`true`) or
     * its initializer is still being resolved (`false`).
     */
    std::vector<std::unordered_map<std::string, bool>> scopes_;

    FunctionType currentFunction_ = FunctionType::NONE; ///< Where we are, for `return` checks.
    ClassType currentClass_ = ClassType::NONE;          ///< Where we are, for `this` and `super` checks.
    bool hadError_ = false;                             ///< Set once any error is reported.
};
