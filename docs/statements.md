# Statements: from one expression to a whole program

**In one sentence:** a program is a list of statements, like `print 1 + 2;`,
and the `run` command does them one after another, top to bottom.

This guide matches section 8.1 of *Crafting Interpreters*. It comes after
[evaluator.md](evaluator.md) and before [variables.md](variables.md).

Files covered:

| File | What it does | Book |
|------|--------------|------|
| [include/ast/Stmt.hpp](../include/ast/Stmt.hpp) | The kinds of statement node | 8.1.1 |
| [include/parser/Parser.hpp](../include/parser/Parser.hpp), [src/parser/Parser.cpp](../src/parser/Parser.cpp) (`parseProgram`, `statement`, `synchronize`) | Turns tokens into statements | 8.1.2, 6.3.3 |
| [include/interpreter/Interpreter.hpp](../include/interpreter/Interpreter.hpp), [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) (`execute`) | Runs statements | 8.1.3 |
| [src/main.cpp](../src/main.cpp) (`runProgram`) | Runs all the steps | 8.1.3 |

---

## 1. The big picture

```
 print "a";        ──▶  PrintStmt(Literal "a")         ──▶  a
 print 12 + 24;         PrintStmt(Binary + 12 24)            36
              Scanner  Parser                  Interpreter
```

Until now, every command handled just **one expression**. `run` handles a
**list of statements** and does them in order.

The scanner doesn't change, and neither does the expression code. Statements
are a new layer **on top of** expressions.

| Command | Input | Parser function | Interpreter function |
|---------|-------|-----------------|----------------------|
| `parse` | one expression | `parse()` | (prints the tree instead) |
| `evaluate` | one expression | `parse()` | `interpret(const Expr&)` |
| `run` | a whole program | `parseProgram()` | `interpret(const Program&)` |

---

## 2. Expressions vs. statements

What's the difference?

- An **expression** gives you a **value**. `12 + 24` gives `36`.
- A **statement** **does something**. `print 36;` writes to the screen.

A statement has no value. It changes something: it prints output now, and
later it will change variables too.

Lox has two kinds of statement so far:

| Statement | How you write it | What it does |
|-----------|------------------|--------------|
| print statement | `print <expression> ;` | work out the value, then print it |
| expression statement | `<expression> ;` | work out the value, then throw it away |

An expression statement like `1 + 2;` seems pointless right now. It becomes
useful once expressions can **do** things, like calling a function
(`sayHi();`) or changing a variable (`x = 5;`).

The `;` marks the **end** of each statement. That's how the parser knows where
one statement stops and the next one starts.

### 2.1 Grammar

The new rules sit **above** `expression` and use it as it is:

```
program    -> statement* EOF ;
statement  -> exprStmt | printStmt ;
exprStmt   -> expression ";" ;
printStmt  -> "print" expression ";" ;

expression -> equality ;              ← everything from parser.md, unchanged
...
```

In words: "a program is any number of statements, then the end of the file.
A statement is either an expression statement or a print statement."

**Changes later:** `program` becomes `declaration* EOF` in
[variables.md](variables.md), and `statement` gets more choices in later
guides. The final rules are in [parser.md](parser.md), section 2.4.

---

## 3. Statement nodes

Statements get their own node types in [Stmt.hpp](../include/ast/Stmt.hpp),
built the same way as expressions in [Expr.hpp](../include/ast/Expr.hpp):

| Grammar | Node | Field |
|---------|------|-------|
| `exprStmt -> expression ";"` | `ExpressionStmt` | `expression` |
| `printStmt -> "print" expression ";"` | `PrintStmt` | `expression` |
| (either one) | `Stmt { std::variant<ExpressionStmt, PrintStmt> node; }` | |
| `program -> statement* EOF` | `Program = std::vector<StmtPtr>` | |

Why keep statements and expressions separate? Because they're allowed in
different places. You can't write `1 + print 2`. Since a `BinaryExpr` only
holds expressions (`ExprPtr`), the compiler won't even let you put a statement
there by mistake.

---

## 4. Parsing statements

It's the same recipe as in [parser.md](parser.md), section 4: one function per
rule.

```cpp
Program Parser::parseProgram()          // program -> statement* EOF ;
{
    Program statements;
    while (!isAtEnd())                  //   statement*  (until EOF)
        statements.push_back(statement());   // (error handling: section 4.1)
    return statements;
}

StmtPtr Parser::statement()             // statement -> exprStmt | printStmt ;
{
    if (match({TokenType::PRINT}))      //   "print" decides which alternative
        return printStatement();
    return expressionStatement();       //   anything else must be an expression
}

StmtPtr Parser::printStatement()        // printStmt -> "print" expression ";" ;
{
    ExprPtr value = expression();
    consume(TokenType::SEMICOLON, "Expect ';' after value.");
    return makePrintStmt(std::move(value));
}
```

