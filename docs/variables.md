# Variables: giving values a name

**In one sentence:** `var a = 3;` puts the value `3` in a box labelled `a`, so
later code can read the box (`print a;`) or put something new in it (`a = 4;`).

This guide matches sections 8.2–8.4 of *Crafting Interpreters*. It comes after
[statements.md](statements.md) and before [scope.md](scope.md).

Files covered:

| File | What it does | Book |
|------|--------------|------|
| [include/ast/Stmt.hpp](../include/ast/Stmt.hpp) (`VarStmt`) | The node for `var` | 8.2.1 |
| [include/ast/Expr.hpp](../include/ast/Expr.hpp) (`VariableExpr`, `AssignExpr`) | Nodes for reading and changing a variable | 8.2.1, 8.4 |
| [src/parser/Parser.cpp](../src/parser/Parser.cpp) (`declaration`, `varDeclaration`, `assignment`, `primary`) | Parsing | 8.2.2, 8.4.1 |
| [include/interpreter/Environment.hpp](../include/interpreter/Environment.hpp), [src/interpreter/Environment.cpp](../src/interpreter/Environment.cpp) | Where the values are kept | 8.3 |
| [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) (`VarStmt`, `VariableExpr`, `AssignExpr` cases) | Running them | 8.3.1 |
| [include/interpreter/RuntimeError.hpp](../include/interpreter/RuntimeError.hpp) | The runtime error type | 7.3 |

---

## 1. The big picture

```
var a = 1 + 2;     VarStmt(name a, init (+ 1 2))    ──▶  environment: { a -> 3 }
print a * 10;      PrintStmt((* a 10))              ──▶  looks up a -> 3, prints 30
```

This adds two new things you can write, and one new thing the interpreter has
to remember:

| | You write | Node | When it runs |
|-|-----------|------|--------------|
| Declare | `var a = 1 + 2;` | `VarStmt` (a **statement**) | saves `a -> 3` |
| Use | `a` | `VariableExpr` (an **expression**) | looks up `a` |
| Memory | | | an `Environment`, a table of name -> value |

---

## 2. Key ideas

### 2.1 Names and values

When you write `var a = "foo";`, you connect the name `a` to the value
`"foo"`. This connection is called a **binding**.

When the program later uses `a`, it's replaced by whatever value `a` is
connected to **at that moment**.

The interpreter keeps all these connections in a table called the
**environment**. It's simply a map from names to values:

```
var a = "foo";   ->   environment.define("a", "foo")
print a;         ->   environment.get(a)  ->  "foo"
```

Every `var` writes into the table, and every use of a variable reads from it.

### 2.2 Declarations and other statements

Statements now come in two kinds:

- **Declarations** create a new name: `var` (and later `fun` and `class`).
- **Other statements** do something: `print`, expression statements (and later
  `if`, `while`, blocks).

Why split them? Because some places allow only the second kind. For example,
`if (x) var y = 1;` is not allowed. (What would `y` even mean after the `if`?)

So the grammar gets a new layer at the top:

```
program     -> declaration* EOF ;
declaration -> varDecl | statement ;
varDecl     -> "var" IDENTIFIER ( "=" expression )? ";" ;
statement   -> exprStmt | printStmt ;            ← unchanged

primary     -> ... | IDENTIFIER ;                 ← a name is now an expression
```

`( "=" expression )?` means the `= value` part is **optional**. `var a;` is
allowed, and then `a` starts out as `nil`.

**Changes later:** `declaration` also gets `funDecl`
([functions.md](functions.md)) and `classDecl` ([classes.md](classes.md)).
The final rules are in [parser.md](parser.md), section 2.4.

---

## 3. Parsing

### 3.1 Declarations

```cpp
StmtPtr Parser::declaration()                 // declaration -> varDecl | statement ;
{
    try {
        if (match({TokenType::VAR}))
            return varDeclaration();
        return statement();
    } catch (const ParseError &) {
        synchronize();                        // error recovery, now at this level
        return nullptr;
    }
}

StmtPtr Parser::varDeclaration()              // varDecl -> "var" IDENTIFIER ( "=" expression )? ";" ;
{
    Token name = consume(TokenType::IDENTIFIER, "Expect variable name.");
    ExprPtr initializer = nullptr;            // ( ... )?  ->  if, and nullptr when absent
    if (match({TokenType::EQUAL}))
        initializer = expression();
    consume(TokenType::SEMICOLON, "Expect ';' after variable declaration.");
    return makeVarStmt(std::move(name), std::move(initializer));
}
```

The "optional" `?` in the grammar becomes an `if` in the code. (Just like
"repeat" `*` becomes a `while`; see [parser.md](parser.md), section 4.1.)

