# The lexer: turning text into words

**In one sentence:** the lexer reads your program one character at a time and cuts it into small pieces called *tokens*, like cutting a sentence into words. This is the first guide in a series. It matches chapter 4 of *Crafting Interpreters*. The next guide is [parser.md](parser.md).

You may also hear the lexer called a *scanner* or *tokenizer*. All three words mean the same thing. The book and this code use **Scanner**.

Files covered:

| File                                                                                                       | What it does                           | Book     |
| ---------------------------------------------------------------------------------------------------------- | -------------------------------------- | -------- |
| [include/lexer/Token.hpp](../include/lexer/Token.hpp), [src/lexer/Token.cpp](../src/lexer/Token.cpp)         | Describes a token and how to print it  | 4.2      |
| [include/lexer/Scanner.hpp](../include/lexer/Scanner.hpp), [src/lexer/Scanner.cpp](../src/lexer/Scanner.cpp) | Turns characters into tokens           | 4.4–4.7 |
| [src/main.cpp](../src/main.cpp) (`runTokenize`)                                                           | Runs the scanner and prints the tokens | 4.1      |

---

## 1. The big picture

Here is what the scanner does with one line of code:

```
 source text                      tokens
 "var x = 10.5;"   ──Scanner──▶   VAR  IDENTIFIER  EQUAL  NUMBER  SEMICOLON  EOF
                                  var  x           =      10.5    ;
```

Every command (`tokenize`, `parse`, `evaluate`, `run`) starts with this step.

The scanner only finds the words. It does **not** check if the words make sense together. For example, `) 1 + +` is nonsense, but the scanner happily turns it into tokens. Catching nonsense like that is the parser's job, later. Here is the code that runs it (`runTokenize` in [main.cpp](../src/main.cpp)):

```cpp
Scanner scanner(readFile(filename));
std::vector<Token> tokens = scanner.scanTokens();   // text -> tokens
for (const Token &token : tokens)
    std::cout << toString(token) << std::endl;      // NUMBER 42 42.0
return scanner.hadError() ? EXIT_DATA_ERROR : 0;    // 65 on lexical errors
```

Read the file, scan it, print each token, and return exit code 65 if something
went wrong.

---

## 2. Key ideas

### 2.1 Lexeme and token

A **lexeme** is a piece of the source text that forms one word: `var`, `x`, `=`, `10.5`, `;`. It's just text, nothing more. A **token** is a lexeme *plus* what the scanner learned about it:

| Part    | What it means                                   | Field in `Token` | Example for `10.5`    |
| ------- | ----------------------------------------------- | ------------------ | ----------------------- |
| type    | what kind of word it is                         | `type`           | `TokenType::NUMBER`   |
| lexeme  | the exact text from the file                    | `lexeme`         | `"10.5"`              |
| literal | the actual value (only for numbers and strings) | `literal`        | `10.5` (a `double`) |
| line    | which line it was on, for error messages        | `line`           | `1`                   |

`tokenize` prints the first three parts, like `NUMBER 10.5 10.5`.

The lexeme and the literal can look different:

- `42.0000` is the lexeme (how you **wrote** it), and `42.0` is the literal (what it **means**).
- `"hi"` is the lexeme with quotes, and `hi` is the literal without them.

### 2.2 Kinds of tokens

Every kind of token is listed in the `TokenType` enum in [Token.hpp](../include/lexer/Token.hpp). They fall into these groups:

| Group                 | Tokens                                                                            | How the scanner finds them                |
| --------------------- | --------------------------------------------------------------------------------- | ----------------------------------------- |
| One character         | `( ) { } , . - + ; / *`                                                         | one `case` each                         |
| One or two characters | `! != = == < <= > >=`                                                           | check if `=` comes next                 |
| Values                | `STRING`, `NUMBER`                                                            | `scanString()`, `scanNumber()`        |
| Names                 | `IDENTIFIER`                                                                    | `scanIdentifier()`                      |
| Keywords              | `and class else false for fun if nil or print return super this true var while` | `scanIdentifier()`, then a lookup table |
| End of file           | `END_OF_FILE` (printed as `EOF`)                                              | added once at the very end                |

