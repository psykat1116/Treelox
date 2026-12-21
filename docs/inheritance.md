# Inheritance: building one class on top of another

**In one sentence:** `class B < A` makes `B` get all of `A`'s methods for free.
`B` can replace any of them with its own version, and `super.method()` lets it
still use `A`'s version.

This guide matches chapter 13 of *Crafting Interpreters*, the last chapter of
the tree-walk interpreter. It comes after [classes.md](classes.md).

Files covered:

| File | What it does | Book |
|------|--------------|------|
| [include/ast/Stmt.hpp](../include/ast/Stmt.hpp) (`ClassStmt::superclass`), [include/ast/Expr.hpp](../include/ast/Expr.hpp) (`SuperExpr`) | New syntax | 13.1, 13.3 |
| [src/parser/Parser.cpp](../src/parser/Parser.cpp) (`classDeclaration`, `primary`) | Parsing `<` and `super.` | 13.1, 13.3.1 |
| [include/runtime/LoxClass.hpp](../include/runtime/LoxClass.hpp), [src/runtime/LoxClass.cpp](../src/runtime/LoxClass.cpp) (`superclass_`, `findMethod`) | Getting methods from the parent class | 13.2 |
| [src/resolver/Resolver.cpp](../src/resolver/Resolver.cpp) (`ClassStmt`, `SuperExpr` cases) | The `super` scope and errors | 13.3.2, 13.3.3 |
| [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) (`ClassStmt`, `SuperExpr` cases) | Running | 13.1, 13.3.2 |

---

## 1. The big picture

```lox
class Doughnut {
  cook() {
    print "Fry until golden brown.";
  }
}

class BostonCream < Doughnut {
  cook() {
    super.cook();
    print "Pipe full of custard and coat with chocolate.";
  }
}

BostonCream().cook();
// Fry until golden brown.
// Pipe full of custard and coat with chocolate.
```

The words you need:

| Word | What you write | What it means |
|------|----------------|---------------|
| superclass (parent) | `class BostonCream < Doughnut` | `Doughnut` is the class being built on |
| subclass (child) | `BostonCream` | the new class, which gets `Doughnut`'s methods |
| inheritance | (nothing to write) | if a method isn't in the class, look in its parent |
| overriding | `cook()` in `BostonCream` | the child's version replaces the parent's |
| `super` | `super.cook()` | call the **parent's** version, on the same object |

Lox uses `<` instead of a word like `extends`. Read it as "BostonCream is a
kind of Doughnut". Every Boston cream is a doughnut, but not every doughnut is
a Boston cream.

---

## 2. Declaring a parent class

### 2.1 Grammar

```
classDecl -> "class" IDENTIFIER ( "<" IDENTIFIER )? "{" function* "}" ;
```

The `< Parent` part is optional. A class can have **at most one** parent.
(This is called *single inheritance*.)

### 2.2 The parent's name is just a variable

The parser stores the parent as a `VariableExpr`, the same node as any other
variable use:

```cpp
ExprPtr superclass = nullptr;
if (match({TokenType::LESS})) {
    consume(TokenType::IDENTIFIER, "Expect superclass name.");
    superclass = makeVariable(previous());
}
```

So `Doughnut` in `class BostonCream < Doughnut` is treated like any other use
of the name `Doughnut`:

- the resolver resolves it like any variable (the parent might be a class
  declared inside a block);
- the interpreter looks it up when the code runs, and that lookup can fail.

### 2.3 Checks

| Program | When it's caught | Message |
|---------|------------------|---------|
| `class Oops < Oops {}` | resolver | `A class can't inherit from itself.` |
| `var N = "str"; class S < N {}` | runtime | `Superclass must be a class.` |
| `fun f() {} class B < f {}` | runtime | `Superclass must be a class.` (a function can be called, but it isn't a class) |
| `class B < Missing {}` | runtime | `Undefined variable 'Missing'.` |

How does the interpreter check that the parent "must be a class"? Classes and
functions are both stored as a `CallablePtr`. So it has to ask, "is this
callable thing actually a `LoxClass`?" In C++ that's done with
`dynamic_pointer_cast`:

```cpp
if (const CallablePtr *callable = std::get_if<CallablePtr>(&value))
    superclass = std::dynamic_pointer_cast<LoxClass>(*callable);   // nullptr if it's a function
if (!superclass)
    throw RuntimeError(..., "Superclass must be a class.");
```

`dynamic_pointer_cast` gives back the class if it really is a `LoxClass`, and
`nullptr` if it's something else (like a function). It's the C++ version of
the book's `instanceof LoxClass`.

---

## 3. Getting methods from the parent

### 3.1 The idea

"Inheriting" a method just means: if the class doesn't have it, use the
parent's. And the parent might have its own parent, so keep going **up the
family line** until you find the method, or run out of parents.

### 3.2 The code

All of inheritance is these few lines in `findMethod`:

```cpp
std::shared_ptr<LoxFunction> LoxClass::findMethod(const std::string &name) const
{
    auto it = methods_.find(name);
    if (it != methods_.end()) return it->second;                  // declared here
    if (superclass_)          return superclass_->findMethod(name); // inherited
    return nullptr;
}
```

Look in my own methods. If it's not there, ask my parent (who will ask **its**
parent, and so on).

