/**
 * @file Environment.hpp
 * @brief Storage for variables: maps each variable name to its value (book 8.3).
 */
#pragma once

#include "ast/Expr.hpp"
#include "lexer/Token.hpp"

#include <memory>
#include <string>
#include <unordered_map>

/**
 * @brief Holds the variables that are currently defined, by name.
 *
 * `var a = 1;` calls define("a", 1). Reading `a` calls get(), which finds
 * the value by name.
 *
 * Environments form a chain, one per scope. The global environment has no
 * parent; each block gets a new environment whose parent ("enclosing") is
 * the scope around it. define() always works on this scope only, while
 * get() and assign() look here first, then walk outward through the parents.
 */
class Environment
{
public:
    /**
     * @brief Creates an environment.
     * @param enclosing The surrounding scope, or `nullptr` for the global scope.
     */
    explicit Environment(std::shared_ptr<Environment> enclosing = nullptr);

    /**
     * @brief Creates a variable, or replaces it if one with that name exists.
     *
     * Only touches this scope, so a variable inside a block can have the same
     * name as one outside it (shadowing). Redefining in the same scope is
     * allowed, so `var a = 1; var a = 2;` is fine and `a` becomes 2.
     *
     * @param name  The variable's name.
     * @param value Its initial value (`nil` if the declaration had no initializer).
     */
    void define(const std::string &name, Value value);

    /**
     * @brief Changes the value of an existing variable.
     *
     * Unlike define(), this never creates a variable: assigning to one that
     * was never declared is an error. Searches this scope, then the
     * enclosing ones, and changes the first match.
     *
     * @param name  The variable's name token (used for the error's line number).
     * @param value The new value.
     * @throws RuntimeError `Undefined variable 'name'.` if it was never defined.
     */
    void assign(const Token &name, Value value);

    /**
     * @brief Looks up a variable's current value, searching this scope then the enclosing ones.
     * @param name The variable's name token (used for the error's line number).
     * @return The value.
     * @throws RuntimeError `Undefined variable 'name'.` if it was never defined.
     */
    const Value &get(const Token &name) const;

    /**
     * @brief Reads a variable from the scope exactly @p distance steps outward.
     *
     * Used for variables the Resolver has resolved, so it doesn't search: the
     * variable is known to be there.
     *
     * @param distance 0 for this scope, 1 for its parent, and so on.
     * @param name     The variable's name.
     */
    const Value &getAt(int distance, const std::string &name);

    /**
     * @brief Assigns to a variable in the scope exactly @p distance steps outward.
     * @param distance 0 for this scope, 1 for its parent, and so on.
     * @param name     The variable's name.
     * @param value    The new value.
     */
    void assignAt(int distance, const std::string &name, Value value);

private:
    /** @brief The environment @p distance steps outward along the chain. */
    Environment &ancestor(int distance);

    std::unordered_map<std::string, Value> values_; ///< This scope's variables: name -> current value.
    std::shared_ptr<Environment> enclosing_;        ///< The surrounding scope; `nullptr` for globals.
};
