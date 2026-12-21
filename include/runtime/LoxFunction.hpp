/**
 * @file LoxFunction.hpp
 * @brief Functions declared in Lox code with `fun` (book 10.4).
 */
#pragma once

#include "runtime/Callable.hpp"
#include "interpreter/Environment.hpp"
#include "ast/Stmt.hpp"

#include <memory>
#include <string>
#include <vector>

/**
 * @brief A function declared with `fun`, together with its closure.
 *
 * The closure is the environment that was current where the function was
 * declared. Each call runs the body in a new environment whose parent is the
 * closure, so the body can see the variables around its declaration even
 * after that scope has ended.
 *
 * Holds a pointer to its declaration in the syntax tree, which must outlive
 * the function. The tree is owned by main() and lives until the program ends.
 */
class LoxFunction : public Callable
{
public:
    /**
     * @brief Creates a function value.
     * @param declaration   The `fun` declaration or method (name, parameters, body).
     * @param closure       The environment where it was declared.
     * @param isInitializer `true` for a class's `init` method, which always returns `this`.
     */
    LoxFunction(const FunctionStmt *declaration, std::shared_ptr<Environment> closure, bool isInitializer = false);

    /**
     * @brief Makes a copy of this method with `this` bound to @p instance.
     *
     * The copy's closure is a new environment holding `this`, whose parent is
     * the method's original closure.
     *
     * @param instance The object the method was accessed on.
     * @return The bound method.
     */
    std::shared_ptr<LoxFunction> bind(InstancePtr instance) const;

    /** @brief The number of parameters. */
    int arity() const override;

    /**
     * @brief Binds the arguments to the parameters and runs the body.
     * @return The value of the `return` statement that ended the call, or `nil`.
     * An initializer always returns `this`.
     * @throws RuntimeError if the body fails.
     */
    Value call(Interpreter &interpreter, std::vector<Value> arguments) override;

    /** @brief `<fn name>` */
    std::string toString() const override;

private:
    const FunctionStmt *declaration_;      ///< Name, parameters and body.
    std::shared_ptr<Environment> closure_; ///< The scope the function was declared in.
    bool isInitializer_;                   ///< `true` for an `init` method.
};
