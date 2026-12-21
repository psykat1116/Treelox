/**
 * @file AstPrinter.cpp
 * @brief Implementation of AstPrinter. See AstPrinter.hpp for the documentation of each member.
 */
#include "ast/AstPrinter.hpp"

std::string AstPrinter::print(const Expr &expr) const
{
    // Calls the operator() overload that matches the node's actual type.
    return std::visit(*this, expr.node);
}

std::string AstPrinter::operator()(const LiteralExpr &expr) const
{
    const Value &value = expr.value;

    if (std::holds_alternative<Nil>(value))
        return "nil";
    if (const bool *b = std::get_if<bool>(&value))
        return *b ? "true" : "false";
    if (const double *number = std::get_if<double>(&value))
        return formatNumber(*number);
    return std::get<std::string>(value);
}

std::string AstPrinter::operator()(const GroupingExpr &expr) const
{
    return parenthesize("group", {expr.expression.get()});
}

std::string AstPrinter::operator()(const UnaryExpr &expr) const
{
    return parenthesize(expr.op.lexeme, {expr.right.get()});
}

std::string AstPrinter::operator()(const BinaryExpr &expr) const
{
    return parenthesize(expr.op.lexeme, {expr.left.get(), expr.right.get()});
}

std::string AstPrinter::operator()(const VariableExpr &expr) const
{
    return expr.name.lexeme;
}

std::string AstPrinter::operator()(const AssignExpr &expr) const
{
    return "(= " + expr.name.lexeme + " " + print(*expr.value) + ")";
}

std::string AstPrinter::operator()(const LogicalExpr &expr) const
{
    return parenthesize(expr.op.lexeme, {expr.left.get(), expr.right.get()});
}

std::string AstPrinter::operator()(const CallExpr &expr) const
{
    std::string out = "(call " + print(*expr.callee);
    for (const ExprPtr &argument : expr.arguments)
        out += " " + print(*argument);
    return out + ")";
}

std::string AstPrinter::operator()(const GetExpr &expr) const
{
    return "(. " + print(*expr.object) + " " + expr.name.lexeme + ")";
}

std::string AstPrinter::operator()(const SetExpr &expr) const
{
    return "(= (. " + print(*expr.object) + " " + expr.name.lexeme + ") " + print(*expr.value) + ")";
}

std::string AstPrinter::operator()(const ThisExpr &) const
{
    return "this";
}

std::string AstPrinter::operator()(const SuperExpr &expr) const
{
    return "(super " + expr.method.lexeme + ")";
}

std::string AstPrinter::parenthesize(const std::string &name, std::initializer_list<const Expr *> parts) const
{
    std::string out = "(" + name;
    for (const Expr *part : parts)
        out += " " + print(*part);
    out += ")";
    
    return out;
}
