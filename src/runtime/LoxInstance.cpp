/**
 * @file LoxInstance.cpp
 * @brief Implementation of LoxInstance. See LoxInstance.hpp for the documentation of each member.
 */
#include "runtime/LoxInstance.hpp"

#include "runtime/LoxClass.hpp"
#include "interpreter/RuntimeError.hpp"

LoxInstance::LoxInstance(std::shared_ptr<LoxClass> klass) : klass_(std::move(klass)) {}

Value LoxInstance::get(const Token &name)
{
    // Fields shadow methods (book 12.5).
    auto it = fields_.find(name.lexeme);
    if (it != fields_.end())
        return it->second;

    // A method comes back bound: `this` inside it will mean this instance,
    // even if the method is stored in a variable and called later.
    if (std::shared_ptr<LoxFunction> method = klass_->findMethod(name.lexeme))
        return CallablePtr(method->bind(shared_from_this()));

    throw RuntimeError(name, "Undefined property '" + name.lexeme + "'.");
}

void LoxInstance::set(const Token &name, Value value)
{
    fields_[name.lexeme] = std::move(value);
}

std::string LoxInstance::toString() const
{
    return klass_->name() + " instance";
}
