# The resolver: checking variables before the program runs

**In one sentence:** before running anything, the resolver reads through the
whole program once and works out, for each variable, **exactly which
declaration it means**. It also catches some mistakes early.

This guide matches chapter 11 of *Crafting Interpreters*. It comes after
[functions.md](functions.md) and before [classes.md](classes.md).

Files covered:

| File | What it does | Book |
|------|--------------|------|
| [include/resolver/Resolver.hpp](../include/resolver/Resolver.hpp), [src/resolver/Resolver.cpp](../src/resolver/Resolver.cpp) | The resolver | 11.3, 11.5 |
| [include/interpreter/Interpreter.hpp](../include/interpreter/Interpreter.hpp), [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) (`resolve`, `locals_`, `lookUpVariable`) | Using what the resolver found | 11.4 |
| [include/interpreter/Environment.hpp](../include/interpreter/Environment.hpp), [src/interpreter/Environment.cpp](../src/interpreter/Environment.cpp) (`getAt`, `assignAt`, `ancestor`) | Jumping straight to the right environment | 11.4.1 |
| [include/common/ErrorReporter.hpp](../include/common/ErrorReporter.hpp), [src/common/ErrorReporter.cpp](../src/common/ErrorReporter.cpp) | Error messages, shared with the parser | 11.5 |
| [src/main.cpp](../src/main.cpp) (`runProgram`) | Where the resolver runs | 11.4 |

---

## 1. The big picture

```
 source ─▶ Scanner ─▶ Parser ─▶ Resolver ─▶ Interpreter
                         │          │            │
                       tree    distances      runs, using
                               + errors       the distances
```

The resolver is a new step **between** the parser and the interpreter. It
looks at the code **without running it**. (Checking code without running it is
called *static analysis*. Compilers do things like type checking at this
stage.)

It produces two things:

1. **A distance for each local variable.** For each place a variable is used,
   it works out how many blocks outward its declaration is. The interpreter
   saves these numbers and uses them to find variables directly.
2. **Errors** for code that's written correctly but makes no sense, like
   `return` outside a function. Just like syntax errors, they stop the program
   before anything runs (exit 65).

---

## 2. The problem being fixed

### 2.1 What "lexical scope" promises

[scope.md](scope.md) said Lox uses lexical scope: you can tell which variable a
name means **just by reading the code**.

The book puts the rule like this:

> A variable usage refers to the preceding declaration with the same name in
> the innermost scope that encloses the expression where the variable is used.

In plain words: **a name means the closest declaration above it, in the
blocks around it.** The important word is *above* (the book says
"preceding"). Which variable a name means is fixed by the written code, and it
should **never change** while the program runs.

### 2.2 How the previous chapter broke that promise

```lox
var a = "global";
{
  fun showA() { print a; }
  showA();
  var a = "block";
  showA();
}
```

Read the code. Inside `showA`, the only `a` declared **above** it is the
global one. So both calls should print `global`. But with only the code from
[functions.md](functions.md), it printed:

```
global
block
```

Why? `showA` remembers the **block's environment**, and that environment can
change:

1. First call: the block has no `a` yet. The search goes outward and finds the
   global `a`.
2. Then `var a = "block"` adds an `a` **to that same environment**.
3. Second call: the search finds the block's new `a` first.

The **same** `a` in the code meant two different variables at two different
times. Lexical scope promises that can't happen.

### 2.3 The fix: decide once, before running

The key insight: for any particular use of a variable, the declaration it
means is always **the same number of blocks away**.

So we **work out that number once, before running**, and then the interpreter
jumps exactly that many steps, instead of searching by name every time.

For `showA`, the resolver sees that when `a` is used, no block around it has
declared `a` yet. So this `a` is the **global** one, and it stays global
forever, no matter what gets added to the block later. Now both calls print
`global`.

---

## 3. How the resolver works

The resolver walks the tree just like the interpreter does, but it doesn't
**run** anything. That makes a big difference:

| | Interpreter | Resolver |
|-|-------------|----------|
| `if` | runs **one** branch | looks at **both** branches |
| `while` body | runs it 0 or more times | looks at it **once** |
| function body | runs it every time it's called | looks at it **once**, where it's declared, even if it's never called |
| `and` / `or` | might skip the right side | looks at **both** sides |
| Changes anything? | yes | no, it only takes notes |

