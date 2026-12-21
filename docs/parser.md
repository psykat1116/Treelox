# The parser: turning words into a tree

**In one sentence:** the parser takes the flat list of tokens from the lexer and works out how they fit together, building a **tree** that shows what the code means.

This guide matches chapters 5 and 6 of *Crafting Interpreters*. It comes after [lexer.md](lexer.md) and before [evaluator.md](evaluator.md).

This is the hardest idea in the series, so take it slowly. Once it clicks, every later chapter just adds more of the same.

Files covered:

| File                                                                                                           | What it does                        | Book     |
| -------------------------------------------------------------------------------------------------------------- | ----------------------------------- | -------- |
| [include/ast/Expr.hpp](../include/ast/Expr.hpp)                                                                 | The kinds of node the tree can have | 5.2      |
| [include/parser/Parser.hpp](../include/parser/Parser.hpp), [src/parser/Parser.cpp](../src/parser/Parser.cpp)     | Turns tokens into a tree            | 6.1–6.3 |
| [include/ast/AstPrinter.hpp](../include/ast/AstPrinter.hpp), [src/ast/AstPrinter.cpp](../src/ast/AstPrinter.cpp) | Prints a tree as text               | 5.4      |
| [src/main.cpp](../src/main.cpp) (`runParse`)                                                                  | Runs all the steps                  | 6.4      |

---

## 1. The big picture

```
 source text        tokens                         tree                    output
 "1 + 2 * 3"  ──▶  NUMBER PLUS NUMBER STAR  ──▶        +           ──▶  (+ 1.0 (* 2.0 3.0))
             Scanner  NUMBER EOF            Parser    / \       AstPrinter
                                                     1   *
                                                        / \
                                                       2   3
```

Three steps:

1. The **scanner** cuts the text into tokens. It has no idea how they relate.
2. The **parser** figures out how the tokens fit together and builds a **tree**. The tree shows things the flat list can't, such as "do the multiplication first, then the addition".
3. The **AST printer** prints the tree with brackets everywhere, so you can see the shape the parser chose.

Why a tree? Look at the picture. `*` sits **below** `+`. To work out `+`, you first need both of its children, so you must work out `*` first. The tree's shape *is* the order of operations. Later, the interpreter walks this same tree to calculate the answer instead of printing it.

Here is the code (`runParse` in [main.cpp](../src/main.cpp)):

```cpp
Scanner scanner(readFile(filename));
std::vector<Token> tokens = scanner.scanTokens();   // text   -> tokens
Parser parser(std::move(tokens));
ExprPtr expr = parser.parse();                      // tokens -> tree
std::cout << AstPrinter().print(*expr);             // tree   -> text
```

---

## 2. Grammar: the rules of the language

### 2.1 What a grammar is

A **grammar** is a set of rules that say which token orders are allowed. Each rule has a name and says what that thing can be made of:

```
unary -> ( "!" | "-" ) unary | primary ;
```

Read it out loud: *"a `unary` is either a `!` or `-` followed by another `unary`, or it is a `primary`."*

There are two kinds of things in a rule:

- **Actual tokens**, written in quotes or capitals: `"!"`, `NUMBER`. These are the leaves of the tree.
- **Names of other rules**: `unary`, `primary`. These get expanded further.

