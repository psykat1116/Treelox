/**
 * @file Callable.hpp
 * @brief The interface for anything that can be called with `()` (book 10.1.2).
 */
#pragma once

#include "common/Value.hpp"

#include <string>
#include <vector>

class Interpreter;

/**
 * @brief Something Lox code can call: a user-defined function or a native one.
 *
 * The interpreter evaluates the callee and the arguments, checks that the
 * number of arguments equals arity(), then calls call().
 */
class Callable
{
public:
    virtual ~Callable() = default;

    /**
     * @brief The number of arguments this callable expects.
     */
    virtual int arity() const = 0;

    /**
     * @brief Runs the callable.
     * @param interpreter The interpreter, for running a function's body.
     * @param arguments   The evaluated arguments; there are exactly arity() of them.
     * @return The call's result (`nil` if a function returns nothing).
     */
    virtual Value call(Interpreter &interpreter, std::vector<Value> arguments) = 0;

    /**
     * @brief How the value prints, e.g. `<fn add>` or `<native fn>`.
     */
    virtual std::string toString() const = 0;
};
