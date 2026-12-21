# Functions: reusable pieces of code

**In one sentence:** `fun` gives a piece of code a name so you can run it
again later with different inputs, and a function can even **remember** the
variables around where it was written.

This guide matches chapter 10 of *Crafting Interpreters*. It comes after
[control-flow.md](control-flow.md) and before [resolver.md](resolver.md).

Files covered:

| File | What it does | Book |
|------|--------------|------|
| [include/common/Value.hpp](../include/common/Value.hpp) | `Value` can now hold a function | 10.1.2 |
| [include/runtime/Callable.hpp](../include/runtime/Callable.hpp) | What every callable thing must provide | 10.1.2 |
| [include/runtime/LoxFunction.hpp](../include/runtime/LoxFunction.hpp), [src/runtime/LoxFunction.cpp](../src/runtime/LoxFunction.cpp) | Functions written in Lox | 10.4 |
| [include/runtime/NativeFunctions.hpp](../include/runtime/NativeFunctions.hpp), [src/runtime/NativeFunctions.cpp](../src/runtime/NativeFunctions.cpp) | `clock()`, written in C++ | 10.2 |
| [include/ast/Expr.hpp](../include/ast/Expr.hpp) (`CallExpr`), [include/ast/Stmt.hpp](../include/ast/Stmt.hpp) (`FunctionStmt`, `ReturnStmt`) | New nodes | 10.1, 10.3, 10.5 |
| [src/parser/Parser.cpp](../src/parser/Parser.cpp) (`call`, `finishCall`, `function`, `returnStatement`) | Parsing | 10.1, 10.3, 10.5 |
| [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) (`CallExpr`, `FunctionStmt`, `ReturnStmt` cases) | Running | 10.1.2, 10.4, 10.5 |

---

## 1. The big picture

```lox
fun makeCounter() {
    var i = 0;
    fun count() {
        i = i + 1;
        print i;
    }
    return count;
}

var counter = makeCounter();
counter();   // 1
counter();   // 2
```

This one small example uses everything in this guide:

| Feature | Where it is in the example |
|---------|----------------------------|
| declaring a function | `fun makeCounter() { ... }` |
| a function inside a function | `fun count()` is declared **inside** `makeCounter` |
| `return` | `return count;` |
| functions are values | `count` is returned and stored in `counter` |
| calling | `makeCounter()`, `counter()` |
| **closure** | `count` can still use `i`, even after `makeCounter` has finished |

If the last line seems like magic, don't worry. Section 7 explains it.

---

## 2. Functions are values

In Lox, a function is a value, just like a number or a string. You can store
it in a variable, pass it to another function, return it, and compare it:

```lox
fun f() {}
var g = f;
print g;        // <fn f>
print g == f;   // true: same function object
print clock;    // <native fn>
```

