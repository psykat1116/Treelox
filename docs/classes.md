# Classes: making your own kinds of objects

**In one sentence:** a class is a blueprint, and calling it makes an
**object** (an *instance*) that has its own data (*fields*) and shares the
class's functions (*methods*).

This guide covers declaring classes, making instances, fields, methods,
`this`, and `init`. It matches chapter 12 of *Crafting Interpreters*. It comes
after [resolver.md](resolver.md) and before [inheritance.md](inheritance.md).

Files covered:

| File | What it does | Book |
|------|--------------|------|
| [include/runtime/LoxClass.hpp](../include/runtime/LoxClass.hpp), [src/runtime/LoxClass.cpp](../src/runtime/LoxClass.cpp) | A class: a name plus methods; calling it makes an instance | 12.3 |
| [include/runtime/LoxInstance.hpp](../include/runtime/LoxInstance.hpp), [src/runtime/LoxInstance.cpp](../src/runtime/LoxInstance.cpp) | An object: its class plus its fields | 12.4 |
| [include/runtime/LoxFunction.hpp](../include/runtime/LoxFunction.hpp), [src/runtime/LoxFunction.cpp](../src/runtime/LoxFunction.cpp) (`bind`, `isInitializer_`) | Methods, `this`, `init` | 12.6, 12.7 |
| [include/common/Value.hpp](../include/common/Value.hpp) | `Value` can now hold an object | 12.4 |
| [include/ast/Stmt.hpp](../include/ast/Stmt.hpp) (`ClassStmt`), [include/ast/Expr.hpp](../include/ast/Expr.hpp) (`GetExpr`, `SetExpr`, `ThisExpr`) | New nodes | 12.2, 12.4, 12.6 |
| [src/parser/Parser.cpp](../src/parser/Parser.cpp) (`classDeclaration`, `call`, `assignment`, `primary`) | Parsing | 12.2, 12.4, 12.6 |
| [src/resolver/Resolver.cpp](../src/resolver/Resolver.cpp) (`ClassStmt`, `ThisExpr`, `ReturnStmt` cases) | The `this` scope and new errors | 12.6, 12.7 |
| [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) (`ClassStmt`, `GetExpr`, `SetExpr`, `ThisExpr` cases) | Running | 12.3–12.6 |

---

## 1. The big picture

```lox
class Point {
  init(x, y) {
    this.x = x;
    this.y = y;
  }

  sum() {
    return this.x + this.y;
  }
}

var p = Point(3, 4);   // call the class -> new instance, init runs
print p.sum();         // 7
p.x = 10;              // set a field
print p.x;             // 10
print p;               // Point instance
print Point;           // Point
```

The words you need:

| Word | What you write | What it is inside the interpreter |
|------|----------------|-----------------------------------|
| class | `class Point { ... }` | a `LoxClass`: a name and some methods |
| instance (object) | `Point(3, 4)` | a `LoxInstance`: which class it came from, plus its fields |
| field | `p.x`, `p.x = 10` | a value stored on **one** object, in its `fields_` |
| method | `sum() { ... }` | a `LoxFunction` stored in the class |
| `this` | `this.x` | the object the method was called on |
| initializer | `init(x, y) { ... }` | a method that runs automatically when you call `Point(...)` |

---

## 2. How classes work in Lox

- A **class** holds the **behaviour**: the methods.
- Each **instance** holds its own **data**: the fields.
- All instances of a class **share** the same methods.

A few Lox rules worth knowing:

- **Calling the class makes an object.** There's no `new` keyword. You write
  `Point(3, 4)`, not `new Point(3, 4)`. So a class is something you can call,
  like a function.
- **Fields don't need to be declared.** Writing `p.z = 1` simply creates a
  field `z` on that one object. Two objects of the same class can have
  different fields.
- **Fields win over methods.** If an object has a field called `m`, then
  `obj.m` gives you the field, even if the class also has a method `m`.
- **Methods remember their object.** If you write `var f = obj.method; f();`,
  the method still knows `this` is `obj`.

---

## 3. Values

```cpp
using InstancePtr = std::shared_ptr<LoxInstance>;
using Value = std::variant<Nil, bool, double, std::string, CallablePtr, InstancePtr>;
```

- **A class is stored as a `CallablePtr`.** `LoxClass` inherits from
  `Callable` (see [functions.md](functions.md), section 3.3). So the existing
  call code already knows how to call a class, including checking the number
  of arguments. Nothing had to change there. This is exactly why `Callable`
  was made a base class.
