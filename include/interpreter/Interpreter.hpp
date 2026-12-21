/**
 * @file Interpreter.hpp
 * @brief The Interpreter, which runs statements and evaluates expressions (book chapters 7-10).
 */
#pragma once

#include "runtime/Callable.hpp"
#include "interpreter/Environment.hpp"
#include "ast/Expr.hpp"
#include "interpreter/RuntimeError.hpp"
#include "ast/Stmt.hpp"
#include "lexer/Token.hpp"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief Thrown by a `return` statement to unwind to the function call that is running.
 *
 * Not an error: it is how control jumps out of nested statements (loops,
 * blocks, ifs) straight back to LoxFunction::call(), which catches it.
 */
struct ReturnSignal
{
    Value value; ///< The returned value (`nil` for a bare `return;`).
};

/**
 * @brief Runs programs and evaluates expressions (a tree-walk interpreter).
 *
 * Works like AstPrinter: one `operator()` per node type, called through
 * `std::visit`. The difference is that each case computes a Value instead
 * of building a string.
 *
 * Evaluation is post-order: a node evaluates its children first, then
 * combines their values. For `(+ 2.0 3.0)` it evaluates 2, then 3, then adds.
 *
 * Statements are handled the same way, with an `operator()` per statement
 * type that returns nothing: a statement is run for its effect, not its value.
 *
 * Usage: call interpret() with a parsed Program (the `run` command) or a
 * single expression (the `evaluate` command), then check hadRuntimeError().
 *
 * See docs/evaluator.md and docs/statements.md for how this maps onto the book.
 */
class Interpreter
{
public:
    /** @brief Creates an interpreter whose global scope holds the native functions, such as clock(). */
    Interpreter();

    /**
     * @brief Evaluates an expression and prints its value to stdout.
     *
     * On a runtime error, prints the message and `[line N]` to stderr instead.
     *
     * @param expr The expression tree from the Parser.
     */
    void interpret(const Expr &expr);

    /**
     * @brief Runs a program's statements in order.
     *
     * Stops at the first runtime error, after printing the message and
     * `[line N]` to stderr. Output from earlier statements stays printed.
     *
     * @param program The statements from Parser::parseProgram().
     */
    void interpret(const Program &program);

    /**
     * @brief Runs one statement.
     * @param stmt The statement to run.
     * @throws RuntimeError if evaluating one of its expressions fails.
     */
    void execute(const Stmt &stmt);

    /**
     * @brief Runs statements in a given scope, then restores the previous scope.
     *
     * The previous scope is restored even if a RuntimeError is thrown.
     *
     * @param statements  The statements to run.
     * @param environment The scope to run them in.
     */
    void executeBlock(const std::vector<StmtPtr> &statements, std::shared_ptr<Environment> environment);

    /**
     * @brief Records that a variable use is a local, @p depth scopes outward. Called by the Resolver.
     *
     * Uses that are never resolved are globals.
     *
     * @param node  The VariableExpr or AssignExpr (its address identifies it).
     * @param depth 0 if declared in the innermost scope at that point, 1 for its parent, ...
     */
    void resolve(const void *node, int depth);

    /**
     * @brief Tells whether interpret() hit a runtime error.
     * @return `true` if a RuntimeError was reported.
     */
    bool hadRuntimeError() const { return hadRuntimeError_; }

    /**
     * @brief Evaluates an expression to its value.
     * @param expr The expression to evaluate.
     * @return The resulting value.
     * @throws RuntimeError if an operator gets operands of the wrong type.
     */
    Value evaluate(const Expr &expr);

    /// @name Visitor cases (called by std::visit, one per node type)
    /// @{

    /** @brief A literal evaluates to the value written in the source. */
    Value operator()(const LiteralExpr &expr);

    /** @brief A grouping evaluates to the value of the expression inside it. */
    Value operator()(const GroupingExpr &expr);

    /** @brief `-x` negates a number; `!x` gives the opposite of x's truthiness. */
    Value operator()(const UnaryExpr &expr);

    /**
     * @brief Arithmetic, comparison and equality.
     *
     * `+` adds two numbers or joins two strings. `- * / > >= < <=` need two
     * numbers. `==` and `!=` work on any two values.
     */
    Value operator()(const BinaryExpr &expr);

