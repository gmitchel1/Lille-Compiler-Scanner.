# CSC-4510 Lille Compiler — Parser Phase

Gracie Mitchell | CSC-4510

## Build and run

From this directory, run:

```sh
make clean
make
./compiler program1
./compiler parser_tests/missing_semicolon.lille
./compiler parser_tests/valid_minimal.lille
```

The parser is started from `compiler.cpp` and uses the scanner's token lookahead and `have()`/`must_be()` interface. A grammatical mismatch is reported by the existing error handler with the token's source line and position. Parsing stops after the first syntax error; this avoids spurious downstream errors. Scanner lexical checks remain in place.

## Grammar decisions (FIRST and FOLLOW)

The parser uses a single lookahead symbol, with left-factorable branches handled by inspection after shared prefixes:

- `block -> declarations BEGIN statements`: FIRST(declaration) includes `IDENTIFIER`, `PROCEDURE`, `FUNCTION`; seeing `BEGIN` selects the epsilon declaration list.
- `statements -> statement*`: FIRST(statement) includes `IDENTIFIER`, `READ`, `WRITE`, `WRITELN`, `IF`, `WHILE`, `FOR`, `LOOP`, `EXIT`, `RETURN`, `NULL`. FOLLOW for nested statements is a context-specific `END`, `ELSIF`, or `ELSE`.
- `parameters -> (...)`: `RIGHT_PAREN` selects an empty parameter list; otherwise `IDENTIFIER` begins a parameter declaration.
- `identifier statement -> IDENTIFIER ( ':=' expression | '(' argument-list ')' ) ';'` distinguishes assignment vs procedure call with the token following the identifier.
- `expression` uses recursive descent operator-precedence levels with loops to eliminate left recursion; `power` is right associative.

## Testing

- Original `program1` through `program9`: expected 0 syntax errors.
- `parser_tests/valid_minimal.lille`: expected 0 syntax errors.
- `parser_tests/missing_semicolon.lille`: expected syntax error.
- `parser_tests/missing_then.lille`: expected syntax error.
- `parser_tests/declaration_after_begin.lille`: expected syntax error.
- `parser_tests/missing_end_if.lille`: expected syntax error.
- `parser_tests/trailing_code.lille`: expected syntax error.

## Scope

Syntax analysis only; semantic checking, symbol-table verification, intermediate code generation and runtime execution are not implemented. The full official Lille grammar was not included among the project inputs; this implementation was derived from the provided source examples and token kinds and should be checked against any additional grammar document supplied in class.

Debugging mode is disabled in `scanner.h`.


## Grammar reference verification (November 2026)
The parser was adjusted to the supplied *The Syntax of lille* (CSC4510), pages 1–2.
A statement list requires at least one statement; parenthesized procedure/function arguments and formal parameter lists require nonempty contents; a bare identifier is a valid call; declarations initialize only with a literal; `IN` range expressions and the four levels of expression precedence are recognized.
`parser_tests/` includes grammar-specific positive and negative tests. This phase checks syntax, not name resolution or type rules in later sections of the PDF.
