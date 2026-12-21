# Control flow: making choices and repeating

**In one sentence:** `if` lets a program **skip** code, `while` and `for` let
it **repeat** code, and `and` / `or` combine conditions.

This guide matches chapter 9 of *Crafting Interpreters*. It comes after
[scope.md](scope.md) and before [functions.md](functions.md).

Files covered:

| File                                                                                                                                | What it does                  | Book     |
| ----------------------------------------------------------------------------------------------------------------------------------- | ----------------------------- | -------- |
| [include/ast/Stmt.hpp](../include/ast/Stmt.hpp) (`IfStmt`, `WhileStmt`)                                                          | Statement nodes               | 9.2, 9.4 |
| [include/ast/Expr.hpp](../include/ast/Expr.hpp) (`LogicalExpr`)                                                                    | The node for `and` / `or` | 9.3      |
| [src/parser/Parser.cpp](../src/parser/Parser.cpp) (`ifStatement`, `whileStatement`, `forStatement`, `logicOr`, `logicAnd`) | Parsing                       | 9.2–9.5 |
| [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) (`IfStmt`, `WhileStmt`, `LogicalExpr` cases)             | Running                       | 9.2–9.4 |

---

## 1. The big picture

Until now, every statement ran exactly once, from top to bottom. **Control
flow** changes that:

| Feature                      | Kind       | Node                              | What runs                            |
| ---------------------------- | ---------- | --------------------------------- | ------------------------------------ |
| `if (c) a else b`          | statement  | `IfStmt`                        | `a` **or** `b`, never both |
| `while (c) body`           | statement  | `WhileStmt`                     | `body`, zero or more times         |
| `for (init; c; step) body` | statement  | *none*: turned into a `while` | like `while`                       |
| `a and b`, `a or b`      | expression | `LogicalExpr`                   | `b` only if it's needed            |

A fun fact: with variables, `if` and `while`, Lox can now compute **anything**
any other programming language can. (The book calls this being *Turing
complete*.) Everything after this, like functions and classes, makes
programming easier, but doesn't add raw power.

The new grammar rules:

```
statement  -> exprStmt | forStmt | ifStmt | printStmt | whileStmt | block ;
ifStmt     -> "if" "(" expression ")" statement ( "else" statement )? ;
whileStmt  -> "while" "(" expression ")" statement ;
forStmt    -> "for" "(" ( varDecl | exprStmt | ";" ) expression? ";" expression? ")" statement ;

assignment -> IDENTIFIER "=" assignment | logic_or ;
logic_or   -> logic_and ( "or" logic_and )* ;
logic_and  -> equality ( "and" equality )* ;
```

**Changes later:** [functions.md](functions.md) adds `returnStmt` to
`statement`, and [classes.md](classes.md) changes `assignment` to
`( call "." )? IDENTIFIER "=" assignment | logic_or` so you can assign to
fields. The final rules are in [parser.md](parser.md), section 2.4.

---

## 2. `if` and `else`

### 2.1 How it works

`if` works out its condition, then runs **one** of its two branches. The
`else` part is optional.

It decides using the "counts as true" rule from
[evaluator.md](evaluator.md), section 2.2: only `nil` and `false` count as
false.

**`else if` isn't a special feature.** An `else` is followed by a statement,
and an `if` *is* a statement. So this:

```lox
if (x == 1) print "one"; else if (x == 2) print "two"; else print "other";
```

is really an `if` inside the `else` of another `if`:

```
IfStmt(x == 1)
 ├─ then: print "one"
 └─ else: IfStmt(x == 2)
           ├─ then: print "two"
           └─ else: print "other"
```

### 2.2 Which `if` does an `else` belong to?

```lox
if (first) if (second) print "a"; else print "b";
```

There are two `if`s and one `else`. Which `if` gets the `else`? Lox (like C
and Java) gives it to the **nearest** `if`: here, `if (second)`.

The parser gets this right without any special code. The inner `if` is parsed
first, sees the `else`, and grabs it straight away.

(The book calls this the *dangling else* problem.)

### 2.3 The code

```cpp
StmtPtr Parser::ifStatement()                         // after "if"
{
    consume(TokenType::LEFT_PAREN, "Expect '(' after 'if'.");
    ExprPtr condition = expression();
    consume(TokenType::RIGHT_PAREN, "Expect ')' after if condition.");
    StmtPtr thenBranch = statement();

    StmtPtr elseBranch = nullptr;                     // ( "else" statement )?
    if (match({TokenType::ELSE}))                     // eager -> nearest if
        elseBranch = statement();

    return makeIfStmt(...);
}

void Interpreter::operator()(const IfStmt &stmt)
{
    if (isTruthy(evaluate(*stmt.condition)))
        execute(*stmt.thenBranch);
    else if (stmt.elseBranch)
        execute(*stmt.elseBranch);
}
```

