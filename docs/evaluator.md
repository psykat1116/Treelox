# The evaluator: working out the answer

**In one sentence:** the evaluator walks the tree from the parser and
calculates the value of each node, so `2 + 3` turns into `5`.

This guide matches chapter 7 of *Crafting Interpreters*. It comes after
[parser.md](parser.md) and before [statements.md](statements.md).

Files covered:

| File | What it does | Book |
|------|--------------|------|
| [include/common/Value.hpp](../include/common/Value.hpp) | What a Lox value is | 7.1 |
| [include/interpreter/Interpreter.hpp](../include/interpreter/Interpreter.hpp), [src/interpreter/Interpreter.cpp](../src/interpreter/Interpreter.cpp) | Turns a tree into a value | 7.2–7.4 |
| [src/main.cpp](../src/main.cpp) (`runEvaluate`) | Runs all the steps | 7.4 |

---

## 1. The big picture

```
 "2 + 3"  ──▶  tokens  ──▶      +        ──▶   5
         Scanner        Parser / \   Interpreter
                              2   3
```

The scanner and the parser don't change. The only new part is the
**Interpreter**.

It walks the same tree that the AST printer walks. But instead of turning each
node into text, it **calculates** each node's value.

This kind of interpreter is called a **tree-walk interpreter**, because it
runs the program by walking the tree node by node. (Faster interpreters first
turn the tree into a list of simple instructions called *bytecode*. The second
half of the book does that. Walking the tree is the simplest way that works.)

---

## 2. Values and types

### 2.1 The kinds of value in Lox

In Lox you never write types. `var x = 5;` and `var x = "hi";` both work.
Instead, **every value knows its own type while the program runs**, and each
operator checks the types right when it's used. This is called **dynamic
typing**.

| Lox type | Example | How it's stored in C++ |
|----------|---------|------------------------|
| nil | `nil` | `Nil` (which is `std::monostate`, an "empty" type) |
| boolean | `true` | `bool` |
| number | `3.5` | `double` (every Lox number is a decimal number) |
| string | `"hi"` | `std::string` |

In code, a value is a `std::variant`: a box that holds **one of** these types.
It's defined in [Value.hpp](../include/common/Value.hpp):

```cpp
using Value = std::variant<Nil, bool, double, std::string, ...>;
```

(The `...` is functions and objects, which later guides add.)

The book uses Java, where any value can be an `Object`. Here's how the Java
maps to the C++:

| Book (Java) | This code (C++) | Meaning |
|-------------|-----------------|---------|
| `Object value` | `Value value` | a value of any Lox type |
| `value == null` | `std::holds_alternative<Nil>(value)` | is it `nil`? |
| `value instanceof Double` | `std::holds_alternative<double>(value)` | is it a number? |
| `(double) value` | `std::get<double>(value)` | take the number out |
| `if (value instanceof Boolean) return (boolean) value;` | `if (const bool *b = std::get_if<bool>(&value)) return *b;` | if it's a boolean, use it |

`std::get_if` does "check the type and take the value" in one step. It gives
you a pointer to the value, or `nullptr` if the box holds a different type.

### 2.2 What counts as true

Things like `!x` (and later `if`) need a yes/no answer for **any** value, not
only booleans. Lox's rule is short:

> **`nil` and `false` count as false. Everything else counts as true.**

So `0`, `""` (empty string) and even `"false"` all count as **true**.

Values that count as true are called *truthy*, and values that count as false
are called *falsey*.

```cpp
static bool isTruthy(const Value &value)
{
    if (std::holds_alternative<Nil>(value)) return false;
    if (const bool *b = std::get_if<bool>(&value)) return *b;
    return true;
}
```

### 2.3 Equality

`==` works on any two values:

- Values of different types are **never** equal: `61 == "61"` is `false`.
- `nil` equals only `nil`.
- Otherwise, compare the values.

`std::variant`'s own `==` already works exactly like this. It first checks
that both sides hold the same type, then compares the values. So `isEqual` is
just `a == b`.

---

## 3. Calculating each node

### 3.1 Same shape as the printer

The Interpreter is a visitor, just like the AST printer (see
[parser.md](parser.md), section 3.2):

| | AstPrinter | Interpreter |
|-|-----------|-------------|
| Gives back | `std::string` | `Value` |
| Starts with | `print(expr)` | `evaluate(expr)` |
| Picks the node type with | `std::visit(*this, expr.node)` | `std::visit(*this, expr.node)` |
| One function per node | `operator()(const BinaryExpr&)` and so on | same |

This is the nice thing about visitors: we added a whole new job for the tree,
without changing the node types at all.

### 3.2 Children first, then the parent

A node can't work out its value until it knows its children's values. So it
calculates the children **first**, then combines them.

For `(1 + 2) * 3`, the tree is `(* (group (+ 1 2)) 3)`:

```
evaluate(*)
 ├─ evaluate(group)
 │   └─ evaluate(+)
 │       ├─ evaluate(1) -> 1
 │       ├─ evaluate(2) -> 2
 │       └─ 1 + 2       -> 3
 │   -> 3
 ├─ evaluate(3) -> 3
 └─ 3 * 3       -> 9
```

