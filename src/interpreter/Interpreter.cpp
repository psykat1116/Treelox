/**
 * @file Interpreter.cpp
 * @brief Implementation of the Interpreter. See Interpreter.hpp for the documentation of each member.
 */
#include "interpreter/Interpreter.hpp"

#include "runtime/LoxClass.hpp"
#include "runtime/LoxFunction.hpp"
#include "runtime/LoxInstance.hpp"
#include "runtime/NativeFunctions.hpp"

#include <cmath>
#include <iostream>

// ---------------------------------------------------------------------------
// Helpers (book 7.2)
// ---------------------------------------------------------------------------

/**
 * @brief Lox truthiness: `nil` and `false` are falsey, everything else is truthy.
 *
 * So `0`, `""` and `"false"` are all truthy.
 */
static bool isTruthy(const Value &value)
{
    if (std::holds_alternative<Nil>(value))
        return false;
    if (const bool *b = std::get_if<bool>(&value))
        return *b;
    return true;
}

/**
 * @brief Lox equality: values of different types are never equal; `nil == nil` is true.
 *
 * std::variant's `==` does exactly this: it first compares which type each
 * side holds, then the values.
 */
static bool isEqual(const Value &a, const Value &b)
{
    return a == b;
}

/**
 * @brief Returns the number in @p operand, or throws if it is not a number.
 * @param op      The operator, for the error's line number.
 * @param operand The value to check.
 * @throws RuntimeError `Operand must be a number.`
 */
static double numberOperand(const Token &op, const Value &operand)
{
    if (const double *number = std::get_if<double>(&operand))
        return *number;
    throw RuntimeError(op, "Operand must be a number.");
}

/**
 * @brief Throws unless both operands are numbers.
 * @param op The operator, for the error's line number.
 * @throws RuntimeError `Operands must be numbers.`
 */
static void checkNumberOperands(const Token &op, const Value &left, const Value &right)
{
    if (std::holds_alternative<double>(left) && std::holds_alternative<double>(right))
        return;
    throw RuntimeError(op, "Operands must be numbers.");
}

// ---------------------------------------------------------------------------
// Entry points
// ---------------------------------------------------------------------------

Interpreter::Interpreter()
{
    defineNativeFunctions(*globals_);
}

void Interpreter::interpret(const Expr &expr)
{
    try
    {
        Value value = evaluate(expr);
        std::cout << stringify(value) << std::endl;
    }
    catch (const RuntimeError &error)
    {
        // Book format: the message, then the line on its own line.
        std::cerr << error.what() << "\n[line " << error.token.line << "]" << std::endl;
        hadRuntimeError_ = true;
    }
}

void Interpreter::interpret(const Program &program)
{
    try
    {
        for (const StmtPtr &stmt : program)
            execute(*stmt);
    }
    catch (const RuntimeError &error)
    {
        std::cerr << error.what() << "\n[line " << error.token.line << "]" << std::endl;
        hadRuntimeError_ = true;
    }
}

void Interpreter::execute(const Stmt &stmt)
{
    // Calls the operator() overload that matches the statement's type.
    std::visit(*this, stmt.node);
}

void Interpreter::executeBlock(const std::vector<StmtPtr> &statements, std::shared_ptr<Environment> environment)
{
    // Restores the previous scope when this function exits, whether normally or
    // because a RuntimeError is thrown (the book uses try/finally for this).
    struct ScopeGuard
    {
        std::shared_ptr<Environment> &current;
        std::shared_ptr<Environment> previous;
        ~ScopeGuard() { current = std::move(previous); }
    } guard{environment_, environment_};

    environment_ = std::move(environment);
    for (const StmtPtr &stmt : statements)
        execute(*stmt);
}

Value Interpreter::evaluate(const Expr &expr)
{
    // Calls the operator() overload that matches the node's actual type.
    return std::visit(*this, expr.node);
}

// ---------------------------------------------------------------------------
// Visitor cases (book 7.2)
// ---------------------------------------------------------------------------

Value Interpreter::operator()(const LiteralExpr &expr)
{
    return expr.value;
}

Value Interpreter::operator()(const GroupingExpr &expr)
{
    return evaluate(*expr.expression);
}

Value Interpreter::operator()(const UnaryExpr &expr)
{
    Value right = evaluate(*expr.right); // operand first (post-order)

    switch (expr.op.type)
    {
    case TokenType::MINUS:
        return -numberOperand(expr.op, right);
    case TokenType::BANG:
        return !isTruthy(right);
    default:
        break;
    }
    return Nil{}; // unreachable: the parser only makes unary - and !
}

Value Interpreter::operator()(const VariableExpr &expr)
{
    return lookUpVariable(&expr, expr.name);
}

const Value &Interpreter::lookUpVariable(const void *node, const Token &name)
{
    auto it = locals_.find(node);
    if (it != locals_.end())
        return environment_->getAt(it->second, name.lexeme); // local: go straight to its scope

    return globals_->get(name); // global: throws "Undefined variable" if missing
}