### 2.3 Why a simple loop is enough

The rules for what a token looks like are simple. For example:

```
NUMBER     -> DIGIT+ ( "." DIGIT+ )? ;
STRING     -> "\"" <any char except "\"">* "\"" ;
IDENTIFIER -> ALPHA ( ALPHA | DIGIT )* ;
ALPHA      -> "a" ... "z" | "A" ... "Z" | "_" ;
DIGIT      -> "0" ... "9" ;
```

Read the first line as: "a number is one or more digits, then optionally a dot followed by more digits".

The important thing is that **tokens never contain other tokens**. A number never has another number inside it. So the scanner can just read left to right, sometimes peeking one or two characters ahead. It never has to "go deeper". (The book calls rules like these a *regular language*, the same kind of thing regular expressions describe.)

Compare this with expressions like `((1 + 2) * 3)`, where brackets sit inside brackets. Handling that kind of nesting needs a smarter tool, the parser. The scanner doesn't need it.

---

## 3. How the scanning loop works

### 3.1 Two bookmarks

The scanner keeps two positions in the text, like two bookmarks:

```
 source:  v a r   x   =   1 0 . 5 ;
                          ▲       ▲
                       start_   current_      lexeme = source_[start_, current_) = "10.5"
```

- `start_` marks where the current word **began**.
- `current_` marks the **next** character to read.

The word being read is always the text between the two. That is exactly what
`addToken` cuts out:

```cpp
std::string lexeme = source_.substr(start_, current_ - start_);
```

### 3.2 The main loop

```cpp
std::vector<Token> Scanner::scanTokens()
{
    while (!isAtEnd())
    {
        start_ = current_;   // a new lexeme begins here
        scanToken();         // read one lexeme (or skip whitespace/comment)
    }
  
    tokens_.push_back(Token{TokenType::END_OF_FILE, "", {}, line_});
    return tokens_;
}
```

Each time around the loop:

1. Move `start_` up to `current_`, because a new word starts here.
2. Call `scanToken()`, which reads one word.

Sometimes `scanToken()` adds a token. Sometimes it adds nothing, for spaces,
comments, or bad characters.

At the end, an `EOF` token is added. It's like a "the end" sign, so the parser
always knows where to stop.

### 3.3 Small helper functions

Only these helpers move through the text:

| Helper         | What it does                                               | Used for                               |
| -------------- | ---------------------------------------------------------- | -------------------------------------- |
| `advance()`  | take the next character and move forward                   | every token                            |
| `peek()`     | **look** at the next character without moving        | loops in strings, numbers and names    |
| `peekNext()` | look **two** characters ahead                        | is the `.` followed by a digit?      |
| `match(c)`   | move forward only **if** the next character is `c` | `!=`, `==`, `<=`, `>=`, `//` |
| `isAtEnd()`  | have we read everything?                                   | loop conditions                        |

**"Looking ahead"** means checking the next character without using it up. You'll see this phrase a lot. When there's nothing left, `peek` and `peekNext` return `'\0'` instead of reading past the end. That makes loops like `while (isDigit(peek()))` stop safely at the end of the file.

---

## 4. Each kind of token

### 4.1 One-character tokens

These are the easy ones. One character makes one token, so each gets one `case` in `scanToken()`:

```cpp
case '(': addToken(TokenType::LEFT_PAREN); break;
```

### 4.2 One or two characters: peeking ahead

When the scanner sees `=`, it can't decide yet. It could be `=` on its own, or the first half of `==`. So it **peeks** at the next character:

```cpp
case '=': addToken(match('=') ? TokenType::EQUAL_EQUAL : TokenType::EQUAL); break;
```

If the next character is also `=`, `match` uses it up and the token is `==`. If not, the token is just `=`.

Example: `={===}` becomes `=` `{` `==` `=` `}`. After the `{`, the scanner sees `=`, peeks, sees another `=`, and takes both as `==`. The last `=` is left on its own. `!`, `<` and `>` work the same way.

### 4.3 Slash and comments

