/**
 * @file Resolver.cpp
 * @brief Implementation of the Resolver. See Resolver.hpp for the documentation of each member.
 */
#include "resolver/Resolver.hpp"

#include "common/ErrorReporter.hpp"
#include "interpreter/Interpreter.hpp"

Resolver::Resolver(Interpreter &interpreter) : interpreter_(interpreter) {}

// ---------------------------------------------------------------------------
// Entry points and dispatch
// ---------------------------------------------------------------------------

void Resolver::resolve(const std::vector<StmtPtr> &statements)
{
    for (const StmtPtr &stmt : statements)
        resolve(*stmt);
}

void Resolver::resolve(const Stmt &stmt)
{
    std::visit(*this, stmt.node);
}

void Resolver::resolve(const Expr &expr)
{
    std::visit(*this, expr.node);
}

// ---------------------------------------------------------------------------
// The interesting cases: they create scopes or bind names (book 11.3)
// ---------------------------------------------------------------------------

void Resolver::operator()(const BlockStmt &stmt)
{
    beginScope();
    resolve(stmt.statements);
    endScope();
}

void Resolver::operator()(const VarStmt &stmt)
{
    // Split in two steps so the initializer can tell when it mentions the
    // variable being declared: in `var a = a;` the name is declared but not ready.
    declare(stmt.name);
    if (stmt.initializer)
        resolve(*stmt.initializer);
    define(stmt.name);
}

void Resolver::operator()(const VariableExpr &expr)
{
    if (!scopes_.empty())
    {
        auto it = scopes_.back().find(expr.name.lexeme);
        if (it != scopes_.back().end() && it->second == false)
            error(expr.name, "Can't read local variable in its own initializer.");
    }

    resolveLocal(&expr, expr.name);
}

void Resolver::operator()(const AssignExpr &expr)
{
    resolve(*expr.value);           // the value may itself use variables
    resolveLocal(&expr, expr.name); // then the variable being assigned
}

void Resolver::operator()(const FunctionStmt &stmt)
{
    // Define the name before resolving the body, so the function can call itself.
    declare(stmt.name);
    define(stmt.name);

    resolveFunction(stmt, FunctionType::FUNCTION);
}

void Resolver::operator()(const ClassStmt &stmt)
{
    ClassType enclosingClass = currentClass_;
    currentClass_ = ClassType::CLASS;

    declare(stmt.name);
    define(stmt.name);

    if (stmt.superclass)
    {
        const Token &superName = std::get<VariableExpr>(stmt.superclass->node).name;
        if (superName.lexeme == stmt.name.lexeme)
            error(superName, "A class can't inherit from itself.");

        currentClass_ = ClassType::SUBCLASS;
        resolve(*stmt.superclass); // the superclass name is an ordinary variable use

        // A scope holding `super`, around the `this` scope. Matches the
        // environment Interpreter::operator()(const ClassStmt&) creates.
        beginScope();
        scopes_.back()["super"] = true;
    }

    // Methods see `this` one scope out from their own scope, which matches the
    // environment LoxFunction::bind() creates at run time.
    beginScope();
    scopes_.back()["this"] = true;

    for (const FunctionStmt &method : stmt.methods)
    {
        FunctionType type = method.name.lexeme == "init" ? FunctionType::INITIALIZER : FunctionType::METHOD;
        resolveFunction(method, type);
    }

    endScope();

    if (stmt.superclass)
        endScope(); // the `super` scope

    currentClass_ = enclosingClass;
}

void Resolver::resolveFunction(const FunctionStmt &function, FunctionType type)
{
    FunctionType enclosingFunction = currentFunction_;
    currentFunction_ = type;

    // Parameters and body share one scope, matching LoxFunction::call().
    beginScope();
    for (const Token &param : function.params)
    {
        declare(param);
        define(param);
    }
    resolve(function.body);
    endScope();

    currentFunction_ = enclosingFunction;
}

// ---------------------------------------------------------------------------
// The other cases: just visit every child (book 11.3.6)
// ---------------------------------------------------------------------------

void Resolver::operator()(const ExpressionStmt &stmt)
{
    resolve(*stmt.expression);
}

