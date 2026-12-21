/**
 * @file LoxClass.hpp
 * @brief Classes declared with `class` (book 12.3).
 */
#pragma once

#include "runtime/Callable.hpp"
#include "runtime/LoxFunction.hpp"

#include <memory>
#include <string>
#include <unordered_map>

/**
 * @brief A class: a name, an optional superclass, and its methods. Calling it creates an instance.
 *
 * `Point(1, 2)` creates a new LoxInstance and, if the class has an `init`
 * method, runs it with the arguments. So the class's arity is `init`'s arity,
 * or 0 without an `init`.
 */
class LoxClass : public Callable, public std::enable_shared_from_this<LoxClass>
{
public:
    /**
     * @brief Creates a class.
     * @param name       The class name.
     * @param superclass The class it inherits from, or `nullptr`.
     * @param methods    The methods, by name. Unbound: `this` is supplied per instance.
     */
    LoxClass(std::string name, std::shared_ptr<LoxClass> superclass,
             std::unordered_map<std::string, std::shared_ptr<LoxFunction>> methods);

    /**
     * @brief Looks up a method in this class, then in its superclass chain.
     *
     * A method declared here overrides one with the same name in a superclass.
     * @param name The method name.
     * @return The unbound method, or `nullptr` if there is none.
     */
    std::shared_ptr<LoxFunction> findMethod(const std::string &name) const;

    /** @brief `init`'s number of parameters, or 0 if the class has no `init`. */
    int arity() const override;

    /**
     * @brief Creates an instance and runs `init` on it, if there is one.
     * @return The new instance.
     */
    Value call(Interpreter &interpreter, std::vector<Value> arguments) override;

    /** @brief The class name, e.g. `Point`. */
    std::string toString() const override;

    /** @brief The class name. */
    const std::string &name() const { return name_; }

private:
    std::string name_;                                                      ///< The class name.
    std::shared_ptr<LoxClass> superclass_;                                  ///< The class inherited from, or `nullptr`.
    std::unordered_map<std::string, std::shared_ptr<LoxFunction>> methods_; ///< Methods declared in this class, by name.
};