    /** @brief A variable evaluates to its current value in the environment. */
    Value operator()(const VariableExpr &expr);

    /** @brief Evaluates the new value, stores it in the existing variable, and returns it. */
    Value operator()(const AssignExpr &expr);

    /**
     * @brief `and` / `or` with short-circuiting.
     *
     * Returns one of the operands itself, not a bool: `nil or "yes"` is "yes".
     */
    Value operator()(const LogicalExpr &expr);

    /**
     * @brief Calls a function: evaluates the callee, then the arguments left to right, then calls.
     * @throws RuntimeError `Can only call functions and classes.`,
     * `Expected N arguments but got M.`, or `Stack overflow.` when calls
     * nest deeper than #kMaxCallDepth.
     */
    Value operator()(const CallExpr &expr);

    /**
     * @brief Reads a property of an instance.
     * @throws RuntimeError `Only instances have properties.` or `Undefined property 'name'.`
     */
    Value operator()(const GetExpr &expr);

    /**
     * @brief Sets a field on an instance, and returns the value.
     * @throws RuntimeError `Only instances have fields.`
     */
    Value operator()(const SetExpr &expr);

    /** @brief The instance the current method was called on. */
    Value operator()(const ThisExpr &expr);

    /**
     * @brief Finds the method on the superclass and binds it to the current instance.
     * @throws RuntimeError `Undefined property 'name'.` if the superclass chain has no such method.
     */
    Value operator()(const SuperExpr &expr);

    /** @brief Evaluates the expression and discards the value. */
    void operator()(const ExpressionStmt &stmt);

    /** @brief Evaluates the expression and prints stringify() of the value, then a newline. */
    void operator()(const PrintStmt &stmt);

    /** @brief Evaluates the initializer (or uses `nil`) and defines the variable. */
    void operator()(const VarStmt &stmt);

    /** @brief Runs the block's statements in a new scope nested inside the current one. */
    void operator()(const BlockStmt &stmt);

    /** @brief Runs the then branch if the condition is truthy, otherwise the else branch (if any). */
    void operator()(const IfStmt &stmt);

    /** @brief Runs the body repeatedly while the condition is truthy. */
    void operator()(const WhileStmt &stmt);

    /** @brief Creates a function value that closes over the current scope, and binds it to its name. */
    void operator()(const FunctionStmt &stmt);

    /** @brief Evaluates the return value and throws ReturnSignal to end the current call. */
    void operator()(const ReturnStmt &stmt);

    /**
     * @brief Creates the class value and binds it to its name.
     *
     * Its methods close over the current scope, plus a scope holding `super`
     * if it has a superclass.
     *
     * @throws RuntimeError `Superclass must be a class.`
     */
    void operator()(const ClassStmt &stmt);

    /// @}

    /**
     * @brief Converts a value to the text Lox prints for it.
     *
     * `nil`, `true` and `false` print as themselves. Whole numbers print
     * without a decimal point (`5`, not `5.0`). Strings print without quotes.
     * Functions print as `<fn name>`, native ones as `<native fn>`, classes
     * as their name and instances as `Name instance`.
     *
     * @param value The value to convert.
     * @return The printed form.
     */
    static std::string stringify(const Value &value);

    /**
     * @brief The deepest allowed nesting of calls, e.g. for runaway recursion.
     *
     * Each Lox call uses several C++ stack frames, so without a limit infinite
     * recursion would crash the interpreter instead of reporting an error.
     */
    static constexpr int kMaxCallDepth = 1000;

private:
    /**
     * @brief Reads a variable, using the Resolver's distance if it is a local.
     * @param node The VariableExpr, to look up its distance.
     * @param name The variable's name.
     */
    const Value &lookUpVariable(const void *node, const Token &name);

    /// Resolved locals: node address -> how many scopes outward the variable is.
    /// Any variable use not in this map is a global.
    std::unordered_map<const void *, int> locals_;

    int callDepth_ = 0; ///< How many calls are currently running.

    /// The outermost scope: top-level variables, functions and the native functions.
    std::shared_ptr<Environment> globals_ = std::make_shared<Environment>();

    /// The current scope. Starts as the global scope; blocks and calls temporarily replace it.
    std::shared_ptr<Environment> environment_ = globals_;
    bool hadRuntimeError_ = false; ///< Set once a runtime error is reported.
};