void Resolver::operator()(const IfStmt &stmt)
{
    // Static analysis looks at every path, so both branches are resolved.
    resolve(*stmt.condition);
    resolve(*stmt.thenBranch);
    if (stmt.elseBranch)
        resolve(*stmt.elseBranch);
}

void Resolver::operator()(const PrintStmt &stmt)
{
    resolve(*stmt.expression);
}

void Resolver::operator()(const ReturnStmt &stmt)
{
    if (currentFunction_ == FunctionType::NONE)
        error(stmt.keyword, "Can't return from top-level code.");

    if (stmt.value)
    {
        // `return;` is fine in init (it returns `this`), but a value is not.
        if (currentFunction_ == FunctionType::INITIALIZER)
            error(stmt.keyword, "Can't return a value from an initializer.");

        resolve(*stmt.value);
    }
}

void Resolver::operator()(const WhileStmt &stmt)
{
    resolve(*stmt.condition);
    resolve(*stmt.body); // once, no matter how many times it will run
}

void Resolver::operator()(const BinaryExpr &expr)
{
    resolve(*expr.left);
    resolve(*expr.right);
}

void Resolver::operator()(const CallExpr &expr)
{
    resolve(*expr.callee);
    for (const ExprPtr &argument : expr.arguments)
        resolve(*argument);
}

void Resolver::operator()(const GetExpr &expr)
{
    resolve(*expr.object); // the property name is dynamic: looked up on the instance at run time
}

void Resolver::operator()(const SetExpr &expr)
{
    resolve(*expr.value);
    resolve(*expr.object);
}

void Resolver::operator()(const ThisExpr &expr)
{
    if (currentClass_ == ClassType::NONE)
    {
        error(expr.keyword, "Can't use 'this' outside of a class.");
        return;
    }

    resolveLocal(&expr, expr.keyword); // `this` is resolved like a local variable named "this"
}

void Resolver::operator()(const SuperExpr &expr)
{
    if (currentClass_ == ClassType::NONE)
    {
        error(expr.keyword, "Can't use 'super' outside of a class.");
        return;
    }
    if (currentClass_ != ClassType::SUBCLASS)
    {
        error(expr.keyword, "Can't use 'super' in a class with no superclass.");
        return;
    }

    resolveLocal(&expr, expr.keyword); // resolved like a local variable named "super"
}

void Resolver::operator()(const GroupingExpr &expr)
{
    resolve(*expr.expression);
}

void Resolver::operator()(const LiteralExpr &)
{
    // No variables in a literal.
}

void Resolver::operator()(const LogicalExpr &expr)
{
    // No short-circuiting here: the right side might run, so it must be resolved.
    resolve(*expr.left);
    resolve(*expr.right);
}

void Resolver::operator()(const UnaryExpr &expr)
{
    resolve(*expr.right);
}

// ---------------------------------------------------------------------------
// Scopes
// ---------------------------------------------------------------------------

void Resolver::beginScope()
{
    scopes_.emplace_back();
}

void Resolver::endScope()
{
    scopes_.pop_back();
}

void Resolver::declare(const Token &name)
{
    if (scopes_.empty())
        return; // global: not tracked, and redeclaring is allowed

    auto &scope = scopes_.back();
    if (scope.contains(name.lexeme))
        error(name, "Already a variable with this name in this scope.");

    scope[name.lexeme] = false; // declared, but its initializer isn't finished
}

void Resolver::define(const Token &name)
{
    if (scopes_.empty())
        return;

    scopes_.back()[name.lexeme] = true; // ready to use
}

void Resolver::resolveLocal(const void *node, const Token &name)
{
    // Search from the innermost scope outward. The distance is how many
    // scopes we had to step out of: 0 = innermost, 1 = its parent, ...
    for (std::size_t distance = 0; distance < scopes_.size(); distance++)
    {
        const auto &scope = scopes_[scopes_.size() - 1 - distance];
        if (scope.contains(name.lexeme))
        {
            interpreter_.resolve(node, static_cast<int>(distance));
            return;
        }
    }

    // Not found in any local scope: it is a global (or undefined, which is a
    // runtime error, because a global may be defined later in the program).
}

void Resolver::error(const Token &token, const std::string &message)
{
    reportError(token, message);
    hadError_ = true;
}