- **An object is a new type, `InstancePtr`.** It's a `shared_ptr` because
  several variables can point to the **same** object:

  ```lox
  var a = Box(); var b = a; b.v = "shared"; print a.v;   // shared
  ```

  `a` and `b` are two names for one object, so changing it through `b` also
  changes what you see through `a`.

- **Two objects are equal only if they're the same object.** `A() == A()` is
  `false` (two separate objects), but `a == a` is `true`.

When printed, a class shows its name (`Point`), and an object shows
`Point instance`.

---

## 4. Declaring a class

### 4.1 Grammar

```
declaration -> classDecl | funDecl | varDecl | statement ;
classDecl   -> "class" IDENTIFIER "{" function* "}" ;
```

In words: `class`, a name, then `{`, any number of methods, and `}`.

(**Changes later:** [inheritance.md](inheritance.md) adds an optional
`< Superclass` part. The code today has
`classDecl -> "class" IDENTIFIER ( "<" IDENTIFIER )? "{" function* "}" ;`.)

Methods use the same `function` rule as normal functions
([functions.md](functions.md)), just without the `fun` keyword. That's why
`Parser::function` takes a `kind`: inside a class, its errors say
`Expect method name.`

```cpp
StmtPtr Parser::classDeclaration()
{
    Token name = consume(TokenType::IDENTIFIER, "Expect class name.");
    consume(TokenType::LEFT_BRACE, "Expect '{' before class body.");
    std::vector<FunctionStmt> methods;
    while (!check(TokenType::RIGHT_BRACE) && !isAtEnd())    // function*
        methods.push_back(function("method"));
    consume(TokenType::RIGHT_BRACE, "Expect '}' after class body.");
    return makeClassStmt(std::move(name), std::move(methods));
}
```

(This is the chapter 12 version. [inheritance.md](inheritance.md) adds the
optional `< Superclass` part.)

`function()` returns a plain `FunctionStmt`, so the methods can be stored
straight in the `ClassStmt`. A normal `fun` declaration wraps it with
`makeFunctionStmt(...)`.

### 4.2 Running the declaration

```cpp
void Interpreter::operator()(const ClassStmt &stmt)
{
    environment_->define(stmt.name.lexeme, Nil{});         // name first: methods may mention the class
    std::unordered_map<std::string, std::shared_ptr<LoxFunction>> methods;
    for (const FunctionStmt &method : stmt.methods)
        methods[method.name.lexeme] = std::make_shared<LoxFunction>(
            &method, environment_, method.name.lexeme == "init");
    auto klass = std::make_shared<LoxClass>(stmt.name.lexeme, std::move(methods));
    environment_->assign(stmt.name, CallablePtr(klass));
}
```

In words:

1. Add the class's name first (with a placeholder value), so the methods can
   mention the class itself.
2. Turn each method into a `LoxFunction`. Each one remembers the environment
   around the class, just like a normal function would.
3. Make the `LoxClass` and store it under the class's name.

Classes can also be declared inside blocks and functions, and work like any
other local value.

---

## 5. Objects and their properties

### 5.1 Calling a class

```cpp
Value LoxClass::call(Interpreter &interpreter, std::vector<Value> arguments)
{
    auto instance = std::make_shared<LoxInstance>(shared_from_this());
    if (auto initializer = findMethod("init"))
        initializer->bind(instance)->call(interpreter, std::move(arguments));
    return instance;
}
```

In words: make a new, empty object. If the class has an `init` method, run it
on the new object with the arguments. Then give back the object.

`shared_from_this()` lets the class get a `shared_ptr` to **itself**. The new
object needs one, so it can keep its class alive. (This works because
`LoxClass` inherits from `std::enable_shared_from_this`.)

How many arguments does a class take? The same as its `init`, or 0 if it has
no `init`. So calling `Point(1)` when `init` takes two gives the usual error,
`Expected 2 arguments but got 1.`

### 5.2 Grammar: the `.`

```
call -> primary ( "(" arguments? ")" | "." IDENTIFIER )* ;
```

Reading a property with `.` works just like a call: it goes **after**
something, and you can chain as many as you like, mixed with calls, read left
to right:

| Code | Tree (from `parse`) |
|------|---------------------|
| `a.b.c` | `(. (. a b) c)` |
| `f().x` | `(. (call f) x)` |
| `this.x` | `(. this x)` |

```cpp
while (true) {
    if (match({TokenType::LEFT_PAREN}))  expr = finishCall(std::move(expr));
    else if (match({TokenType::DOT}))    expr = makeGet(std::move(expr),
                                                consume(TokenType::IDENTIFIER, "Expect property name after '.'."));
    else break;
}
```

