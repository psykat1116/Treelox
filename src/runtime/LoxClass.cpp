/**
 * @file LoxClass.cpp
 * @brief Implementation of LoxClass. See LoxClass.hpp for the documentation of each member.
 */
#include "runtime/LoxClass.hpp"

#include "runtime/LoxInstance.hpp"

LoxClass::LoxClass(std::string name, std::shared_ptr<LoxClass> superclass,
                   std::unordered_map<std::string, std::shared_ptr<LoxFunction>> methods)
    : name_(std::move(name)), superclass_(std::move(superclass)), methods_(std::move(methods)) {}

std::shared_ptr<LoxFunction> LoxClass::findMethod(const std::string &name) const
{
    auto it = methods_.find(name);
    if (it != methods_.end())
        return it->second; // declared here: overrides any inherited one

    if (superclass_)
        return superclass_->findMethod(name); // inherited (book 13.2)

    return nullptr;
}

int LoxClass::arity() const
{
    std::shared_ptr<LoxFunction> initializer = findMethod("init");
    return initializer ? initializer->arity() : 0;
}

Value LoxClass::call(Interpreter &interpreter, std::vector<Value> arguments)
{
    auto instance = std::make_shared<LoxInstance>(shared_from_this());

    // Run the initializer with `this` bound to the new instance (book 12.7).
    if (std::shared_ptr<LoxFunction> initializer = findMethod("init"))
        initializer->bind(instance)->call(interpreter, std::move(arguments));

    return instance;
}

std::string LoxClass::toString() const
{
    return name_;
}