(The book calls these *terminals* and *nonterminals*, and calls this a *context-free grammar*. You don't need to remember the names.)

The symbols used in rules:

| Symbol       | Meaning                   | Example                |
| ------------ | ------------------------- | ---------------------- |
| `a b`      | `a`, then `b`         | `"(" expression ")"` |
| `a \| b`    | `a` **or** `b`  | `"true" \| "false"`   |
| `( ... )*` | repeat zero or more times | `( "+" factor )*`    |
| `( ... )?` | optional                  | —                     |

### 2.2 The grammar for Lox expressions

This guide starts with the smallest version of the grammar: just maths, comparisons and brackets. The rules start with the operators that bind **weakest**:

```
expression -> equality ;
equality   -> comparison ( ( "!=" | "==" ) comparison )* ;
comparison -> term ( ( ">" | ">=" | "<" | "<=" ) term )* ;
term       -> factor ( ( "-" | "+" ) factor )* ;
factor     -> unary ( ( "/" | "*" ) unary )* ;
unary      -> ( "!" | "-" ) unary | primary ;
primary    -> NUMBER | STRING | "true" | "false" | "nil" | "(" expression ")" ;
```

**Each line is one function** in the parser. Later guides grow this grammar one piece at a time. The finished version, exactly as the code has it today, is in section 2.4.

### 2.3 Why the rules are stacked like that

The simplest possible rule would be:

```
expression -> expression "+" expression | expression "*" expression | NUMBER ;
```

But then `1 + 2 * 3` could be read two ways:

```
     +                *
    / \              / \
   1   *     or     +   3        ← wrong: would compute (1 + 2) * 3 = 9
      / \          / \
     2   3        1   2
```

The rules can't tell which one you meant. (This is called an *ambiguous* grammar.)

**The fix:** give each "strength" of operator its own rule. Each rule can only hold the **next stronger** rule as its pieces:

| Strength  | Operators                 | Groups from | Rule           |
| --------- | ------------------------- | ----------- | -------------- |
| weakest   | `==` `!=`             | left        | `equality`   |
|           | `>` `>=` `<` `<=` | left        | `comparison` |
|           | `-` `+`               | left        | `term`       |
|           | `/` `*`               | left        | `factor`     |
|           | `!` `-` (in front)    | right       | `unary`      |
| strongest | numbers, strings, `( )` | —          | `primary`    |

The pieces of a `term` (the `+` rule) are `factor`s (the `*` rule). So a `*` can only appear **inside** a piece of a `+`, never above it. That's what puts `*` lower in the tree, so it's calculated first. This "strength" is called **precedence**.

**Grouping from the left** decides what `1 - 2 - 3` means. Like in maths, Lox reads it as `(1 - 2) - 3`, not `1 - (2 - 3)`. This is called **associativity**. Section 4.3 shows the exact line of code that makes this happen.

### 2.4 The complete grammar (as the code has it now)

This is the full grammar of Lox, after every guide. It is the same as the comment on `Parser` in [Parser.hpp](../include/parser/Parser.hpp), and each rule is one function in [Parser.cpp](../src/parser/Parser.cpp).

Statements:

```
program     -> declaration* EOF ;

declaration -> classDecl | funDecl | varDecl | statement ;
classDecl   -> "class" IDENTIFIER ( "<" IDENTIFIER )? "{" function* "}" ;
funDecl     -> "fun" function ;
function    -> IDENTIFIER "(" parameters? ")" block ;
parameters  -> IDENTIFIER ( "," IDENTIFIER )* ;
varDecl     -> "var" IDENTIFIER ( "=" expression )? ";" ;

statement   -> exprStmt | forStmt | ifStmt | printStmt | returnStmt | whileStmt | block ;
exprStmt    -> expression ";" ;
forStmt     -> "for" "(" ( varDecl | exprStmt | ";" ) expression? ";" expression? ")" statement ;
ifStmt      -> "if" "(" expression ")" statement ( "else" statement )? ;
printStmt   -> "print" expression ";" ;
returnStmt  -> "return" expression? ";" ;
whileStmt   -> "while" "(" expression ")" statement ;
block       -> "{" declaration* "}" ;
```

Expressions, weakest first:

```
expression  -> assignment ;
assignment  -> ( call "." )? IDENTIFIER "=" assignment | logic_or ;
logic_or    -> logic_and ( "or" logic_and )* ;
logic_and   -> equality ( "and" equality )* ;
equality    -> comparison ( ( "!=" | "==" ) comparison )* ;
comparison  -> term ( ( ">" | ">=" | "<" | "<=" ) term )* ;
term        -> factor ( ( "-" | "+" ) factor )* ;
factor      -> unary ( ( "/" | "*" ) unary )* ;
unary       -> ( "!" | "-" ) unary | call ;
call        -> primary ( "(" arguments? ")" | "." IDENTIFIER )* ;
arguments   -> expression ( "," expression )* ;
primary     -> "true" | "false" | "nil" | "this"
            | NUMBER | STRING | IDENTIFIER | "(" expression ")"
            | "super" "." IDENTIFIER ;
```

Which guide adds which part:

| Guide                             | What it adds to the grammar                                                                 |
| --------------------------------- | ------------------------------------------------------------------------------------------- |
| [parser.md](parser.md) (this one)  | `expression` to `primary`: maths, comparisons, brackets                                 |
| [statements.md](statements.md)     | `program`, `statement`, `exprStmt`, `printStmt`                                     |
| [variables.md](variables.md)       | `declaration`, `varDecl`, `assignment`, `IDENTIFIER` in `primary`                 |
| [scope.md](scope.md)               | `block`                                                                                   |
| [control-flow.md](control-flow.md) | `ifStmt`, `whileStmt`, `forStmt`, `logic_or`, `logic_and`                         |
| [functions.md](functions.md)       | `call`, `arguments`, `funDecl`, `function`, `parameters`, `returnStmt`          |
| [classes.md](classes.md)           | `classDecl`, `"." IDENTIFIER` in `call` and `assignment`, `"this"` in `primary` |
| [inheritance.md](inheritance.md)   | `( "<" IDENTIFIER )?` in `classDecl`, `"super" "." IDENTIFIER` in `primary`         |

Two notes on how the code reads the grammar:

- `assignment` can't be parsed by reading left to right, because you only know it's an assignment when you reach the `=`. The parser reads the left side as a normal expression first, then checks it. See [variables.md](variables.md), section 6.2.
- `for` has no node of its own. The parser rewrites it into a `while` loop straight away. See [control-flow.md](control-flow.md), section 5.

---

## 3. The tree (AST)

### 3.1 Kinds of node

The tree is called an **AST**, short for *abstract syntax tree*. Each kind of expression gets its own node type in [Expr.hpp](../include/ast/Expr.hpp):

| What it looks like in code                      | Node             | Fields                      |
| ----------------------------------------------- | ---------------- | --------------------------- |
| `123`, `"hi"`, `true`, `false`, `nil` | `LiteralExpr`  | `value`                   |
| `( ... )`                                     | `GroupingExpr` | `expression`              |
| `!x`, `-x`                                  | `UnaryExpr`    | `op`, `right`           |
| `x + y`, `x == y`, and so on                | `BinaryExpr`   | `left`, `op`, `right` |

Notice there is **no** node for each strength level. The rules `term`, `factor` and so on only exist to decide the **shape** of the tree. Once the shape is decided, `+` and `==` are both just a `BinaryExpr` with a different `op`.

That's why it's called *abstract*: the tree leaves out details that only mattered while reading the text, such as brackets and precedence rules.

A literal's value is a `Value`, a type that can hold any Lox value: `nil`, a boolean, a number, or a string. Later stages reuse the same `Value` type (and add functions and objects to it).

### 3.2 How we walk the tree: `std::variant` instead of the Visitor pattern

You'll often need to "do something different for each kind of node": print it, calculate it, and so on. The book is written in Java. It uses a class for each node and a design trick called the **Visitor pattern** for this.

C++ has a simpler built-in tool: `std::variant` and `std::visit`.

- A `std::variant` is a box that holds **one of** several types. Here, an `Expr` holds one of `LiteralExpr`, `GroupingExpr`, `UnaryExpr` or `BinaryExpr`.
- `std::visit(visitor, expr.node)` looks at which type is in the box and calls the matching function on `visitor`.

So a "visitor" is just a class with one `operator()` per node type:

```cpp
struct AstPrinter {
    std::string operator()(const LiteralExpr &e);   // called for literals
    std::string operator()(const BinaryExpr &e);    // called for binary nodes
    // ... one per node type
};
```

How the book's Java maps to this code:

| Book (Java)                   | This code (C++)                                                                          |
| ----------------------------- | ---------------------------------------------------------------------------------------- |
| `abstract class Expr`       | `struct Expr { std::variant<LiteralExpr, GroupingExpr, UnaryExpr, BinaryExpr> node; }` |
| `class Binary extends Expr` | `struct BinaryExpr { ... }` (a plain struct)                                           |
| `Expr left`                 | `ExprPtr left`, which is a `std::unique_ptr<Expr>` (each node owns its children)     |
| `interface Visitor<R>`      | any class with one `operator()` per node type                                          |
| `expr.accept(visitor)`      | `std::visit(visitor, expr.node)`                                                       |
| `visitBinaryExpr(Binary e)` | `operator()(const BinaryExpr &e)`                                                      |

A big bonus: if you add a new node type and forget to handle it somewhere,
**the code won't compile**. The compiler points you straight at what's
missing.

Why is `Expr` a struct wrapping the variant, and not just the variant itself?
Because a `BinaryExpr` contains `Expr`s, and an `Expr` can be a `BinaryExpr`.
A type can't directly contain itself. The wrapper struct plus a pointer
(`unique_ptr`) breaks that loop.

---

## 4. Recursive descent: how the parser is written

### 4.1 The main idea

The method we use is called **recursive descent**. It sounds scary, but the
idea is simple:

> **Every grammar rule becomes one function.** The function's code follows the rule's text, piece by piece.

| In the grammar                                     | In the code                              | Example in [Parser.cpp](../src/parser/Parser.cpp)       |
| -------------------------------------------------- | ---------------------------------------- | ------------------------------------------------------ |
| a rule `name -> ...`                             | a function `ExprPtr name()`            | `ExprPtr Parser::term()`                             |
| another rule's name, like `factor`               | call that function                       | `ExprPtr expr = factor();`                           |
| a token, like `"+"`                              | `match({TokenType::PLUS})`             | `while (match({TokenType::MINUS, TokenType::PLUS}))` |
| a token that **must** be there, like `")"` | `consume(TokenType::RIGHT_PAREN, msg)` | in `primary()`                                       |
| `( ... )*` (repeat)                              | a `while` loop                         | the four operator rules                                |
| `a \| b` (choice)                                 | `if` / `else`                        | `unary()`, `primary()`                             |

Why the name?

- **Descent**: it starts at the top rule (`expression`, the weakest operators) and works its way **down** to `primary`.
- **Recursive**: rules call themselves. `unary` calls `unary`, and `primary` calls `expression` again for brackets.

### 4.2 Moving through the tokens

The parser reads tokens left to right, keeping one position, `current_`. The rule functions use these helpers:

| Helper                 | What it does                                                                   |
| ---------------------- | ------------------------------------------------------------------------------ |
| `peek()`             | look at the current token (don't move)                                         |
| `previous()`         | the token we just moved past (handy for grabbing the operator after `match`) |
| `check(type)`        | is the current token this type? (don't move)                                   |
| `advance()`          | move past the current token                                                    |
| `match({types...})`  | if the current token is one of these, move past it and return `true`         |
| `consume(type, msg)` | the token **must** be this type; if not, report a syntax error           |
| `isAtEnd()`          | have we reached EOF?                                                           |

These are the same as the scanner's `peek`, `advance` and `match`, except they work on tokens instead of characters.

### 4.3 An operator rule, line by line

The rule:

```
term -> factor ( ( "-" | "+" ) factor )* ;
```

In words: "read a `factor`. Then, while you see `-` or `+`, read another `factor` and join them."

The code:

```cpp
ExprPtr Parser::term()
{
    ExprPtr expr = factor();                          // factor

    while (match({TokenType::MINUS, TokenType::PLUS})) // ( ( "-" | "+" )  ... )*
    {
        Token op = previous();                        //   the "-" or "+" just matched
        ExprPtr right = factor();                     //   factor
        expr = makeBinary(std::move(expr), op, std::move(right)); // fold into the left side
    }

    return expr;
}
```

The `makeBinary` line is where "grouping from the left" comes from. Everything built so far becomes the **left** side of the new node. Watch it with `1 - 2 - 3`:

| Step                            | `expr` after this step |
| ------------------------------- | ------------------------ |
| first `factor()`              | `1`                    |
| loop 1: sees `-`, reads `2` | `(- 1 2)`              |
| loop 2: sees `-`, reads `3` | `(- (- 1 2) 3)`        |

Output: `(- (- 1.0 2.0) 3.0)`, which means `(1 - 2) - 3`.

`equality`, `comparison`, `term` and `factor` are the **same function**. Only the operator list and the function they call next are different.

### 4.4 Unary: calling itself instead of looping

```
unary -> ( "!" | "-" ) unary | primary ;
```

```cpp
if (match({TokenType::BANG, TokenType::MINUS}))  // ( "!" | "-" )
{
    Token op = previous();
    ExprPtr right = unary();                      // unary   ← calls itself
    return makeUnary(op, std::move(right));
}
return primary();                                 // | primary
```

Because `unary` calls itself, you can stack operators: `!!true` becomes `(! (! true))`, and `- -1` becomes `(- (- 1.0))`.

### 4.5 Primary: the leaves of the tree

```
primary -> NUMBER | STRING | "true" | "false" | "nil" | "(" expression ")" ;
```

Each choice is one `if (match(...))`:

```cpp
if (match({TokenType::FALSE})) return makeLiteral(false);
if (match({TokenType::TRUE}))  return makeLiteral(true);
if (match({TokenType::NIL}))   return makeLiteral(Nil{});
if (match({TokenType::NUMBER})) return makeLiteral(std::get<double>(previous().literal));
if (match({TokenType::STRING})) return makeLiteral(std::get<std::string>(previous().literal));
if (match({TokenType::LEFT_PAREN})) {
    ExprPtr expr = expression();                         // back to the top: anything goes inside ( )
    consume(TokenType::RIGHT_PAREN, "Expect ')' after expression.");
    return makeGrouping(std::move(expr));
}
throw error(peek(), "Expect expression.");               // nothing matched
```

For numbers and strings, the parser uses the value the scanner already worked out (`token.literal`). It never reads the text again.

Brackets call `expression()`, which starts again from the **weakest** rule. That's how `(1 + 2) * 3` ends up with `+` **below** `*`: the brackets let you start over inside them. (Later guides add more choices here, such as variable names and `this`.)

### 4.6 Following the whole thing: `1 + 2 * 3`

Tokens: `NUMBER(1) PLUS NUMBER(2) STAR NUMBER(3) EOF`. Each indent is one function calling another:

```
expression
 equality
  comparison
   term
    factor
     unary -> primary: NUMBER 1          -> 1
    factor: next is PLUS, not * or /    -> returns 1
   term: match(PLUS) ✓
    factor
     unary -> primary: NUMBER 2          -> 2
     factor: match(STAR) ✓
     unary -> primary: NUMBER 3          -> 3
     factor builds (* 2 3)              -> returns (* 2 3)
   term builds (+ 1 (* 2 3))
   term: next is EOF, loop ends         -> returns (+ 1 (* 2 3))
  comparison, equality: no operators, pass it up
```

Output: `(+ 1.0 (* 2.0 3.0))`.

The `*` was handled **deeper** in the function calls, so it ended up **deeper** in the tree, and so it gets calculated first.

---

## 5. Printing the tree

The printer is a visitor (section 3.2). It writes each node as
`(operator pieces...)`:

| Node             | Code                                       | Output                                |
| ---------------- | ------------------------------------------ | ------------------------------------- |
| `LiteralExpr`  | `operator()(const LiteralExpr&)`         | `true`, `nil`, `2.0`, `hello` |
| `GroupingExpr` | `parenthesize("group", {inner})`         | `(group (+ 1.0 2.0))`               |
| `UnaryExpr`    | `parenthesize(op.lexeme, {right})`       | `(- 73.0)`                          |
| `BinaryExpr`   | `parenthesize(op.lexeme, {left, right})` | `(+ 2.0 3.0)`                       |

`parenthesize` prints each child, and printing a child calls `std::visit` again. So the printing naturally follows the tree, all the way down.

Numbers are printed with `formatNumber` (the same one `tokenize` uses), so `2` prints as `2.0`. Strings print without their quotes.

---

## 6. Syntax errors

A **syntax error** means the tokens are in an order the grammar doesn't allow.

| Situation                                                   | Where it's caught              | Message                                                 |
| ----------------------------------------------------------- | ------------------------------ | ------------------------------------------------------- |
| A token that can't start an expression, like `+` or `)` | end of `primary()`           | `[line 1] Error at '+': Expect expression.`           |
| The file ends where an expression should be                 | end of `primary()`           | `[line 1] Error at end: Expect expression.`           |
| `(` without a matching `)`                              | `consume()` in `primary()` | `[line 1] Error at end: Expect ')' after expression.` |

The error is usually found deep down, in `primary()`. At that moment, all the
functions above it (`expression`, `equality`, `term`, ...) are half-way
through their work. So the parser:

1. prints the message (`error()`),
2. **throws** a `ParseError` exception, which jumps out of all those functions
   at once,
3. catches it in `parse()`, which gives back `nullptr`,
4. then `runParse` sees that an error happened and exits with code **65**.

The book also has `synchronize()`, which skips ahead to the next statement so
the parser can report more than one error per run. That's only useful once
there are statements, so it comes in a later guide.

---

## 7. Debugging tips

- **Check the tokens first.** Run `./build/lox tokenize test.lox`. If the
  tokens are wrong, the bug is in the scanner, not the parser.
- **Read the printed tree.** Brackets in the wrong place mean the precedence
  or grouping is wrong. Find the operator in the table in section 2.3, and
  check which function's `match` list has it.
- **Put a breakpoint in a rule function** (for example `Parser::factor`). The
  call stack shows exactly which rules led there, like the trace in
  section 4.6.
- **"Expect expression." where you didn't expect it** means `primary()` got a
  token it doesn't handle. Look at `peek()` in the debugger.
- **Build error inside `std::visit`** after adding a node: you forgot to add
  the matching `operator()` to `AstPrinter` (or another visitor).

---

## 8. Features and test cases

| Feature                  | Example                                          | Code involved                           |
| ------------------------ | ------------------------------------------------ | --------------------------------------- |
| Booleans and nil         | `true` -> `true`                             | `primary()`, printing `LiteralExpr` |
| Numbers                  | `42.47` -> `42.47`                           | `primary()` NUMBER, `formatNumber`  |
| Strings                  | `"hello"` -> `hello`                         | `primary()` STRING                    |
| Brackets                 | `("foo")` -> `(group foo)`                   | `primary()` `(`, `GroupingExpr`   |
| `!` and `-` in front | `!true` -> `(! true)`                        | `unary()`                             |
| `*` and `/`          | `16 * 38 / 58` -> `(/ (* 16.0 38.0) 58.0)`   | `factor()`                            |
| `+` and `-`          | `52 + 80 - 94` -> `(- (+ 52.0 80.0) 94.0)`   | `term()`                              |
| Comparison               | `83 < 99 < 115` -> `(< (< 83.0 99.0) 115.0)` | `comparison()`                        |
| Equality                 | `"baz" == "baz"` -> `(== baz baz)`           | `equality()`                          |
| Syntax errors            | `(72 +)` -> exit 65                            | `error()`, `consume()`              |

Next: [evaluator.md](evaluator.md) walks this same tree to calculate the
answer.