Everything that already used `findMethod` now gets inherited methods for
free:

| Who calls it | What you get |
|--------------|--------------|
| `LoxInstance::get` | `obj.method` finds methods from parent classes |
| `LoxClass::call` | a parent's `init` runs when you make a child object |
| `LoxClass::arity` | if `B` has no `init`, `B(5)` takes as many arguments as `A`'s `init` |

**Overriding** comes for free from the order of the checks. The class's own
methods are looked at **first**, so the child's `cook` is found before the
parent's `cook`.

---

## 4. `super`

### 4.1 Why `this.cook()` isn't enough

Inside `BostonCream`'s `cook()`, writing `this.cook()` would call
`BostonCream`'s `cook()`... which is the method we're already in. It would call
itself forever.

`super.cook()` means: "look for `cook` **starting at my parent class**, but
keep `this` as the same object."

### 4.2 The tricky part: *whose* parent?

Look at this example carefully:

```lox
class A { method() { print "A method"; } }

class B < A {
  method() { print "B method"; }
  test() { super.method(); }
}

class C < B {}

C().test();   // A method
```

`test` is running on a `C` object.

- If `super` meant "the parent of **the object's** class", that would be the
  parent of `C`, which is `B`. It would print "B method".
- But `super` actually means "the parent of **the class where this code is
  written**". `test` is written inside `B`, so `super` is `B`'s parent, `A`. It
  prints "A method".

So, just like a variable, what `super` means is decided by **where the code is
written**, not by which object is running it. That's why it's built just like
a variable.

### 4.3 Grammar

```
primary -> "true" | "false" | "nil" | "this"
        | NUMBER | STRING | IDENTIFIER | "(" expression ")"
        | "super" "." IDENTIFIER ;
```

This is the final `primary` rule, exactly as the code has it.

`super` must always be followed by `.name`. A plain `super` on its own isn't a
value:

| Program | Message |
|---------|---------|
| `super;` | `Expect '.' after 'super'.` |
| `super();` | `Expect '.' after 'super'.` |
| `super.1;` | `Expect superclass method name.` |

`super.method` gives back a method bound to the current object. So
`super.method()` is a `SuperExpr` inside a `CallExpr`: `(call (super method))`.

### 4.4 Where `super` is stored

When a child class is declared, the interpreter makes a small environment that
holds one variable, `super`, and uses it as the closure for all of that class's
methods:

```cpp
std::shared_ptr<Environment> enclosing = environment_;
if (superclass) {
    environment_ = std::make_shared<Environment>(environment_);
    environment_->define("super", CallablePtr(superclass));
}
// ... create the LoxFunctions: their closure is environment_ ...
environment_ = enclosing;
```

Together with the `this` environment that `bind()` adds
([classes.md](classes.md), section 6.2), here's the chain of environments when
a child's method is called:

```
 call environment       { params... }          distance 0
        │
 bound environment      { this: <instance> }    distance 1   ← created by bind()
        │
 super environment      { super: <A> }          distance 2   ← created once per class declaration
        │
 scope around the class
```

The resolver builds exactly the same layers. It adds a `super` scope **around**
the `this` scope:

```cpp
if (stmt.superclass) {
    resolve(*stmt.superclass);
    beginScope();
    scopes_.back()["super"] = true;     // matches the interpreter's super environment
}
beginScope();
scopes_.back()["this"] = true;          // matches bind()'s environment
... methods ...
endScope();
if (stmt.superclass) endScope();
```

Because `super` is stored once, where the class is declared, it's always the
parent of **that** class, no matter which object is running the method. That's
what makes `C().test()` print "A method".

### 4.5 Running `super.method`

```cpp
Value Interpreter::operator()(const SuperExpr &expr)
{
    int distance = locals_.at(&expr);                                   // from the resolver
    auto superclass = ... environment_->getAt(distance, "super") ...;   // the superclass
    InstancePtr object = ... environment_->getAt(distance - 1, "this") ...;  // one scope closer
    std::shared_ptr<LoxFunction> method = superclass->findMethod(expr.method.lexeme);
    if (!method)
        throw RuntimeError(expr.method, "Undefined property '" + expr.method.lexeme + "'.");
    return CallablePtr(method->bind(object));                           // superclass method, same `this`
}
```