Keep going: a `(` means a call, a `.` means a property, and anything else means
stop.

### 5.3 Reading a property

```cpp
Value LoxInstance::get(const Token &name)
{
    if (auto it = fields_.find(name.lexeme); it != fields_.end())
        return it->second;                                      // 1. field
    if (auto method = klass_->findMethod(name.lexeme))
        return CallablePtr(method->bind(shared_from_this()));   // 2. method, bound
    throw RuntimeError(name, "Undefined property '" + name.lexeme + "'.");
}
```

In order:

1. Is there a **field** with that name? Return it.
2. Otherwise, does the class have a **method** with that name? Return it,
   attached to this object (section 6).
3. Otherwise, it's an error.

Fields are checked **first**. That's why a field hides a method with the same
name.

Only objects have properties. `"str".length`, or `Point.x` on the class itself,
gives `Only instances have properties.`

### 5.4 Setting a field: the assignment trick again

```
assignment -> ( call "." )? IDENTIFIER "=" assignment | logic_or ;
```

This uses the same trick as normal assignment ([variables.md](variables.md),
section 6.2):

1. Read the left side as a normal expression.
2. If an `=` follows and the left side is a property read (`GetExpr`), turn it
   into a property **write** (`SetExpr`):

```cpp
if (auto *get = std::get_if<GetExpr>(&expr->node))
    return makeSet(std::move(get->object), get->name, std::move(value));
```

So in `a.b.c = 1`, the parser first reads `a.b.c` as `(. (. a b) c)`. Then it
sees `=`, and turns it into "set the field `c` on the object `a.b`". Only the
**last** `.` is the one being assigned.

When it runs:

1. Work out the object.
2. Check it really is an object (if not: `Only instances have fields.`).
3. Work out the value and store it.

Like normal assignment, it gives back the value, so `print p.x = 5;` prints
`5`.

---

## 6. Methods and `this`

### 6.1 The question: which object is `this`?

```lox
class Person { sayName() { print this.name; } }
var jane = Person(); jane.name = "Jane";
var bill = Person(); bill.name = "Bill";

bill.sayName = jane.sayName;   // store jane's method in a field of bill
bill.sayName();                // Jane
```

`this` must be the object the method was **taken from** (`jane`), not the one
it's later called through. So `this` is decided when you **look the method
up** (`jane.sayName`), not when you call it.

### 6.2 Binding: wrapping the method with its object

```cpp
std::shared_ptr<LoxFunction> LoxFunction::bind(InstancePtr instance) const
{
    auto environment = std::make_shared<Environment>(closure_);   // new scope inside the method's closure
    environment->define("this", std::move(instance));             // holding only "this"
    return std::make_shared<LoxFunction>(declaration_, environment, isInitializer_);
}
```

Every time `LoxInstance::get` returns a method, it calls `bind` on it first.
`bind` makes a **copy** of the method with one extra environment wrapped
around it. That extra environment holds just one variable: `this`.

So, when a bound method is called, the chain of environments looks like this:

```
 call environment          { params... }
        │ enclosing
 bound environment         { this: jane }      ← added by bind()
        │ enclosing
 method's closure          (scope around the class)
```

Inside the method, `this` is just a normal variable lookup, and it finds the
bound environment. This works however the method was passed around, and even
from a function nested inside a method:

```lox
class Thing {
  getCallback() {
    fun localFunction() { print this; }
    return localFunction;
  }
}
Thing().getCallback()();   // Thing instance
```

(We call this "binding" the method to the object.)

### 6.3 The resolver's side

In the grammar, `this` is a new choice in `primary`, the same level as a
number or a variable name:

```
primary -> "true" | "false" | "nil" | "this"
        | NUMBER | STRING | IDENTIFIER | "(" expression ")" ;
```

The parser turns it into a `ThisExpr` node, and `parse` prints it as `this`.

The resolver treats `this` as a local variable named `"this"`. So it has to
add the **same** extra scope that `bind()` adds:

```cpp
void Resolver::operator()(const ClassStmt &stmt)
{
    ...
    beginScope();
    scopes_.back()["this"] = true;          // matches bind()'s environment
    for (const FunctionStmt &method : stmt.methods)
        resolveFunction(method, method.name.lexeme == "init" ? FunctionType::INITIALIZER
                                                             : FunctionType::METHOD);
    endScope();
}
```

