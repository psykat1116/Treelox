# Blocks and scope: where a variable can be seen

**In one sentence:** a `{ ... }` block makes a new, smaller space for
variables, and anything declared inside it disappears when the block ends.

This guide matches section 8.5 of *Crafting Interpreters*. It comes after
[variables.md](variables.md) and before [control-flow.md](control-flow.md).

Files covered:

| File | What it does | Book |
|------|--------------|------|
| [include/ast/Stmt.hpp](../include/ast/Stmt.hpp) (`BlockStmt`) | The block node | 8.5.2 |
| [src/parser/Parser.cpp](../src/parser/Parser.cpp) (`statement`, `block`) | Parsing `{ ... }` | 8.5.2 |
| [include/interpreter/Environment.hpp](../include/interpreter/Environment.hpp), [src/interpreter/Environment.cpp](../src/interpreter/Environment.cpp) | Environments linked in a chain | 8.5.1 |
| [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) (`executeBlock`, `BlockStmt` case) | Entering and leaving a block | 8.5.2 |

---

## 1. The big picture

```lox
var a = "global";
{
    var a = "inner";
    print a;          // inner
}
print a;              // global
```

The block has **its own** `a`. While the block runs, `a` means the inner one.
When the block ends, the inner `a` is thrown away and the outer `a` is back.

To make this work, the single environment (the table of variables) from
[variables.md](variables.md) becomes a **chain** of environments, one for each
block we're currently inside:

```
 while inside the block:            after the block:

 ┌─────────────────┐                ┌─────────────────┐
 │ block           │                │ global          │  ◀── current
 │  a -> "inner"    │  ◀── current   │  a -> "global"   │
 └────────┬────────┘                └─────────────────┘
          │ enclosing
 ┌────────▼────────┐
 │ global          │
 │  a -> "global"   │
 └─────────────────┘
```

Each box points to the box **around** it. To find a variable, you start at the
current box and follow the arrows outward until you find it.

---

## 2. Key ideas

### 2.1 Scope

A variable's **scope** is the part of the code where you can use it.

In Lox, a variable can be used from the line where it's declared until the
`}` that closes its block. That includes any blocks inside that one.

```lox
{
    var outer = 1;
    {
        var inner = 2;
        print outer + inner;   // both visible: inner block is inside outer
    }
    print inner;               // error: inner's block has ended
}
```

You can tell which variable a name means **just by reading the code**: look
at the braces around it. This is called **lexical scope** ("lexical" means
"based on the written text").

### 2.2 Shadowing

If a block declares a name that already exists outside, the new one
**shadows** (hides) the outer one. Inside the block, the name means the inner
variable. The outer one isn't changed; it's just hidden until the block ends.

Watch out for the difference between **declaring** and **assigning**:

| Code inside the block | What happens to the outer `a` |
|-----------------------|-------------------------------|
| `{ var a = 2; }` | nothing: a **new** `a` is made inside the block, then thrown away |
| `{ a = 2; }` | it changes: assignment finds the existing outer `a` and updates it |

### 2.3 Environments in a chain

How do we make "visible inside, gone after"? With a chain of environments:

- Each environment holds its own variables, plus a pointer to the environment
  **around** it (called the *enclosing* environment).
- The global environment is the outermost one, so it has no pointer.
- Entering a block makes a new environment that points to the current one.
- Leaving the block goes back to the one it points to. The block's environment
  and all its variables are thrown away.

The three operations use the chain differently:

| Operation | Where it looks | Why |
|-----------|----------------|-----|
| `define` (`var a`) | **only the current block** | a declaration always makes a new variable right here; that's what makes shadowing work |
| `get` (`a`) | current block, then the one around it, then the next... | use the **closest** variable with that name |
| `assign` (`a = 1`) | same search as `get` | change the closest variable with that name |

---

## 3. Parsing blocks

```
statement -> exprStmt | printStmt | block ;
block     -> "{" declaration* "}" ;
```

(`statement` gets more choices in later guides. The final rules are in
[parser.md](parser.md), section 2.4. The `block` rule never changes.)

A block holds **declarations**, not just statements, because you can declare
variables inside it. And a block is itself a statement, so blocks can go
inside blocks: `{ { } }`.

```cpp
StmtPtr Parser::statement()
{
    if (match({TokenType::PRINT}))      return printStatement();
    if (match({TokenType::LEFT_BRACE})) return makeBlockStmt(block());   // "{" starts a block
    return expressionStatement();
}

std::vector<StmtPtr> Parser::block()   // called after "{"
{
    std::vector<StmtPtr> statements;
    while (!check(TokenType::RIGHT_BRACE) && !isAtEnd())    // declaration*
    {
        StmtPtr stmt = declaration();
        if (stmt) statements.push_back(std::move(stmt));
    }
    consume(TokenType::RIGHT_BRACE, "Expect '}' after block.");
    return statements;
}
```

In words: after the `{`, keep reading declarations until you see `}`. Then
the `}` must be there.

The `!isAtEnd()` check is important. If someone forgets the `}`, the loop
would otherwise try to read past the end of the file forever. With the check,
the loop stops at the end, and `consume` reports the missing brace:

```
[line 6] Error at end: Expect '}' after block.        exit 65
```