(The book says functions are *first-class*. That just means "they're values
like any other".)

So `Value` (in [Value.hpp](../include/common/Value.hpp)) gets a new type it
can hold:

```cpp
using CallablePtr = std::shared_ptr<Callable>;
using Value = std::variant<Nil, bool, double, std::string, CallablePtr>;
```

- **Why a `shared_ptr`?** Several variables can hold the same function. A
  `shared_ptr` keeps it alive as long as at least one of them still does.
- **Equality:** comparing two `shared_ptr`s checks if they point to **the same
  object**. So two functions are equal only if they're literally the same
  function. That's exactly Lox's rule.
- **True or false?** A function isn't `nil` or `false`, so it counts as true.

(Classes later add one more type, for objects.)

---

## 3. Calling

### 3.1 Grammar: calls go after the thing being called, and can chain

```
unary     -> ( "!" | "-" ) unary | call ;
call      -> primary ( "(" arguments? ")" )* ;
arguments -> expression ( "," expression )* ;
```

In words: "a call is something, followed by **any number** of `( ... )`".

(**Changes later:** [classes.md](classes.md) adds `"." IDENTIFIER` to
`call`, for reading fields and methods. The code today has
`call -> primary ( "(" arguments? ")" | "." IDENTIFIER )* ;`.)

Why "any number"? Because a call gives back a value, and that value might be
a function you can call again:

```lox
fun makeAdder(n) { fun add(x) { return x + n; } return add; }
print makeAdder(10)(5);   // 15   ->   (call (call makeAdder 10.0) 5.0)
```

`makeAdder(10)` returns the `add` function. The second `(5)` calls that.

The thing being called (the **callee**) can be any expression, not just a
name. Calls bind tighter than `-` and `!`, so `-f()` means `-(f())`.

### 3.2 Parsing

```cpp
ExprPtr Parser::call()
{
    ExprPtr expr = primary();
    while (match({TokenType::LEFT_PAREN}))      // ( "(" arguments? ")" )*
        expr = finishCall(std::move(expr));     // the call so far becomes the next callee
    return expr;
}

ExprPtr Parser::finishCall(ExprPtr callee)
{
    std::vector<ExprPtr> arguments;
    if (!check(TokenType::RIGHT_PAREN)) {        // arguments? : maybe none
        do {
            if (arguments.size() >= 255) error(peek(), "Can't have more than 255 arguments.");
            arguments.push_back(expression());
        } while (match({TokenType::COMMA}));     // ( "," expression )*
    }
    Token paren = consume(TokenType::RIGHT_PAREN, "Expect ')' after arguments.");
    return makeCall(std::move(callee), std::move(paren), std::move(arguments));
}
```

In words: read something. Then, as long as there's a `(`, read the arguments
separated by commas, and the closing `)`. Each call becomes the "something"
for the next one.

Some details:

- The `)` token is saved in the node, so runtime errors can report the line of
  the call.
- There's a limit of 255 arguments (it matches the book's later, faster
  interpreter). Going over it is reported, but the parser isn't lost, so it
  doesn't throw.

### 3.3 What "callable" means

The interpreter doesn't care **what kind** of function it's calling. It only
needs to know that the thing **can be called**. So there's a small base class
that every callable thing must follow:

```cpp
class Callable {
public:
    virtual int arity() const = 0;                                   // how many arguments
    virtual Value call(Interpreter &, std::vector<Value> args) = 0;  // do it
    virtual std::string toString() const = 0;                        // how it prints
};
```

There are two kinds so far:

| Class | What it is | Printed as |
|-------|------------|------------|
| `LoxFunction` | a function written in Lox with `fun` | `<fn name>` |
| `ClockFunction` | a function built into the interpreter | `<native fn>` |

Why a base class with `virtual` functions here, instead of a `std::variant`
like everywhere else? Because more kinds of callable things will be added
later (classes can be called to make objects). With a base class, a new kind
just has to inherit from `Callable`, and nothing else needs to change.

### 3.4 Running a call

```cpp
Value Interpreter::operator()(const CallExpr &expr)
{
    Value callee = evaluate(*expr.callee);                 // 1. the callee
    std::vector<Value> arguments;
    for (const ExprPtr &argument : expr.arguments)         // 2. arguments, left to right
        arguments.push_back(evaluate(*argument));

    const CallablePtr *function = std::get_if<CallablePtr>(&callee);
    if (!function)                                         // 3. is it callable?
        throw RuntimeError(expr.paren, "Can only call functions and classes.");

    Callable &callable = **function;
    if (arguments.size() != callable.arity())              // 4. right number of arguments?
        throw RuntimeError(expr.paren, "Expected N arguments but got M.");

    // (stack overflow check: section 8)
    return callable.call(*this, std::move(arguments));     // 5. call it
}
```

Five steps:

1. Work out what's being called.
2. Work out the arguments, left to right.
3. Check it's something that can be called (you can't call `"hi"()`).
4. Check the number of arguments is right.
5. Call it.