`/` could mean divide, or it could be the start of a `//` comment:

```cpp
case '/':
    if (match('/'))
        skipLineComment();   // skip to end of line, add no token
    else
        addToken(TokenType::SLASH);
    break;
```

For a comment, the scanner skips everything up to the end of the line, and adds no token at all. The parser never even knows comments existed. `skipLineComment()` stops just **before** the newline. That way the newline is still counted (next section), and line numbers stay correct.

### 4.4 Spaces and new lines

```cpp
case ' ': case '\t': case '\r': break;    // ignored
case '\n': line_++; break;                // ignored, but counted
```

Spaces separate words but don't make tokens. A newline doesn't make a token either, but the scanner adds one to the line count. That's how every token and error message knows its line number.

### 4.5 Strings

```cpp
void Scanner::scanString()        // called after the opening '"'
{
    while (peek() != '"' && !isAtEnd())
    {
        if (peek() == '\n') line_++;          // strings may span lines
        advance();
    }
    if (isAtEnd()) { error("Unterminated string."); return; }
    advance();                                // the closing '"'
    std::string value = source_.substr(start_ + 1, current_ - start_ - 2);  // strip quotes
    addToken(TokenType::STRING, value);
}
```

In words:

1. Keep reading until the closing `"`.
2. If the file ends first, the string was never closed. Report an error.
3. Otherwise take the closing `"` too.
4. The value is the text **between** the quotes.

So the lexeme keeps the quotes (`"hi"`) and the value doesn't (`hi`). Lox has no escape codes like `\n` or `\"`. The first `"` always ends the string.

### 4.6 Numbers: peeking two characters ahead

```cpp
void Scanner::scanNumber()        // called after the first digit
{
    while (isDigit(peek())) advance();                  // integer part
    if (peek() == '.' && isDigit(peekNext()))           // fraction only if a digit follows the '.'
    {
        advance();                                      // the '.'
        while (isDigit(peek())) advance();
    }
  
    double value = std::stod(source_.substr(start_, current_ - start_));
    addToken(TokenType::NUMBER, value);
}
```

In words: read the digits. If there's a `.` **and** a digit after it, read the `.` and the rest of the digits too. Then turn the text into a `double`.

This is the only place the scanner peeks **two** characters ahead. Why? When it sees a `.`, it must know if a digit comes **after** it before it takes the dot. Without a digit, the `.` belongs to something else (for example, a method call: `123.abs`).

