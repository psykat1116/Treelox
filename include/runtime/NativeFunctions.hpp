/**
 * @file NativeFunctions.hpp
 * @brief Functions built into the interpreter, written in C++ (book 10.2).
 */
#pragma once

#include "runtime/Callable.hpp"
#include "interpreter/Environment.hpp"

/**
 * @brief `clock()`: seconds since the Unix epoch, as a number with a fractional part.
 *
 * Useful for timing code: call it twice and subtract.
 */
class ClockFunction : public Callable
{
public:
    /** @brief Takes no arguments. */
    int arity() const override { return 0; }

    /** @brief Returns the current time in seconds. */
    Value call(Interpreter &interpreter, std::vector<Value> arguments) override;

    /** @brief `<native fn>` */
    std::string toString() const override { return "<native fn>"; }
};

/**
 * @brief Adds every native function to the global environment.
 * @param globals The interpreter's global scope.
 */
void defineNativeFunctions(Environment &globals);
