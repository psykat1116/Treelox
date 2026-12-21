/**
 * @file Environment.cpp
 * @brief Implementation of Environment. See Environment.hpp for the documentation of each member.
 */
#include "interpreter/Environment.hpp"

#include "interpreter/RuntimeError.hpp"

Environment::Environment(std::shared_ptr<Environment> enclosing)
    : enclosing_(std::move(enclosing)) {}

void Environment::define(const std::string &name, Value value)
{
    values_[name] = std::move(value); // inserts, or overwrites a redefinition
}

void Environment::assign(const Token &name, Value value)
{
    auto it = values_.find(name.lexeme);
    if (it != values_.end())
    {
        it->second = std::move(value);
        return;
    }

    if (enclosing_) // not in this scope: try the surrounding one
    {
        enclosing_->assign(name, std::move(value));
        return;
    }

    throw RuntimeError(name, "Undefined variable '" + name.lexeme + "'.");
}

const Value &Environment::get(const Token &name) const
{
    auto it = values_.find(name.lexeme);
    if (it != values_.end())
        return it->second;

    if (enclosing_) // not in this scope: try the surrounding one
        return enclosing_->get(name);

    // A runtime error, not a syntax error: the code may be valid but never run,
    // e.g. inside a function that is never called.
    throw RuntimeError(name, "Undefined variable '" + name.lexeme + "'.");
}

Environment &Environment::ancestor(int distance)
{
    Environment *environment = this;
    for (int i = 0; i < distance; i++)
        environment = environment->enclosing_.get();
    return *environment;
}

const Value &Environment::getAt(int distance, const std::string &name)
{
    // The resolver guarantees the variable exists at this distance.
    return ancestor(distance).values_.at(name);
}

void Environment::assignAt(int distance, const std::string &name, Value value)
{
    ancestor(distance).values_[name] = std::move(value);
}