void Interpreter::resolve(const void *node, int depth)
{
    locals_[node] = depth;
}

Value Interpreter::operator()(const AssignExpr &expr)
{
    Value value = evaluate(*expr.value);

    auto it = locals_.find(&expr);
    if (it != locals_.end())
        environment_->assignAt(it->second, expr.name.lexeme, value); // local
    else
        globals_->assign(expr.name, value); // global: throws "Undefined variable" if not declared

    return value;                          // assignment is an expression: `print a = 2;` prints 2
}

Value Interpreter::operator()(const LogicalExpr &expr)
{
    Value left = evaluate(*expr.left);

    // Short-circuit: stop as soon as the left operand decides the answer.
    if (expr.op.type == TokenType::OR)
    {
        if (isTruthy(left)) // true or ... is already true
            return left;
    }
    else // AND
    {
        if (!isTruthy(left)) // false and ... is already false
            return left;
    }

    return evaluate(*expr.right);
}

Value Interpreter::operator()(const GetExpr &expr)
{
    Value object = evaluate(*expr.object);
    if (const InstancePtr *instance = std::get_if<InstancePtr>(&object))
        return (*instance)->get(expr.name);

    throw RuntimeError(expr.name, "Only instances have properties.");
}

Value Interpreter::operator()(const SetExpr &expr)
{
    Value object = evaluate(*expr.object);
    const InstancePtr *instance = std::get_if<InstancePtr>(&object);
    if (!instance)
        throw RuntimeError(expr.name, "Only instances have fields.");

    Value value = evaluate(*expr.value);
    (*instance)->set(expr.name, value);
    return value; // like variable assignment, `print a.x = 1;` prints 1
}

Value Interpreter::operator()(const ThisExpr &expr)
{
    return lookUpVariable(&expr, expr.keyword); // resolved like a variable named "this"
}

Value Interpreter::operator()(const SuperExpr &expr)
{
    // The Resolver placed `super` `distance` scopes out. `this` is always in the
    // scope just inside it (the one LoxFunction::bind() creates), one step closer.
    int distance = locals_.at(&expr);
    auto superclass = std::static_pointer_cast<LoxClass>(std::get<CallablePtr>(environment_->getAt(distance, "super")));
    InstancePtr object = std::get<InstancePtr>(environment_->getAt(distance - 1, "this"));

    std::shared_ptr<LoxFunction> method = superclass->findMethod(expr.method.lexeme);
    if (!method)
        throw RuntimeError(expr.method, "Undefined property '" + expr.method.lexeme + "'.");

    return CallablePtr(method->bind(object));
}

Value Interpreter::operator()(const CallExpr &expr)
{
    Value callee = evaluate(*expr.callee);

    std::vector<Value> arguments;
    for (const ExprPtr &argument : expr.arguments)
        arguments.push_back(evaluate(*argument));

    // Only functions can be called: "hello"() or 1() is an error.
    const CallablePtr *function = std::get_if<CallablePtr>(&callee);
    if (!function)
        throw RuntimeError(expr.paren, "Can only call functions and classes.");

    Callable &callable = **function;
    if (static_cast<int>(arguments.size()) != callable.arity())
        throw RuntimeError(expr.paren, "Expected " + std::to_string(callable.arity()) + " arguments but got " +
                                           std::to_string(arguments.size()) + ".");

    // Guard against runaway recursion crashing the C++ stack.
    if (callDepth_ >= kMaxCallDepth)
        throw RuntimeError(expr.paren, "Stack overflow.");

    struct DepthGuard
    {
        int &depth;
        ~DepthGuard() { depth--; } // also runs when a RuntimeError or ReturnSignal passes through
    } guard{++callDepth_};

    return callable.call(*this, std::move(arguments));
}

Value Interpreter::operator()(const BinaryExpr &expr)
{
    // Lox evaluates the left operand, then the right, then applies the operator.
    Value left = evaluate(*expr.left);
    Value right = evaluate(*expr.right);

    const Token &op = expr.op;
    switch (op.type)
    {
    // Equality: any types
    case TokenType::EQUAL_EQUAL:
        return isEqual(left, right);
    case TokenType::BANG_EQUAL:
        return !isEqual(left, right);

    // '+' is overloaded: numbers add, strings join
    case TokenType::PLUS:
        if (std::holds_alternative<double>(left) && std::holds_alternative<double>(right))
            return std::get<double>(left) + std::get<double>(right);
        if (std::holds_alternative<std::string>(left) && std::holds_alternative<std::string>(right))
            return std::get<std::string>(left) + std::get<std::string>(right);
        throw RuntimeError(op, "Operands must be two numbers or two strings.");

    default:
        break;
    }

    // Everything else needs two numbers.
    checkNumberOperands(op, left, right);
    double a = std::get<double>(left);
    double b = std::get<double>(right);

    switch (op.type)
    {
    case TokenType::MINUS:         return a - b;
    case TokenType::STAR:          return a * b;
    case TokenType::SLASH:         return a / b; // x / 0 gives infinity, as in the book's Java version
    case TokenType::GREATER:       return a > b;
    case TokenType::GREATER_EQUAL: return a >= b;
    case TokenType::LESS:          return a < b;
    case TokenType::LESS_EQUAL:    return a <= b;
    default:
        break;
    }
    return Nil{}; // unreachable: the parser only makes the operators above
}

