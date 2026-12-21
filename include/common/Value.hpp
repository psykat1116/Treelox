/**
 * @file Value.hpp
 * @brief Lox runtime values: nil, booleans, numbers, strings, callables and instances.
 */
#pragma once

#include <memory>
#include <string>
#include <variant>

class Callable;
class LoxInstance;

/// Lox's `nil`. An alias for std::monostate so it reads clearly in code.
using Nil = std::monostate;

/// A function or class value. Shared, because several variables can hold the same one.
using CallablePtr = std::shared_ptr<Callable>;

/// An object created from a class. Shared, because several variables can refer to the same object.
using InstancePtr = std::shared_ptr<LoxInstance>;

/**
 * @brief A Lox runtime value: `nil`, a boolean, a number, a string, a callable or an instance.
 *
 * Comparing two Values with `==` gives Lox equality: different types are never
 * equal, and two callables or instances are equal only if they are the same object.
 */
using Value = std::variant<Nil, bool, double, std::string, CallablePtr, InstancePtr>;
