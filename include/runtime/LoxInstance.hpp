/**
 * @file LoxInstance.hpp
 * @brief Objects created by calling a class (book 12.4).
 */
#pragma once

#include "lexer/Token.hpp"
#include "common/Value.hpp"

#include <memory>
#include <string>
#include <unordered_map>

class LoxClass;

/**
 * @brief An object: its class plus its own fields.
 *
 * Fields are created by assigning to them (`obj.x = 1;`); there is no
 * declaration. Reading `obj.name` finds a field first, then a method of the
 * class, which comes back bound to this instance.
 */
class LoxInstance : public std::enable_shared_from_this<LoxInstance>
{
public:
    /**
     * @brief Creates an instance with no fields.
     * @param klass Its class.
     */
    explicit LoxInstance(std::shared_ptr<LoxClass> klass);

    /**
     * @brief Reads a property: a field, or else a method bound to this instance.
     * @param name The property name token (for the error's line number).
     * @return The field's value, or the bound method.
     * @throws RuntimeError `Undefined property 'name'.` if neither exists.
     */
    Value get(const Token &name);

    /**
     * @brief Creates or overwrites a field.
     * @param name  The field name token.
     * @param value The new value.
     */
    void set(const Token &name, Value value);

    /** @brief `<ClassName> instance`, e.g. `Point instance`. */
    std::string toString() const;

private:
    std::shared_ptr<LoxClass> klass_;               ///< The instance's class (`class` is a C++ keyword).
    std::unordered_map<std::string, Value> fields_; ///< Field name -> value.
};