The **first token** decides what kind of statement it is. If it's `print`, it's
a print statement. Anything else must be an expression statement.

### 4.1 Finding more than one error at a time

With one expression, it was fine to stop at the first error. But a program can
have many statements. If the parser stopped at the first mistake, you'd have
to fix errors one at a time, running again after each fix.

So after an error, the parser **skips ahead to the next statement and keeps
going**. The book calls this *panic mode*. Here's how it works:

1. On a syntax error, `error()` prints the message and throws `ParseError`.
2. `parseProgram()` catches it, **for each statement separately**:
   ```cpp
   try { statements.push_back(statement()); }
   catch (const ParseError &) { synchronize(); }
   ```
3. `synchronize()` throws away tokens until it reaches a spot where a new
   statement probably starts:
   - just **after** a `;`, or
   - just **before** a keyword that starts a statement (`print`, `var`, `if`,
     `while`, `for`, `fun`, `class`, `return`).
4. Parsing carries on from there, so later errors are still found.

Example: `print (; print );` gives two errors in one run:

```
[line 1] Error at ';': Expect expression.     ← first statement
[line 1] Error at ')': Expect expression.     ← second statement, found after synchronizing
```

If there's **any** syntax error, `runProgram` exits with **65** and **runs
nothing at all**. Lox never runs half of a broken program.

---

## 5. Running statements

The Interpreter handles statements the same way it handles expressions (with
`std::visit`). The difference is that statement functions return `void`,
because a statement has no value.

```cpp
void Interpreter::execute(const Stmt &stmt)
{
    std::visit(*this, stmt.node);              // picks the overload below
}

void Interpreter::operator()(const ExpressionStmt &stmt)
{
    evaluate(*stmt.expression);                // value thrown away
}

void Interpreter::operator()(const PrintStmt &stmt)
{
    Value value = evaluate(*stmt.expression);
    std::cout << stringify(value) << std::endl;   // the effect
}
```

So `Interpreter` now has two groups of `operator()` functions:

- ones that take an **expression** node and return a `Value`,
- ones that take a **statement** node and return nothing.

Because they take different types, C++ never mixes them up.

Running a program is just a loop:

```cpp
void Interpreter::interpret(const Program &program)
{
    try {
        for (const StmtPtr &stmt : program)
            execute(*stmt);
    } catch (const RuntimeError &error) { ... report, exit 70 ... }
}
```

**A runtime error stops the program**, but anything already printed stays
printed:

```
print "line1";        -> prints line1
print "x" * 2;        -> Operands must be numbers.  [line 2]   exit 70
print "never";        -> not run
```

---

## 6. Errors and exit codes

| Program | Kind of error | Output | Exit |
|---------|---------------|--------|------|
| `print;` | syntax | `[line 1] Error at ';': Expect expression.` | 65 |
| `print 1` | syntax | `[line 1] Error at end: Expect ';' after value.` | 65 |
| `1 + 2` | syntax | `[line 1] Error at end: Expect ';' after expression.` | 65 |
| `print $;` | lexical | `[line 1] Error: Unexpected character: $`, then `[line 1] Error at ';': Expect expression.` | 65 |
| `print -"x";` | runtime | `Operand must be a number.` then `[line 1]` | 70 |

Why does `print $;` give two errors? The scanner reports the `$` and drops it.
So the parser sees `print ;`, which is missing an expression.

---

## 7. Debugging tips

- **"Expect ';' after ..." where you didn't expect it:** usually the expression
  before it ended earlier than you thought. Run `parse` on just that expression
  to check.
- **Lots of errors from one small mistake:** `synchronize()` stopped in the
  wrong place. Put a breakpoint in it and watch `peek()`.
- **Nothing printed, but exit code 0:** the program only had expression
  statements (like `1 + 2;`). They calculate a value but don't print it. That's
  expected.
- **Some output, then exit 70:** also expected. The statements before the
  runtime error already ran.

---

## 8. Features and test cases

| Feature | Example | Code involved |
|---------|---------|---------------|
| Print output | `print "Hello, World!";` -> `Hello, World!`; `print;` -> exit 65 | `printStatement()`, `PrintStmt` |
| Several statements | `print "a"; print "b";` -> two lines | the loop in `parseProgram()` |
| Expression statements | `1 + 2; print 3;` -> `3` | `expressionStatement()`, `ExpressionStmt` |
| Runtime error part-way | `print 1; print -"x";` -> `1`, exit 70 | `interpret(const Program&)` |

Next: [variables.md](variables.md) adds `var` and a place to store variable
values.