This is the "scopes must match environments" rule from
[resolver.md](resolver.md), section 4.2: one `beginScope` here, for the one
environment that `bind()` creates.

Inside a method body, `this` is therefore 1 step away: the method's own scope
(parameters and body) is distance 0, and the `this` scope is distance 1.

The resolver also remembers whether it's inside a class (`currentClass_`), so
it can reject `this` where there's no object:

```lox
print this;               // Error at 'this': Can't use 'this' outside of a class.
fun f() { print this; }   // same
```

---

## 7. `init`: setting up a new object

### 7.1 The rules

`init` is a normal method with three extra rules:

1. Calling `Point(...)` runs `init` automatically on the new object, with the
   arguments you passed.
2. `init` **always gives back `this`**. That's true when it reaches the end,
   when it hits a plain `return;`, and even if you call it again yourself
   (`p.init(1, 2)` gives back `p`).
3. `return <value>;` inside `init` is an **error**. Setting up an object can't
   give back something else.

### 7.2 The code

`LoxFunction` has a flag, `isInitializer_`:

```cpp
catch (ReturnSignal &signal) {
    if (isInitializer_) return closure_->getAt(0, "this");   // bare `return;`
    return std::move(signal.value);
}
if (isInitializer_) return closure_->getAt(0, "this");       // ran off the end
return Nil{};
```

For an `init` method, instead of returning `nil` (or the `return` value), it
returns `this`. `closure_->getAt(0, "this")` reads `this` from the bound
environment, which is the closure of a bound method (section 6.2).

The resolver rejects returning a value:

```cpp
if (stmt.value && currentFunction_ == FunctionType::INITIALIZER)
    error(stmt.keyword, "Can't return a value from an initializer.");
```

---

## 8. Errors

| Program | Kind | Message | Exit |
|---------|------|---------|------|
| `"str".length` | runtime | `Only instances have properties.` | 70 |
| `var x = 1; x.y = 2;` | runtime | `Only instances have fields.` | 70 |
| `A().nope` | runtime | `Undefined property 'nope'.` | 70 |
| `class P { init(a) {} } P();` | runtime | `Expected 1 arguments but got 0.` | 70 |
| `print this;` | resolver | `Error at 'this': Can't use 'this' outside of a class.` | 65 |
| `init() { return 1; }` | resolver | `Error at 'return': Can't return a value from an initializer.` | 65 |
| `class {}` | syntax | `Error at '{': Expect class name.` | 65 |
| `class A` | syntax | `Error at end: Expect '{' before class body.` | 65 |
| `class A { m() {}` | syntax | `Error at end: Expect '}' after class body.` | 65 |
| `class A { fun m() {} }` | syntax | `Error at 'fun': Expect method name.` | 65 |
| `a.;` | syntax | `Error at ';': Expect property name after '.'.` | 65 |
| `A() = 1;` | syntax | `Error at '=': Invalid assignment target.` | 65 |

---

## 9. Debugging tips

- **`parse` shows property chains:** `a.b = c` -> `(= (. a b) c)`.
- **`print obj;`** tells you which class an object came from
  (`Point instance`).
- **A method sees the wrong `this`:** check that the method went through
  `LoxInstance::get`, which binds it. A method taken straight from
  `LoxClass::findMethod` isn't bound to any object.
- **`std::out_of_range` when reading `this`:** the resolver's `this` scope and
  `bind()`'s environment don't match (see section 6.3).
- **"Undefined property" for a field you did set:** fields belong to **one**
  object. Check that you set it on the same object you're reading from.

---

## 10. Features and test cases

| Feature | Example | Code involved |
|---------|---------|---------------|
| Declaring a class | `class A {} print A;` -> `A` | `classDeclaration`, `LoxClass` |
| Making an object | `print A();` -> `A instance` | `LoxClass::call`, `LoxInstance` |
| Reading and setting fields | `p.x = 1; print p.x;` | `GetExpr`, `SetExpr`, `fields_` |
| Methods | `Bacon().eat();` | `findMethod`, `bind` |
| `this` | `print this.name;` | `ThisExpr`, `bind`, the resolver's `this` scope |
| `this` in the wrong place | `print this;` -> exit 65 | `currentClass_` |
| `init` | `Point(3, 4)` | `init`, number of arguments |
| `return` inside `init` | `return;` in `init` is fine, `return 1;` -> exit 65 | `isInitializer_`, `INITIALIZER` |

Next: [inheritance.md](inheritance.md) lets one class build on another, with
`class B < A` and `super`.