Notice the interpreter doesn't need to know **anything** about precedence. The
parser already built it into the tree's shape. The interpreter just does
children before parents.

### 3.3 What each node does

| Node | What it means | Code |
|------|---------------|------|
| `LiteralExpr` | the value written in the code | `return expr.value;` |
| `GroupingExpr` | the value of what's inside the brackets | `return evaluate(*expr.expression);` |
| `UnaryExpr` `-` | make the number negative; must be a number | `return -numberOperand(op, right);` |
| `UnaryExpr` `!` | the opposite of "counts as true" | `return !isTruthy(right);` |
| `BinaryExpr` `==` `!=` | compare any two values | `isEqual(left, right)` |
| `BinaryExpr` `+` | add two numbers, or join two strings | checks both cases |
| `BinaryExpr` `-` `*` `/` `>` `>=` `<` `<=` | need two numbers | `checkNumberOperands`, then calculate |

The left side is always calculated before the right side. That doesn't matter
yet, but it will once expressions can do things, like change a variable or
call a function.

---

## 4. Runtime errors

The parser only checks that the code is **shaped** right. It can't know the
types of values. So `-"hi"` is a perfectly good tree, but you can't actually
make a string negative.

An error like this, found while the program is running, is called a
**runtime error**.

| Expression | Message | Where it's caught |
|------------|---------|-------------------|
| `-"hi"` | `Operand must be a number.` | `numberOperand()` |
| `"foo" * 42`, `"a" < "b"` | `Operands must be numbers.` | `checkNumberOperands()` |
| `1 + true` | `Operands must be two numbers or two strings.` | the `+` case in `operator()(const BinaryExpr&)` |

What happens, step by step (very similar to syntax errors):

1. A helper **throws** a `RuntimeError`. It carries the operator token, so the
   message can say which line the problem is on.
2. The exception jumps out of all the `evaluate` calls in one go.
3. `interpret()` catches it and prints it like this:
   ```
   Operand must be a number.
   [line 1]
   ```
4. `runEvaluate` sees that a runtime error happened and exits with code **70**.

So the exit code tells you **when** things went wrong:

- **65**: the code is badly written (a lexical or syntax error). It never ran.
- **70**: the code was fine, but something failed **while running** it.

---

## 5. Printing values

`stringify` decides how each value looks when printed:

| Value | Printed | Why |
|-------|---------|-----|
| `nil` | `nil` | |
| `true` | `true` | |
| `5.0` | `5` | whole numbers drop the `.0` (unlike `parse`, which prints `5.0`) |
| `8.4` | `8.4` | the shortest form that means the same number |
| `0.1 + 0.2` | `0.30000000000000004` | that's really what the computer stores; Java prints the same |
| `1 / 0` | `Infinity` | spelled the same way Java prints it |
| `"hi"` | `hi` | no quotes |

Numbers use `formatNumber` from [Token.cpp](../src/lexer/Token.cpp) (the same
one `tokenize` and `parse` use), then remove a `.0` at the end.

---

## 6. Debugging tips

- **Check the tree first.** Run `./build/lox parse test.lox`. If the tree is
  wrong, the bug is in the parser, not here.
- **Put a breakpoint on `Interpreter::evaluate`.** Each stop is one node. The
  call stack shows the path from the top of the tree, like the picture in
  section 3.2.
- **Numbers printed wrong** (for example `5.0` instead of `5`): look at
  `stringify`.
- **Wrong exit code:** 65 means the error came from the scanner or parser. 70
  means it came from the interpreter.

---

## 7. Features and test cases

| Feature | Example | Code involved |
|---------|---------|---------------|
| Booleans and nil | `true` -> `true` | `LiteralExpr`, `stringify` |
| Strings and numbers | `10.40` -> `10.4`, `"hi"` -> `hi` | `stringify` |
| Brackets | `("hello")` -> `hello` | `GroupingExpr` |
| `-` and `!` | `-73` -> `-73`, `!nil` -> `true` | `UnaryExpr`, `isTruthy` |
| `*` and `/` | `42 / 5` -> `8.4` | `*` `/` |
| `+` and `-` | `7 - 2 * 3` -> `1` | `+` `-` |
| Joining strings | `"hello" + " world"` -> `hello world` | `+` with strings |
| Comparison | `57 > -65` -> `true` | `>` `>=` `<` `<=` |
| Equality | `61 == "61"` -> `false` | `isEqual` |
| Error: `-` on a non-number | `-"hi"` -> exit 70 | `numberOperand` |
| Error: `*` on a string | `"foo" * 42` -> exit 70 | `checkNumberOperands` |
| Error: `+` on mixed types | `1 + true` -> exit 70 | `+` case |
| Error: comparing strings | `"a" < "b"` -> exit 70 | `checkNumberOperands` |

Next: [statements.md](statements.md) goes from single expressions to whole
programs.