`block()` returns a plain list of statements, not a `BlockStmt`. That's so
function bodies can reuse it later ([functions.md](functions.md)).

---

## 4. The chained environment

```cpp
class Environment
{
public:
    explicit Environment(std::shared_ptr<Environment> enclosing = nullptr);
    void define(const std::string &name, Value value);   // this scope only
    void assign(const Token &name, Value value);         // walks outward
    const Value &get(const Token &name) const;           // walks outward
private:
    std::unordered_map<std::string, Value> values_;
    std::shared_ptr<Environment> enclosing_;             // nullptr for globals
};
```

Walking outward is just "if it's not here, ask the one around me":

```cpp
const Value &Environment::get(const Token &name) const
{
    auto it = values_.find(name.lexeme);
    if (it != values_.end()) return it->second;          // found in this scope
    if (enclosing_)          return enclosing_->get(name);  // try the parent
    throw RuntimeError(name, "Undefined variable '" + name.lexeme + "'.");  // reached globals: give up
}
```

**Why `shared_ptr`?** An environment must stay alive as long as anything
still points to it. A `shared_ptr` deletes the environment automatically once
nothing needs it any more.

Right now a block's environment always ends with the block, so this might
seem like overkill. But with functions ([functions.md](functions.md)), a
function can keep using an environment **after** its block has ended. Then
`shared_ptr` is exactly what we need.

---

## 5. Entering and leaving a block

The interpreter keeps a pointer to the **current** environment. A block swaps
in a new one while its statements run, then puts the old one back:

```cpp
void Interpreter::operator()(const BlockStmt &stmt)
{
    executeBlock(stmt.statements, std::make_shared<Environment>(environment_));  // parent = current
}

void Interpreter::executeBlock(const std::vector<StmtPtr> &statements,
                               std::shared_ptr<Environment> environment)
{
    struct ScopeGuard {                       // restores the old scope on exit
        std::shared_ptr<Environment> &current;
        std::shared_ptr<Environment> previous;
        ~ScopeGuard() { current = std::move(previous); }
    } guard{environment_, environment_};

    environment_ = std::move(environment);    // enter the block's scope
    for (const StmtPtr &stmt : statements)
        execute(*stmt);
}                                             // guard's destructor: back to the parent
```

In words:

1. Make a new environment whose parent is the current one.
2. Remember the current one (in `guard`).
3. Switch to the new one and run the block's statements.
4. When the function ends, `guard` switches back.

### 5.1 Putting things back, even after an error

What if a statement inside the block causes a runtime error? The exception
jumps straight out of `executeBlock`. We **still** need to switch back to the
old environment, or the interpreter would be stuck inside the block.

The book (in Java) uses `try { ... } finally { restore }`. C++ has no
`finally`. Instead, C++ uses a trick called **RAII**: put the clean-up code in
a **destructor**.

A destructor always runs when a local object goes away, whether the function
ends normally or an exception is flying through. So `ScopeGuard`'s destructor
always puts the old environment back.

### 5.2 Step by step

```lox
var a = 1;
{
    var a = a + 1;
    print a;
}
print a;
```

| Step | Environment chain | Output |
|------|-------------------|--------|
| `var a = 1;` | global `{a: 1}` | |
| enter block | block `{}` -> global `{a: 1}` | |
| `var a = a + 1;` | first, the right side reads `a`: not in block, so try global -> 1. Then `define` adds the new `a` to the block: block `{a: 2}` -> global `{a: 1}` | |
| `print a;` | finds the block's `a` first | `2` |
| leave block | global `{a: 1}` (the block's environment is gone) | |
| `print a;` | | `1` |

The value is worked out **before** the new `a` is added, so `a + 1` still
sees the outer `a`.

(Later, [resolver.md](resolver.md) makes this case an error, because it's
almost always a mistake.)

---

## 6. Errors

| Program | Kind | Output | Exit |
|---------|------|--------|------|
| `{ print 1;` (no `}`) | syntax | `[line N] Error at end: Expect '}' after block.` | 65 |
| `}` on its own | syntax | `[line 1] Error at '}': Expect expression.` | 65 |
| `{ var x = 1; } print x;` | runtime | `Undefined variable 'x'.` then `[line 1]` | 70 |

---

## 7. Debugging tips

- **A variable is still visible after its block:** check that `define` only
  writes to this environment's `values_`, and never to the parent.
- **An outer variable didn't change after a block:** the block probably used
  `var a = ...` (a new variable that hides the outer one) instead of
  `a = ...` (which changes the outer one).
- **In the debugger,** follow `environment_->enclosing_->enclosing_...`. Each
  step outward is one `}` further out in the code.
- **Wrong variables after a runtime error inside a block:** check the
  `ScopeGuard` in `executeBlock`.

---

## 8. Features and test cases

| Feature | Example | Code involved |
|---------|---------|---------------|
| Blocks | `{ var foo = "before"; print foo; }`, a `{` never closed -> exit 65 | `block()`, `BlockStmt` |
| Scopes | hiding a variable, nested blocks, changing an outer variable | the `Environment` chain, `executeBlock` |

Next: [control-flow.md](control-flow.md) adds `if`, `while`, `for`, `and`
and `or`.