The error recovery from the last guide (`synchronize()`) moved here, into
`declaration()`. If something goes wrong, the parser skips to the next
declaration.

### 3.2 Using a variable

One line in `primary()`:

```cpp
if (match({TokenType::IDENTIFIER}))
    return makeVariable(previous());          // keep the token: name + line number
```

A variable name is a complete value on its own, just like a number. So
`a * 10` is parsed exactly like `3 * 10`.

The node keeps the whole token, not just the name. That way, if something goes
wrong later, the error message can say which line it was on.

---

## 4. The environment

```cpp
class Environment
{
public:
    void define(const std::string &name, Value value);   // var a = ...;
    const Value &get(const Token &name) const;           // a
private:
    std::unordered_map<std::string, Value> values_;
};
```

| Function | Lox code | What it does |
|----------|----------|--------------|
| `define` | `var a = 1;` | add `a`, **or replace it** if it's already there |
| `get` | `a` | give back the value, or throw `Undefined variable 'a'.` |

Two choices worth knowing about:

1. **You can declare the same name twice.** `var a = 1; var a = 2;` just
   replaces `a`. This is handy when you're trying things out and redeclaring
   as you go.
2. **Using a variable that doesn't exist is a *runtime* error, not a syntax
   error.** Why not catch it earlier? Because the parser can't know if `a`
   **will** exist by the time the code runs. A function can mention a variable
   that's only created later, and that's fine as long as the function isn't
   **called** before then. So the check happens in `get()`, when the code
   actually runs.

`RuntimeError` now lives in its own file,
[RuntimeError.hpp](../include/interpreter/RuntimeError.hpp), because the
environment throws it too.

---

## 5. Running

```cpp
void Interpreter::operator()(const VarStmt &stmt)
{
    Value value = Nil{};                          // var a;  ->  nil
    if (stmt.initializer)
        value = evaluate(*stmt.initializer);      // evaluate first...
    environment_.define(stmt.name.lexeme, std::move(value));   // ...then bind
}

Value Interpreter::operator()(const VariableExpr &expr)
{
    return environment_.get(expr.name);           // may throw "Undefined variable"
}
```

(In the current code `environment_` is a pointer, so it's written
`environment_->define(...)`. The next guide explains why.)

The order inside `VarStmt` matters: the value is worked out **before** the
name is added. So in `var a = 1; var a = a + 1;`, the `a` on the right still
reads the old value `1`, and the new `a` becomes `2`.

The interpreter now **remembers** things. `environment_` lives as long as the
interpreter does, so a variable made by one statement can be used by every
statement after it. This is the first time one statement affects another.

---

## 6. Assignment: changing a variable

### 6.1 Assignment is an expression

`a = 1` changes a variable that **already exists**. That's the difference from
`var a = 1;`, which creates one:

| | `var a = 1;` | `a = 1` |
|-|--------------|---------|
| What it is | a statement (a declaration) | an **expression** |
| Must `a` already exist? | no, this creates it | **yes**, or you get `Undefined variable 'a'.` |
| Does it have a value? | no | yes: the value that was assigned |
| Environment function | `define` | `assign` |

Since assignment is an expression with a value, you can use it inside other
expressions:

```
print quz = 2;          prints 2 (and sets quz)
a = b = 1;              sets b to 1, then a to the value of (b = 1), which is 1
```

Assignment is the **weakest** operator of all. And it groups from the **right**:
`a = b = 1` means `a = (b = 1)`. That's the opposite of `-`, where
`1 - 2 - 3` means `(1 - 2) - 3`.

So the grammar gets a new level at the top:

```
expression -> assignment ;
assignment -> IDENTIFIER "=" assignment | equality ;
```

**Changes later:** the code today has
`assignment -> ( call "." )? IDENTIFIER "=" assignment | logic_or ;`.
[control-flow.md](control-flow.md) puts `logic_or` (for `and` / `or`) in place
of `equality`, and [classes.md](classes.md) adds the optional `call "."` part
so you can assign to fields, like `p.x = 1`.

`assignment` calls **itself** for the right side of the `=`. That's what makes
it group from the right. It's the same trick as `unary -> "-" unary`
([parser.md](parser.md), section 4.4).

### 6.2 The tricky part: you don't know it's an assignment until you see `=`

The parser reads left to right. When it starts reading `a = 1`, it can't tell
yet whether this is an assignment. It only finds out when it reaches the `=`,
and by then it has already read `a` as a normal expression.

And the left side can be long. Later you'll be able to write
`obj.field.other = 1`, so the parser can't just peek one token ahead.

The book's trick:

1. Read the left side **as a normal expression**.
2. If an `=` follows, look at **what kind** of expression you got.
3. If it's something you can assign to, turn it into an assignment.
   Otherwise, it's an error.

Some names for this:

- Something that **gives a value**, like `a + b`, `1` or `(a)`, is called an
  **r-value** (it can only go on the **r**ight of `=`).
- Something that **names a place to store a value** is called an **l-value**
  (it can go on the **l**eft of `=`). For now, the only l-value is a plain
  variable name.

If the left side turned out to be a `VariableExpr`, it becomes an
`AssignExpr`. Anything else gives `Invalid assignment target.`

### 6.3 The code

```cpp
ExprPtr Parser::assignment()
{
    ExprPtr expr = equality();                      // parse the left side as a normal expression

    if (match({TokenType::EQUAL}))                  // it was an assignment after all
    {
        Token equals = previous();
        ExprPtr value = assignment();               // recursion -> right-associative

        if (const auto *variable = std::get_if<VariableExpr>(&expr->node))
            return makeAssign(variable->name, std::move(value));   // l-value: convert

        error(equals, "Invalid assignment target.");               // r-value: reject
    }

    return expr;                                    // no '=': just an expression
}
```

Two details:

- `std::get_if<VariableExpr>(&expr->node)` asks the node, "are you a
  `VariableExpr`?" It's the C++ version of the book's
  `if (expr instanceof Expr.Variable)`.
- The error is **reported, but not thrown**. The parser isn't lost (it knows
  exactly where it is), so there's no need to skip ahead. It just notes the
  error, so the exit code is still 65, and carries on.

### 6.4 Running an assignment

```cpp
Value Interpreter::operator()(const AssignExpr &expr)
{
    Value value = evaluate(*expr.value);        // right side first
    environment_.assign(expr.name, value);      // must already exist
    return value;                               // the expression's value
}
```

`Environment::assign` is like `define`, except it **won't create** a new
variable. In Lox, `x = 1;` without a `var x` first is a runtime error. That
catches typos: if you misspell a name, you get an error instead of a brand-new
variable.

Here's how `hello = baz = quz = hello * 2` works, when `hello` starts as `65`:

```
assign hello ← ( assign baz ← ( assign quz ← (hello * 2) ) )
                                              = 130
                               quz = 130, value 130
               baz = 130, value 130
hello = 130
```

The innermost one runs first, and each passes its value outward. `parse` shows
the same nesting: `a = b = 1` prints `(= a (= b 1.0))`.

---

## 7. Errors

| Program | Kind | Output | Exit |
|---------|------|--------|------|
| `print x;` | runtime | `Undefined variable 'x'.` then `[line 1]` | 70 |
| `var = 1;` | syntax | `[line 1] Error at '=': Expect variable name.` | 65 |
| `var print = 1;` | syntax | `[line 1] Error at 'print': Expect variable name.` (keywords can't be names) | 65 |
| `var a = 1` | syntax | `[line 1] Error at end: Expect ';' after variable declaration.` | 65 |
| `var a = ;` | syntax | `[line 1] Error at ';': Expect expression.` | 65 |
| `x = 1;` (no `var x`) | runtime | `Undefined variable 'x'.` then `[line 1]` | 70 |
| `1 = 2;`, `a + b = 3;`, `(a) = 2;` | syntax | `[line 1] Error at '=': Invalid assignment target.` | 65 |

---

## 8. Debugging tips

- **"Undefined variable", but you did define it:** check the spelling and the
  capital letters. `Foo` and `foo` are different variables. Also check that the
  `var` comes **before** the place you use it.
- **Put breakpoints in `Environment::define` and `Environment::get`.** Look at
  `values_` in the debugger to see every variable the program has made.
- **`parse` prints names as they are:** `x + 1` -> `(+ x 1.0)`. Use it to check
  that a name was read as a variable.

---

## 9. Features and test cases

| Feature | Example | Code involved |
|---------|---------|---------------|
| Declare a variable | `var a = "foo"; print a;` -> `foo` | `varDeclaration`, `VarStmt`, `VariableExpr`, `Environment` |
| Undefined variable | `print x;` -> exit 70 | `Environment::get` |
| No starting value | `var a; print a;` -> `nil` | the `nullptr` initializer case |
| Declare twice | `var a = 1; var a = 2; print a;` -> `2` | `define` replaces |
| Assignment | `quz = 1; print quz = 2;`, `a = b = 1` | `assignment()`, `AssignExpr`, `Environment::assign` |

Next: [scope.md](scope.md) adds `{ ... }` blocks, so a variable made inside a
block disappears when the block ends.