While walking, it keeps a **stack of scopes**. Each scope stands for an
environment the interpreter **will** create when the code runs:

- a block `{ }` adds a scope;
- a function adds a scope for its parameters and body;
- the **global scope is not on the stack**. Global variables are still found by
  name at runtime, like before. This keeps globals relaxed: you can declare one
  twice, and a function can use a global that's declared further down.

Each scope is a map from a variable name to a true/false flag:

- `false` means "declared, but its starting value isn't ready yet";
- `true` means "fully ready to use".

That flag is what catches the first error in section 4.1.

---

## 4. Matching names to declarations

### 4.1 A declaration happens in two steps

```cpp
void Resolver::operator()(const VarStmt &stmt)
{
    declare(stmt.name);                  // scope["a"] = false   (exists, not ready)
    if (stmt.initializer)
        resolve(*stmt.initializer);      // a use of "a" here sees false -> error
    define(stmt.name);                   // scope["a"] = true    (ready)
}
```

1. **Declare:** add the name, marked "not ready".
2. Look at the starting value.
3. **Define:** mark the name "ready".

Splitting it in two lets the resolver catch this:

```lox
var a = "outer";
{
  var a = a;     // Error at 'a': Can't read local variable in its own initializer.
}
```

What did the programmer mean here: the outer `a`, or the new one being
created? It's almost certainly a mistake. So Lox reports an error instead of
guessing.

### 4.2 Finding a variable: counting steps outward

```cpp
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
    // not in any local scope -> global, nothing recorded
}
```

In words: start at the innermost scope and step outward. When you find the
name, tell the interpreter how many steps it took. If you never find it, it's
a global, so nothing is recorded.

An example:

```lox
fun outer() {           // scope 0: { x }           (function scope)
    var x = 1;
    fun mid() {         // scope 1: { inner }
        fun inner() {   // scope 2: { }
            x = x + 10; // x found in scope 0, from scope 2 -> distance 2
            return x;
        }
        return inner();
    }
    return mid();
}
```

Inside `inner`, the resolver looks in `inner`'s scope (no `x`), then `mid`'s
scope (no `x`), then `outer`'s scope (found it). That's 2 steps, so the
distance is 2.

When the program runs, `inner`'s environment is exactly 2 steps away from
`outer`'s, so the interpreter finds `x` immediately.

**This only works if the resolver's scopes match the interpreter's
environments exactly, one for one.** If the resolver added a scope that the
interpreter doesn't (or the other way round), every distance would be off by
one, and variables would be read from the wrong place. Here's how they line
up:

| Code | Resolver | Interpreter |
|------|----------|-------------|
| `{ ... }` | `beginScope` / `endScope` | `executeBlock` with a new `Environment` |
| function call | one scope for parameters and body (`resolveFunction`) | one `Environment` for parameters and body (`LoxFunction::call`) |
| `for` loop | (already turned into blocks by the parser) | the same blocks |

### 4.3 Functions

```cpp
void Resolver::operator()(const FunctionStmt &stmt)
{
    declare(stmt.name);
    define(stmt.name);        // defined *before* the body, so it can call itself
    resolveFunction(stmt, FunctionType::FUNCTION);
}
```

Unlike a variable, a function's name is marked "ready" **straight away**,
before its body is looked at. That way, the body can mention the function
itself, which is how recursion works.

### 4.4 Where the distances are kept

```cpp
std::unordered_map<const void *, int> locals_;    // in Interpreter
```

The interpreter keeps a map from **a node's memory address** to its distance.

Why use the address? Because the same name can be at different distances in
different places. Every node in the tree is a separate object with its own
address, so each use of a variable gets its own entry, even if the name is the
same.

---

## 5. Mistakes the resolver catches

### 5.1 Using a variable in its own starting value

`var a = a;` inside a block. See section 4.1.

### 5.2 Declaring the same name twice in one block

```cpp
void Resolver::declare(const Token &name)
{
    if (scopes_.empty()) return;                       // globals may be redeclared
    if (scopes_.back().contains(name.lexeme))
        error(name, "Already a variable with this name in this scope.");
    scopes_.back()[name.lexeme] = false;
}
```

```lox
{ var a = 1; var a = 2; }   // Error at 'a': Already a variable with this name in this scope.
fun f(a, a) {}               // same: parameters are locals
fun f(a) { var a = 1; }      // same: parameters and body share a scope
```