| Input      | Tokens                                                          |
| ---------- | --------------------------------------------------------------- |
| `123.45` | `NUMBER 123.45`                                               |
| `123.`   | `NUMBER 123`, then `DOT` (no digit after the `.`)         |
| `.5`     | `DOT`, then `NUMBER 5` (Lox numbers can't start with `.`) |

The text is turned into a number once, right here. Later stages just use `token.literal` and never read the text again.

### 4.7 Names and keywords: take the longest word

```cpp
void Scanner::scanIdentifier()    // called after a letter or '_'
{
    while (isAlphaNumeric(peek())) advance();           // read the whole word
    std::string_view text(source_.data() + start_, current_ - start_);
    auto keyword = keywords.find(text);                 // then check if it's reserved
    addToken(keyword != keywords.end() ? keyword->second : TokenType::IDENTIFIER);
}
```

Keywords look just like normal names. So how does the scanner know that `or` is a keyword but `orchid` is a name?

The rule is simple: **read the whole word first, then check it.** This rule is called *maximal munch*, which just means "always take the longest word you can".

| Input      | Whole word | Is it a keyword?            | Token          |
| ---------- | ---------- | --------------------------- | -------------- |
| `or`     | `or`     | yes                         | `OR`         |
| `orchid` | `orchid` | no                          | `IDENTIFIER` |
| `And`    | `And`    | no (capital letters matter) | `IDENTIFIER` |
| `var1`   | `var1`   | no                          | `IDENTIFIER` |

If the scanner checked for keywords while still reading, it would wrongly cut `orchid` into `or` + `chid`. The `==` case in section 4.2 follows the same rule: take the longer token if you can.

---

## 5. Errors

A **lexical error** is text that can't be any token at all:

| Input                       | Message                                     | Where it's caught                        |
| --------------------------- | ------------------------------------------- | ---------------------------------------- |
| `$`, `#`, `@`         | `[line 1] Error: Unexpected character: $` | the `default:` case in `scanToken()` |
| `"abc` (no closing quote) | `[line 1] Error: Unterminated string.`    | `scanString()`                         |

Two things to know:

1. **The scanner doesn't stop at the first error.** It prints the message, remembers that something went wrong (`hadError_`), and keeps going. So one run shows you **every** bad character, and good tokens are still printed. For `,.$(#` you get two error messages and also the tokens `COMMA DOT LEFT_PAREN EOF`.
2. **Exit code 65.** If any error happened, `runTokenize` returns 65. That's the standard Unix code for "bad input data".

Errors are printed to **stderr**, and tokens to **stdout**. These are two separate output streams, so they never get mixed up.

---

## 6. Printing tokens

`toString(token)` in [Token.cpp](../src/lexer/Token.cpp) prints `<TYPE> <LEXEME> <LITERAL>`:

| Token       | Printed                 | Why                                        |
| ----------- | ----------------------- | ------------------------------------------ |
| `(`       | `LEFT_PAREN ( null`   | no value, so it prints `null`            |
| `"hi"`    | `STRING "hi" hi`      | text with quotes, value without            |
| `42`      | `NUMBER 42 42.0`      | number values always show a decimal part   |
| `42.0000` | `NUMBER 42.0000 42.0` | the value is printed in its shortest form  |
| end of file | `EOF  null`           | the text is empty, so there are two spaces |

`formatNumber` prints a number in its shortest exact form, adding `.0` to whole numbers. Other stages reuse it: `parse` prints `2.0`, and `evaluate` removes the `.0` and prints `2`.

---

## 7. Debugging tips

- **Run `tokenize` on a tiny file.** If `parse` or `evaluate` gives a strange result, this quickly tells you if the problem started in the scanner.
- **Put a breakpoint at the top of `scanToken()`.** Watch `start_`, `current_` and `c`. Each stop is the start of one new word.
- **A token got cut in two** (for example `=` `=` instead of `==`): the `case` for its first character is missing a `match`.
- **A token ate the next one**: a loop in `scanString`, `scanNumber` or `scanIdentifier` keeps reading for too long.
- **Line numbers are wrong**: some code skipped a `\n` without adding to `line_`. That's why `skipLineComment` stops before the newline.

---

## 8. Features and test cases

| Feature                      | Example                            | Code involved                       |
| ---------------------------- | ---------------------------------- | ----------------------------------- |
| Empty file                   | `` -> `EOF  null`                | `scanTokens()` adds EOF           |
| Parentheses                  | `(()`                            | one-character `case`s             |
| Braces                       | `{{}}`                           | one-character `case`s             |
| Other one-character tokens   | `({*.,+*})`                      | one-character `case`s             |
| Lexical errors               | `,.$(#` -> exit 65               | `default:` -> `error()`         |
| `=` and `==`             | `={===}`                         | `match('=')`                      |
| `!` and `!=`             | `!!===`                          | `match('=')`                      |
| `<`, `<=`, `>`, `>=` | `<<=>>=`                         | `match('=')`                      |
| Division and comments        | `()// Comment`, `/()`          | `case '/'`, `skipLineComment()` |
| Whitespace                   | `(\t\n )`                        | whitespace `case`s, `line_`     |
| Errors on later lines        | `#` on line 2 -> `[line 2]`    | counting `line_`                  |
| Strings                      | `"foo baz"`, `"bar` -> exit 65 | `scanString()`                    |
| Numbers                      | `42` -> `42.0`, `1234.1234`  | `scanNumber()`, `formatNumber`  |
| Names                        | `foo bar _hello`                 | `scanIdentifier()`                |
| Keywords                     | `and` -> `AND and null`        | `keywords` table                  |

Next: [parser.md](parser.md) shows how these tokens are grouped into a tree.