Notice that Lox's `if` is run using C++'s own `if`. That's how a tree-walk
interpreter works: each Lox feature is carried out by the matching C++
feature.

The branches use `statement()`, **not** `declaration()`. So
`if (x) var y = 1;` is a syntax error. If it were allowed, `y` would only
exist in one branch, which would be confusing. Use a block instead:
`if (x) { var y = 1; }`.

---

## 3. `and` and `or`

### 3.1 Stopping early

`and` and `or` look like normal operators, but they **don't always work out
both sides**. If the left side already decides the answer, the right side is
skipped:

| Expression      | Does the left side decide? | Is the right side run?       |
| --------------- | -------------------------- | ---------------------------- |
| `false and X` | yes: the answer is false   | **no**                 |
| `true and X`  | no                         | yes, and the answer is `X` |
| `true or X`   | yes: the answer is true    | **no**                 |
| `false or X`  | no                         | yes, and the answer is `X` |

This is called **short-circuiting**. It matters when the right side does
something, or could fail:

```lox
var a = 1;
false and (a = 2);   // assignment never runs
print a;             // 1
```

They also **give back one of the two values**, not just `true` or `false`.
The answer is whichever side decided it:

```lox
print nil or "yes";  // yes
print 1 and 2;       // 2
print "hi" or 2;     // hi
```

### 3.2 Why they need their own node

A `BinaryExpr` always works out **both** sides first, before doing anything
([evaluator.md](evaluator.md), section 3.3). `and` and `or` need to work out
the right side **later, or not at all**. So they get their own node type,
`LogicalExpr`, with its own code.

### 3.3 Precedence

`or` is weaker than `and`, and `and` is weaker than `==`. So they sit between
`assignment` and `equality`:

| Code             | Tree                 |
| ---------------- | -------------------- |
| `a or b and c` | `(or a (and b c))` |
| `a and b or c` | `(or (and a b) c)` |
| `x == 1 or y`  | `(or (== x 1) y)`  |

The parser functions look just like the other operator rules
([parser.md](parser.md), section 4.3), but build a `LogicalExpr`.

### 3.4 The code

```cpp
Value Interpreter::operator()(const LogicalExpr &expr)
{
    Value left = evaluate(*expr.left);                 // always evaluated

    if (expr.op.type == TokenType::OR) {
        if (isTruthy(left)) return left;               // true or ... -> done
    } else {
        if (!isTruthy(left)) return left;              // false and ... -> done
    }

    return evaluate(*expr.right);                      // only now, if needed
}
```

Always work out the left side. If it already decides the answer, return it.
Only otherwise work out the right side.

---

## 4. `while`

### 4.1 How it works

`while` checks its condition **before each round**. If the condition is false
right at the start, the body never runs at all.

### 4.2 The code

```cpp
StmtPtr Parser::whileStatement()                      // after "while"
{
    consume(TokenType::LEFT_PAREN, "Expect '(' after 'while'.");
    ExprPtr condition = expression();
    consume(TokenType::RIGHT_PAREN, "Expect ')' after condition.");
    StmtPtr body = statement();
    return makeWhileStmt(std::move(condition), std::move(body));
}

void Interpreter::operator()(const WhileStmt &stmt)
{
    while (isTruthy(evaluate(*stmt.condition)))      // re-evaluated every time
        execute(*stmt.body);
}
```

The condition is a tree that gets worked out **again** on every round, so it
always sees the variables' **current** values. That's how `i = i + 1` in the
body eventually makes `i < 3` false and ends the loop.

---

## 5. `for`

### 5.1 A `for` loop is a `while` loop in disguise

A `for` loop is just a shorter way to write a common kind of `while` loop:

```lox
for (var i = 0; i < 3; i = i + 1) print i;
```

means exactly the same as:

```lox
{
    var i = 0;               // initializer: runs once
    while (i < 3) {          // condition: checked before each iteration
        print i;             // body
        i = i + 1;           // increment: after each iteration
    }
}
```

A shortcut like this, which doesn't let you do anything new but is nicer to
write, is called **syntactic sugar**. Turning it back into the plain form is
called **desugaring**.

The parser does this rewrite straight away. So:

- there's **no `ForStmt` node** in the tree, and
- the interpreter has **no code for `for`** at all. It just runs the block and
  the `while` that the parser built.

The outer `{ }` keeps the loop variable **inside the loop**:

```lox
for (var i = 0; i < 2; i = i + 1) print i;
print i;                     // Undefined variable 'i'.
```

### 5.2 Leaving parts out

All three parts in the brackets are optional:

| Left out                           | What the parser builds                |
| ---------------------------------- | ------------------------------------- |
| the start `for (; ...)`          | no outer block                        |
| the condition `for (...; ; ...)` | `while (true)`, which loops forever |
| the step `for (...; ...; )`      | nothing added after the body          |