// ---------------------------------------------------------------------------
// Statements (book 8.1)
// ---------------------------------------------------------------------------

void Interpreter::operator()(const ExpressionStmt &stmt)
{
    evaluate(*stmt.expression); // value discarded: only side effects matter
}

void Interpreter::operator()(const PrintStmt &stmt)
{
    Value value = evaluate(*stmt.expression);
    std::cout << stringify(value) << std::endl;
}

void Interpreter::operator()(const VarStmt &stmt)
{
    // `var a;` without an initializer means `var a = nil;`
    Value value = Nil{};
    if (stmt.initializer)
        value = evaluate(*stmt.initializer);

    environment_->define(stmt.name.lexeme, std::move(value));
}

void Interpreter::operator()(const BlockStmt &stmt)
{
    // A new scope whose parent is the current one: inner code can still see
    // outer variables, but its own variables vanish when the block ends.
    executeBlock(stmt.statements, std::make_shared<Environment>(environment_));
}

void Interpreter::operator()(const IfStmt &stmt)
{
    if (isTruthy(evaluate(*stmt.condition)))
        execute(*stmt.thenBranch);
    else if (stmt.elseBranch)
        execute(*stmt.elseBranch);
}

void Interpreter::operator()(const WhileStmt &stmt)
{
    // The Lox loop is the C++ loop: each iteration re-evaluates the condition.
    while (isTruthy(evaluate(*stmt.condition)))
        execute(*stmt.body);
}

void Interpreter::operator()(const ClassStmt &stmt)
{
    // The superclass expression must evaluate to a class (not a function, number, ...).
    std::shared_ptr<LoxClass> superclass = nullptr;
    if (stmt.superclass)
    {
        Value value = evaluate(*stmt.superclass);
        if (const CallablePtr *callable = std::get_if<CallablePtr>(&value))
            superclass = std::dynamic_pointer_cast<LoxClass>(*callable);

        if (!superclass)
            throw RuntimeError(std::get<VariableExpr>(stmt.superclass->node).name, "Superclass must be a class.");
    }

    // Define the name first so methods can refer to the class (book 12.3).
    environment_->define(stmt.name.lexeme, Nil{});

    // For a subclass, the methods' closure gets an extra scope holding `super`
    // (book 13.3.2). The Resolver created the matching scope.
    std::shared_ptr<Environment> enclosing = environment_;
    if (superclass)
    {
        environment_ = std::make_shared<Environment>(environment_);
        environment_->define("super", CallablePtr(superclass));
    }

    std::unordered_map<std::string, std::shared_ptr<LoxFunction>> methods;
    for (const FunctionStmt &method : stmt.methods)
    {
        bool isInitializer = method.name.lexeme == "init";
        methods[method.name.lexeme] = std::make_shared<LoxFunction>(&method, environment_, isInitializer);
    }

    auto klass = std::make_shared<LoxClass>(stmt.name.lexeme, superclass, std::move(methods));

    environment_ = enclosing; // leave the `super` scope
    environment_->assign(stmt.name, CallablePtr(klass));
}

void Interpreter::operator()(const FunctionStmt &stmt)
{
    // Capture the *current* environment as the closure: the function will
    // see the variables that surround its declaration, wherever it is called.
    auto function = std::make_shared<LoxFunction>(&stmt, environment_);
    environment_->define(stmt.name.lexeme, function);
}

void Interpreter::operator()(const ReturnStmt &stmt)
{
    Value value = Nil{};
    if (stmt.value)
        value = evaluate(*stmt.value);

    // Unwinds through every enclosing block and loop up to LoxFunction::call().
    // The ScopeGuards in executeBlock() restore the environment on the way out.
    throw ReturnSignal{std::move(value)};
}

// ---------------------------------------------------------------------------
// Printing values (book 7.4)
// ---------------------------------------------------------------------------

std::string Interpreter::stringify(const Value &value)
{
    if (std::holds_alternative<Nil>(value))
        return "nil";
    if (const bool *b = std::get_if<bool>(&value))
        return *b ? "true" : "false";
    if (const double *number = std::get_if<double>(&value))
    {
        // Spelled like Java's Double.toString, which the book's output uses.
        if (std::isnan(*number))
            return "NaN";
        if (std::isinf(*number))
            return *number > 0 ? "Infinity" : "-Infinity";

        // formatNumber gives "5.0" for whole numbers; Lox prints "5".
        std::string text = formatNumber(*number);
        if (text.ends_with(".0"))
            text.resize(text.size() - 2);
        return text;
    }
    if (const CallablePtr *function = std::get_if<CallablePtr>(&value))
        return (*function)->toString();
    if (const InstancePtr *instance = std::get_if<InstancePtr>(&value))
        return (*instance)->toString();
    return std::get<std::string>(value);
}