These are still fine:

- declaring a **global** twice: `var a = 1; var a = 2;`
- hiding a variable in an **inner** block: `var a = 1; { var a = 2; }`

Only two declarations of the same name in **the same local block** are an
error.

### 5.3 `return` outside a function

The resolver remembers whether it's currently inside a function:

```cpp
void Resolver::operator()(const ReturnStmt &stmt)
{
    if (currentFunction_ == FunctionType::NONE)
        error(stmt.keyword, "Can't return from top-level code.");
    ...
}
```

`resolveFunction` sets `currentFunction_` to `FUNCTION` while it looks at the
body, then sets it back to what it was before. Saving and restoring like this
makes functions inside functions work correctly.

### 5.4 How errors are reported

Resolver errors look just like syntax errors, because both use the same
`reportError()` function:

```
[line 1] Error at 'a': Already a variable with this name in this scope.
```

The resolver **doesn't stop** at the first error. It reports all of them. If
there were any, `runProgram` returns 65 and the interpreter never runs.

---

## 6. How the interpreter uses the distances

```cpp
const Value &Interpreter::lookUpVariable(const void *node, const Token &name)
{
    auto it = locals_.find(node);
    if (it != locals_.end())
        return environment_->getAt(it->second, name.lexeme);   // local: exact hop count
    return globals_->get(name);                                // global: by name, as before
}
```

In words:

- If the resolver recorded a distance, jump exactly that many environments
  outward and read the variable there.
- If not, it's a global. Look it up in the global environment by name.

Assignment works the same way, using `assignAt` and `globals_->assign`.

`ancestor` does the jumping. It simply follows the "enclosing" pointer
`distance` times:

```cpp
Environment &Environment::ancestor(int distance)
{
    Environment *environment = this;
    for (int i = 0; i < distance; i++)
        environment = environment->enclosing_.get();
    return *environment;
}
```

There's no searching and no "not found" case. The resolver already made sure
the variable is there.

Notice that "not recorded" means "global", and globals are looked up
**directly** in the global environment, **not** by searching outward from where
you are. That's what fixes `showA`. Even after the block adds its own `a`,
`showA`'s `a` goes straight to the global one.

---

## 7. Which commands use the resolver

| Command | Resolver? | Why |
|---------|-----------|-----|
| `tokenize`, `parse` | no | nothing runs |
| `evaluate` | no | a single expression has no blocks, so every variable is global anyway |
| `run` | **yes** | full programs have blocks and functions |

---

## 8. Errors

| Program | Message | Exit |
|---------|---------|------|
| `{ var a = a; }` | `Error at 'a': Can't read local variable in its own initializer.` | 65 |
| `{ var a; var a; }` | `Error at 'a': Already a variable with this name in this scope.` | 65 |
| `fun f(a, a) {}` | `Error at 'a': Already a variable with this name in this scope.` | 65 |
| `return 1;`, `{ return; }` | `Error at 'return': Can't return from top-level code.` | 65 |
| `var a = a;` (global) | runtime: `Undefined variable 'a'.` (globals aren't checked early) | 70 |

Every message starts with `[line N]`.

---

## 9. Debugging tips

- **A variable reads the wrong value:** check that every place the
  interpreter makes a new `Environment` has a matching `beginScope` in the
  resolver, and the other way round. One mismatch shifts every distance.
- **Put a breakpoint in `Interpreter::resolve`** to see each (node, distance)
  pair as it's saved. Or look at `locals_` just before `interpret` starts.
- **`std::out_of_range` from `getAt`:** a distance pointed at an environment
  that doesn't have that name. That's the same scope mismatch as above.
- **"Already a variable with this name" for a parameter:** a parameter and a
  `var` at the top of the function body are in the same scope. Rename one of
  them.

---

## 10. Features and test cases

| Feature | Example | Code involved |
|---------|---------|---------------|
| Finding the right variable | the `showA` program prints `global` twice | `resolveLocal`, `locals_`, `getAt` |
| Using a variable in its own starting value | `{ var a = a; }` -> exit 65 | the `declare` / `define` flags |
| Declaring twice | `{ var a; var a; }` -> exit 65 | `declare` |
| `return` outside a function | `return 1;` -> exit 65 | `currentFunction_` |

Next: [classes.md](classes.md) adds classes and objects.
