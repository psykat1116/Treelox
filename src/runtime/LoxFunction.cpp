/**
 * @file LoxFunction.cpp
 * @brief Implementation of LoxFunction. See LoxFunction.hpp for the documentation of each member.
 */
#include "runtime/LoxFunction.hpp"
#include "interpreter/Interpreter.hpp"

LoxFunction::LoxFunction(const FunctionStmt *declaration, std::shared_ptr<Environment> closure, bool isInitializer)
    : declaration_(declaration), closure_(std::move(closure)), isInitializer_(isInitializer) {}

std::shared_ptr<LoxFunction> LoxFunction::bind(InstancePtr instance) const
{
    // A tiny scope holding only `this`, between the method's closure and the
    // scope each call will create. The Resolver puts `this` at the same place.
    auto environment = std::make_shared<Environment>(closure_);
    environment->define("this", std::move(instance));
    return std::make_shared<LoxFunction>(declaration_, environment, isInitializer_);
}

int LoxFunction::arity() const
{
    return static_cast<int>(declaration_->params.size());
}

Value LoxFunction::call(Interpreter &interpreter, std::vector<Value> arguments)
{
    // A fresh environment per call, so recursive calls each get their own
    // parameters. Its parent is the closure, not the caller's environment:
    // that is what makes scope lexical.
    auto environment = std::make_shared<Environment>(closure_);
    for (std::size_t i = 0; i < declaration_->params.size(); i++)
        environment->define(declaration_->params[i].lexeme, std::move(arguments[i]));

    try
    {
        interpreter.executeBlock(declaration_->body, environment);
    }
    catch (ReturnSignal &signal)
    {
        // `return;` in an initializer still gives back the instance.
        if (isInitializer_)
            return closure_->getAt(0, "this");

        // A `return` somewhere in the body unwound to here.
        return std::move(signal.value);
    }

    // Calling init() again directly, e.g. `obj.init()`, also returns `this`.
    if (isInitializer_)
        return closure_->getAt(0, "this");

    return Nil{}; // the body ended without a `return`
}

std::string LoxFunction::toString() const
{
    return "<fn " + declaration_->name.lexeme + ">";
}