So `for (;;) { }` loops forever.

### 5.3 The code

```cpp
StmtPtr Parser::forStatement()                       // after "for"
{
    consume(TokenType::LEFT_PAREN, "Expect '(' after 'for'.");

    StmtPtr initializer = ...;   // ";" -> nullptr, "var" -> varDeclaration(), else expressionStatement()
    ExprPtr condition   = ...;   // nullptr if the next token is ";"
    consume(TokenType::SEMICOLON, "Expect ';' after loop condition.");
    ExprPtr increment   = ...;   // nullptr if the next token is ")"
    consume(TokenType::RIGHT_PAREN, "Expect ')' after for clauses.");
    StmtPtr body = statement();

    // Build the while loop from the inside out:
    if (increment)    body = { body; increment; }              // a BlockStmt
    if (!condition)   condition = true;                        // a LiteralExpr
                      body = while (condition) body;           // a WhileStmt
    if (initializer)  body = { initializer; body; }            // a BlockStmt
    return body;
}
```

(This is shortened to show the idea. The real code builds the nodes with
`make...` helpers.)

It builds the loop **from the inside out**:

1. If there's a step, put it after the body.
2. If there's no condition, use `true`.
3. Wrap it all in a `while`.
4. If there's a starting part, put it before the `while`, inside a block.

The starting part is read by `varDeclaration()` or `expressionStatement()`,
and those already read their own `;`. That's why the grammar lists `";"` as a
separate choice, for when the starting part is empty.

---

## 6. Errors

| Program                               | Output                                               | Exit |
| ------------------------------------- | ---------------------------------------------------- | ---- |
| `if true print 1;`                  | `Error at 'true': Expect '(' after 'if'.`          | 65   |
| `if (true print 1;`                 | `Error at 'print': Expect ')' after if condition.` | 65   |
| `if (true) var x = 1;`              | `Error at 'var': Expect expression.`               | 65   |
| `while true) ...`                   | `Error at 'true': Expect '(' after 'while'.`       | 65   |
| `while (true print 1;`              | `Error at 'print': Expect ')' after condition.`    | 65   |
| `for var i ...`                     | `Error at 'var': Expect '(' after 'for'.`          | 65   |
| `for (var i = 0; i < 1 ) ...`       | `Error at ')': Expect ';' after loop condition.`   | 65   |
| `for (...; ...; i = i + 1 print i;` | `Error at 'print': Expect ')' after for clauses.`  | 65   |
| `if (-"x") print 1;`                | runtime: `Operand must be a number.`               | 70   |

Every syntax error starts with `[line N]`.

Some broken `for` loops print **two** errors. After the first error, the
parser skips ahead to the next `;` ([statements.md](statements.md),
section 4.1). The leftover piece of the loop (like `i < 1;)`) isn't a valid
statement either, so it causes a second error. The book's interpreter does the
same. The first error is the one that matters.

---

## 7. Debugging tips

- **Run `parse` on a condition** to see how `and` / `or` were grouped:
  `a or b and c` -> `(or a (and b c))`.
- **The loop never ends:** the condition never becomes false. Check that the
  body (or the `for` step) really changes a variable the condition uses.
- **"Undefined variable" right after a `for` loop:** that's expected. The loop
  variable only exists inside the loop. Declare it before the loop if you need
  it afterwards.
- **An `else` runs when you didn't expect it:** remember it belongs to the
  **nearest** `if`. Add braces to make it clear which `if` you mean.
- **Put a breakpoint in `operator()(const WhileStmt&)`.** Each time around the
  C++ `while` is one round of the Lox loop.

---

## 8. Features and test cases

| Feature              | Example                                           | Code involved                       |
| -------------------- | ------------------------------------------------- | ----------------------------------- |
| `if`               | `if (true) print "good";`                       | `ifStatement()`, `IfStmt`       |
| `else`             | `if (false) print "a"; else print "b";`         | `elseBranch`                      |
| `else if`          | `if (x == 1) ... else if (x == 2) ... else ...` | an `IfStmt` inside an `IfStmt`  |
| `if` inside `if` | `if (true) if (false) ... else ...`             | `else` goes to the nearest `if` |
| `or`               | `print nil or "yes";` -> `yes`                | `logicOr()`, `LogicalExpr`      |
| `and`              | `print 1 and 2;` -> `2`                       | `logicAnd()`, `LogicalExpr`     |
| `while`            | `while (i < 3) { ... }`                         | `whileStatement()`, `WhileStmt` |
| `for`              | `for (var i = 0; i < 3; i = i + 1) ...`         | `forStatement()` rewriting        |
| Syntax errors        | `if true ...`, `for (;; ...` -> exit 65       | the `consume` messages above      |

Next: [functions.md](functions.md) adds calls, `fun`, `return` and closures.