**Arity** just means "how many parameters a function takes". Lox is strict
about it: too few or too many arguments is an error. (Some languages fill in
missing ones with `nil` or ignore extras. Lox doesn't.)

---

## 4. Native functions

A **native function** is written in C++ but can be called from Lox. That's how
a language gets access to things it can't do by itself, like reading the
clock, files or the network.

```cpp
class ClockFunction : public Callable {
    int arity() const override { return 0; }
    Value call(Interpreter &, std::vector<Value>) override;   // seconds since 1970
    std::string toString() const override { return "<native fn>"; }
};
```

When the interpreter starts, it puts `clock` in the **global** environment:

```cpp
Interpreter::Interpreter() { defineNativeFunctions(*globals_); }
```

So `clock` is just a normal global variable that happens to hold a function.
A Lox program could even hide it with `var clock = 1;`.

---

## 5. Declaring a function

### 5.1 Grammar

```
declaration -> funDecl | varDecl | statement ;
funDecl     -> "fun" function ;
function    -> IDENTIFIER "(" parameters? ")" block ;
parameters  -> IDENTIFIER ( "," IDENTIFIER )* ;
```

(**Changes later:** [classes.md](classes.md) adds `classDecl` to
`declaration`.)

`function` is its own rule, separate from `funDecl`, because class methods
reuse it later (without the `fun` keyword). That's also why
`Parser::function` takes a `kind` word: its error says "Expect function
name." here, and "Expect method name." inside a class.

A function is a **declaration**, like `var`. So it can't be the body of an
`if` or a loop directly: `if (x) fun f() {}` is a syntax error.

### 5.2 Two different things called "function"

This is an important idea. There are two separate things:

| | `FunctionStmt` | `LoxFunction` |
|-|----------------|---------------|
| What it is | a **node in the tree** (the code you wrote) | a **value** while the program runs |
| When it's made | once, by the parser | every time the `fun` declaration **runs** |
| What it holds | name, parameters, body | a pointer to the `FunctionStmt`, plus its **closure** (section 7) |

Think of `FunctionStmt` as a recipe, and `LoxFunction` as a dish made from it.
One recipe can make many dishes.

Running a `fun` declaration makes the value and gives it the name:

```cpp
void Interpreter::operator()(const FunctionStmt &stmt)
{
    auto function = std::make_shared<LoxFunction>(&stmt, environment_);  // closure = current scope
    environment_->define(stmt.name.lexeme, function);
}
```

If a `fun` declaration runs several times (for example, it's inside a function
that's called twice), each run makes a **separate** `LoxFunction`. That's how
the `mk()` example in section 7 gives out separate counters.

The `LoxFunction` points to its `FunctionStmt` with a plain pointer. That's
safe because `main.cpp` keeps the whole parsed program alive until the
interpreter is finished.

---

## 6. What happens when a Lox function is called

### 6.1 A fresh environment for each call

```cpp
Value LoxFunction::call(Interpreter &interpreter, std::vector<Value> arguments)
{
    auto environment = std::make_shared<Environment>(closure_);   // parent = closure
    for (std::size_t i = 0; i < declaration_->params.size(); i++)
        environment->define(declaration_->params[i].lexeme, std::move(arguments[i]));

    try {
        interpreter.executeBlock(declaration_->body, environment);
    } catch (ReturnSignal &signal) {
        return std::move(signal.value);
    }
    return Nil{};                                                 // no return -> nil
}
```

In words:

1. Make a new environment for this call.
2. Put each parameter in it, with its argument's value.
3. Run the function body in that environment.
4. If the body says `return`, give back that value. Otherwise give back `nil`.

Two things to notice:

1. **Every call gets its own new environment**, and the parameters live in it.
   That's what makes **recursion** (a function calling itself) work.
   `fib(5)` calls `fib(4)`, and each call has its own separate `n`.
2. **The new environment's parent is the closure, not the caller.** A function
   sees the variables around where it was **written**, not where it's
   **called** from:

   ```lox
   var a = "global";
   fun f() { print a; }
   { var a = "block"; f(); }   // global: f was written at top level
   ```

   `f` was written at the top level, so it sees the top-level `a`, even though
   it's called from inside a block that has its own `a`.

### 6.2 How `return` gets out

```
statement  -> exprStmt | forStmt | ifStmt | printStmt | returnStmt | whileStmt | block ;
returnStmt -> "return" expression? ";" ;
```

`return` is a new kind of statement. The value after it is optional, so
`return;` on its own gives back `nil`.

`return` can be buried deep inside loops and blocks:

```lox
fun f() {
    while (true) {
        { return "out"; }     // must escape the block, the loop, and the function body
    }
}
```

At that moment, the interpreter is many C++ function calls deep:
`call -> executeBlock -> WhileStmt -> BlockStmt -> ReturnStmt`. We need to jump all
the way back out to `LoxFunction::call` in one go.

The simplest way to do that in C++ is to **throw an exception**:

```cpp
void Interpreter::operator()(const ReturnStmt &stmt)
{
    Value value = Nil{};
    if (stmt.value) value = evaluate(*stmt.value);
    throw ReturnSignal{std::move(value)};      // caught in LoxFunction::call
}
```

`LoxFunction::call` catches it (see the code in section 6.1) and returns the
value inside it.

Some notes:

- `ReturnSignal` is **not an error**. We're just borrowing the exception
  mechanism to jump. It's deliberately not a `std::exception`, so nothing can
  catch it by mistake.
- As it jumps out, each `executeBlock` puts its old environment back (the
  `ScopeGuard` from [scope.md](scope.md), section 5.1). So by the time `call`
  catches it, everything is back the way the caller left it.
- **`return` outside a function** (`return 1;` at the top level) has nothing
  to catch it. So it's rejected before the program runs, with
  `Can't return from top-level code.` The [resolver](resolver.md) does that
  check.

---

## 7. Closures: functions that remember

### 7.1 The idea

A **closure** is a function **plus the environment it was written in**. The
function holds on to the variables around it and keeps them alive, even after
the code that made them has finished.

```lox
fun mk() {
    var c = 0;
    fun inc() { c = c + 1; return c; }
    return inc;
}
var a = mk();
var b = mk();
a(); a();
print a();   // 3
print b();   // 1  (b has its own c)
```

Here's what happens:

1. `mk()` runs. It makes a new environment holding `c = 0`.
2. It makes the function `inc`, which remembers that environment (its
   `closure_`).
3. `mk()` returns `inc` and finishes.

Normally, when a block finishes, its environment is thrown away
([scope.md](scope.md)). But `inc` still holds a `shared_ptr` to it, so it
**stays alive**, and `c` with it.

Each call to `mk()` makes a **new** environment and a **new** `inc`. So `a` and
`b` each have their own private `c`:

```
 a ─▶ LoxFunction(inc) ──closure──▶ { c: 3 } ──▶ globals
 b ─▶ LoxFunction(inc) ──closure──▶ { c: 1 } ──▶ globals
```

This is why [scope.md](scope.md) used `shared_ptr` for environments. An
environment may need to live **longer** than the block that created it.

### 7.2 A problem the next guide fixes

A closure remembers the **environment itself**, not a copy of it. So with only
the code from this chapter, a variable declared **later** in the same block
could change what a name means:

```lox
var a = "global";
{
  fun showA() { print a; }
  showA();          // global
  var a = "block";
  showA();          // printed "block" in chapter 10; now prints "global"
}
```

The same function, called twice, printed different things. That's surprising.
The [resolver](resolver.md) fixes it, and now both calls print `global`.

### 7.3 A note on memory

A function that's stored in the same environment it remembers (any local
function that calls itself) makes a loop of `shared_ptr`s: the environment
holds the function, and the function holds the environment. Neither ever gets
freed.

For running scripts this doesn't matter, because all memory is released when
the program ends. Properly fixing it needs a *garbage collector*, which the
second half of the book builds.

---

## 8. Stack overflow

Each Lox call uses up some of the C++ program's stack. Without a limit, endless
recursion like `fun f() { f(); } f();` would **crash** the interpreter.

So the interpreter counts how many calls are active, and stops at
`kMaxCallDepth` (1000):

```
Stack overflow.
[line 1]                       exit 70
```

1000 is plenty for normal recursion like `fib`. (The book's C version of the
interpreter gives the same `Stack overflow.` error, with a limit of 64.)

---

## 9. Errors

| Program | Kind | Message | Exit |
|---------|------|---------|------|
| `"hi"();` | runtime | `Can only call functions and classes.` | 70 |
| `fun f(a, b) {} f(1);` | runtime | `Expected 2 arguments but got 1.` | 70 |
| `clock(1);` | runtime | `Expected 0 arguments but got 1.` | 70 |
| `fun f() { f(); } f();` | runtime | `Stack overflow.` | 70 |
| `return 1;` (top level) | resolver | `Error at 'return': Can't return from top-level code.` | 65 |
| `fun () {}` | syntax | `Error at '(': Expect function name.` | 65 |
| `fun f {}` | syntax | `Error at '{': Expect '(' after function name.` | 65 |
| `fun f(1) {}` | syntax | `Error at '1': Expect parameter name.` | 65 |
| `fun f(a b) {}` | syntax | `Error at 'b': Expect ')' after parameters.` | 65 |
| `fun f() print 1;` | syntax | `Error at 'print': Expect '{' before function body.` | 65 |
| `fun f() { return 1 }` | syntax | `Error at '}': Expect ';' after return value.` | 65 |
| `f(1, 2;` | syntax | `Error at ';': Expect ')' after arguments.` | 65 |
| `if (true) fun f() {}` | syntax | `Error at 'fun': Expect expression.` | 65 |

Runtime errors print `[line N]` on the next line. Syntax errors start with
`[line N]`.

---

## 10. Debugging tips

- **`parse` shows how calls nest:** `f(1, g(2))(3)` ->
  `(call (call f 1.0 (call g 2.0)) 3.0)`.
- **Print a function to see what a variable holds:** `print counter;` ->
  `<fn count>`.
- **"Undefined variable" inside a function, for a variable the caller has:**
  that's expected. A function sees the variables where it was **written**, not
  where it's called. Pass the value in as an argument instead.
- **Two closures share a variable when they shouldn't (or the other way
  round):** check whether the `fun` declaration runs once (shared) or once per
  outer call (separate).
- **Put a breakpoint in `LoxFunction::call`.** The C++ call stack then shows
  one `call` for each Lox call that's running.

---

## 11. Features and test cases

| Feature | Example | Code involved |
|---------|---------|---------------|
| Native functions | `print clock() > 0;`, `print clock;` | `ClockFunction`, `defineNativeFunctions` |
| No parameters | `fun f() { print "hi"; } f();` | `function()`, `FunctionStmt`, `LoxFunction` |
| With parameters | `fun add(a, b, c) { print a + b + c; }` | parameters, `finishCall` |
| Syntax errors | `fun f(1) {}` -> exit 65 | `function()` messages |
| `return` | `fun sq(x) { return x * x; }` | `returnStatement()`, `ReturnSignal` |
| Functions that return functions | `makeAdder(10)(5)` | chained `call()`, functions as values |
| Runtime errors | `"hi"();`, wrong number of arguments -> exit 70 | `CallExpr` checks |
| Function scope | parameters and locals stay inside | a new `Environment` per call |
| Closures | `makeCounter` | `closure_` |

Next: [resolver.md](resolver.md) fixes the problem from section 7.2, and
catches some mistakes before the program runs.