In words:

1. Get the parent class (`super`) from the distance the resolver found.
2. Get the current object (`this`). It's always **one step closer** than
   `super` (look at the picture in section 4.4), so it's at `distance - 1`.
3. Look up the method **starting at the parent**. This skips the child's own
   version.
4. Bind the method to the **current** object, so `this` inside the parent's
   method is still the child object.

Example:

```lox
class A { say() { return "A:" + this.name; } }
class B < A { say() { return "B>" + super.say(); } }
var b = B(); b.name = "x";
print b.say();      // B>A:x
```

`A`'s `say` runs, but `this` is still `b`, so `this.name` is `"x"`.

### 4.6 Using `super` in the wrong place

The resolver now remembers three kinds of "where am I": `NONE` (not in a
class), `CLASS` (in a class with no parent) and `SUBCLASS` (in a class with a
parent):

| Program | Message |
|---------|---------|
| `super.m();` at the top level, or in a plain function | `Can't use 'super' outside of a class.` |
| `class Eclair { cook() { super.cook(); } }` | `Can't use 'super' in a class with no superclass.` |

Both are caught before the program runs (exit 65).

---

## 5. `init` and inheritance

A child class **without** its own `init` uses its parent's (because
`findMethod` looks upward). So it takes the same arguments:

```lox
class A { init(x) { this.x = x; } }
class B < A {}
print B(5).x;     // 5
```

A child class **with** its own `init` usually calls the parent's first:

```lox
class B < A {
  init(n) {
    super.init(n * 2);   // set up A's part of the object
    this.extra = 1;
  }
}
```

Lox does **not** call the parent's `init` for you. If the child's `init`
doesn't call `super.init(...)`, the parent's setup simply doesn't happen.

---

## 6. Errors

| Program | Kind | Message | Exit |
|---------|------|---------|------|
| `class A < {}` | syntax | `Error at '{': Expect superclass name.` | 65 |
| `super;` (in a subclass) | syntax | `Error at ';': Expect '.' after 'super'.` | 65 |
| `super.1;` | syntax | `Error at '1': Expect superclass method name.` | 65 |
| `class Oops < Oops {}` | resolver | `Error at 'Oops': A class can't inherit from itself.` | 65 |
| `super.m();` outside a class | resolver | `Error at 'super': Can't use 'super' outside of a class.` | 65 |
| `super.m();` in a class without `<` | resolver | `Error at 'super': Can't use 'super' in a class with no superclass.` | 65 |
| `var N = "str"; class S < N {}` | runtime | `Superclass must be a class.` | 70 |
| `super.nope()` | runtime | `Undefined property 'nope'.` | 70 |

---

## 7. Debugging tips

- **`parse` shows `super` calls:** `super.m(1)` -> `(call (super m) 1.0)`.
- **`super` runs the wrong method:** remember, `super` is the parent of the
  class **where the code is written**, not of the object's class. Check which
  class the `super.` is written inside.
- **`std::out_of_range` or `bad_variant_access` in `SuperExpr`:** the
  resolver's `super` / `this` scopes don't match the interpreter's
  environments (section 4.4). They must be created in the same order.
- **A parent's method isn't found:** `print` the class and check the `<` in
  its declaration. Also remember that a field with the same name hides the
  method ([classes.md](classes.md), section 5.3).

---

## 8. Features and test cases

| Feature | Example | Code involved |
|---------|---------|---------------|
| Parent and child classes | `class B < A {}`, `print B;` | `classDeclaration`, `superclass_` |
| Getting parent methods | `BostonCream().cook();` | `findMethod` looks upward |
| Replacing parent methods | the child's `cook()` wins | the order in `findMethod` |
| Inheritance errors | `class Oops < Oops {}`, `< "str"` | resolver check, `dynamic_pointer_cast` |
| Calling the parent's method | `super.cook();` | `SuperExpr`, the `super` scope |
| `super` in the wrong place | `super` outside a child class | `ClassType::SUBCLASS` |

This completes the book's tree-walk interpreter. All the guides, in order:
[lexer](lexer.md) -> [parser](parser.md) -> [evaluator](evaluator.md) ->
[statements](statements.md) -> [variables](variables.md) -> [scope](scope.md) ->
[control flow](control-flow.md) -> [functions](functions.md) ->
[resolver](resolver.md) -> [classes](classes.md) -> inheritance.
