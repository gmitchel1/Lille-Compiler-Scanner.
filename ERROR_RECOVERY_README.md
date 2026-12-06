# CSC-4510 Lille Compiler — Error Recovery / Completed Compiler

Gracie Mitchell | CSC-4510

## Build and run
```sh
make clean && make
./compiler recovery_tests/tc1_valid_nested.lille          # Test Case 1: valid, nested scopes, 0 errors
./compiler recovery_tests/tc2_semantic_error.lille        # Test Case 2: semantic error #93
./compiler recovery_tests/tc3_multiple_syntax_errors.lille # Test Case 3: 4 independent syntax errors
./compiler recovery_tests/tc4_eof_error.lille             # Test Case 4: program cut off at EOF
./compiler -t recovery_tests/scenario1_first.lille        # Scenario 1: recovery with FIRST (trace on)
./compiler -t recovery_tests/scenario2_follow.lille       # Scenario 2: recovery with FOLLOW (trace on)
make test                                                 # all 111 test programs vs expected_output/
```
`-t` prints the recovery trace (error, tokens skipped, stop token, resume/return). `-l` writes a listing file. Both are off by default.

## Corrections to earlier phases
| Phase | Problem | Fix |
|---|---|---|
| Scanner | "expected" messages for WHEN/WHILE/WRITE/WRITELN shifted by one | table corrected, exported as `expected_symbol_error()` |
| Scanner | bytes ≥ 128 (smart quotes) skipped silently as whitespace | reported once as illegal character (#74) |
| Scanner | EOF reported on a non-existent extra line | lines counted only when read |
| Error handler | error list could be out of order; listing constructor left `err_list` uninitialised; listing not implemented; missing file threw a raw string | all fixed; errors labelled LEXICAL / SYNTAX / SEMANTIC with counts |
| Parser | stopped at first error | Scheme 2 recovery (below) |
| Semantic | stopped at first error; READ accepted strings | continues after errors using `type_unknown`; READ needs integer/real (#86) |
| Driver | `.lis`/`.pal` name cut at first `.` (`./program1` → empty) | uses the file extension |

## Scheme 2 implementation (parser.cpp, first_follow.h)
* `first_follow.h` defines `symset` (bitset of tokens, `+` = union) and the FIRST/FOLLOW sets.
* Every grammar function gets a sync set `follow` = FOLLOW(construct) + caller's set.
* `test_and_skip(FIRST, FOLLOW, err)` — at the start of a construct. If the token is not in FIRST: report, skip until FIRST ∪ FOLLOW ∪ EOF. FIRST → `true`, parse the construct (resume). FOLLOW/EOF → `false`, abandon; the token is **not consumed** and the caller handles it.
* `expect(sym, RESUME, FOLLOW)` — a required terminal mid-construct; RESUME = FIRST of what follows `sym`. Skips to sym / RESUME / FOLLOW. RESUME → continue construct, FOLLOW → return to caller.
* Cascades: after an error, further syntax messages are suppressed until a token is accepted by the grammar.
* EOF: `end_of_program` stops every skip; `advance()` never reads past it; every loop consumes a token or exits.
* IDENT is kept out of sync sets inside statements/expressions (only keyword statement starters), because identifiers also occur inside expressions.

### Main sets
| Set | Tokens |
|---|---|
| FIRST(block) | IDENT, PROCEDURE, FUNCTION, BEGIN |
| FIRST(declaration) | IDENT, PROCEDURE, FUNCTION |
| FIRST(type) | INTEGER, REAL, STRING, BOOLEAN |
| FIRST(statement) | IDENT, NULL, EXIT, RETURN, READ, WRITE, WRITELN, IF, WHILE, FOR, LOOP |
| FIRST(expr) | IDENT, literals, TRUE, FALSE, EOF, (, NOT, ODD, +, - |
| FOLLOW(program) | EOF |
| FOLLOW(block) | ; |
| FOLLOW(declaration) | IDENT, PROCEDURE, FUNCTION, BEGIN |
| FOLLOW(statement) | ; |
| FOLLOW(statement_list) | END (block/loop/else), ELSIF ELSE END (if) |
| FOLLOW(expr) | ; THEN LOOP , ) (+ operators of enclosing levels) |

### Scenario 1 (FIRST) — `scenario1_first.lille`
`total : 5 6 integer;` → `type()` detects error #96 at `5`; FIRST(type) = {INTEGER, REAL, STRING, BOOLEAN}; skips `5 6`; stops at `INTEGER` ∈ FIRST; `type()` resumes and the declaration completes. Also `) ) n := total;` → `statement_list()` skips `) )`, resumes at `n` ∈ FIRST(statement).

### Scenario 2 (FOLLOW) — `scenario2_follow.lille`
`x := 5 * ;` → `primary()` detects error #135 at `;`; FIRST(primary) does not contain `;` but the sync set does; nothing skipped; `primary()` returns type unknown; `term`/`expr2`/`expression`/`identifier_statement` return; `statement_list()` consumes `;` and parses `y := x + 1;` normally. Same for `if x > then` — `if_statement()` consumes THEN.

## Semantic integration
* Semantic errors no longer stop compilation.
* Unknown types (from syntax errors / undeclared names) are never type checked → no misleading errors.
* Checks needing a complete construct (109 missing RETURN, 97/100 argument count, 110, 93) are skipped if the construct had a syntax error.
* Scopes always entered/exited in pairs; table printed on every scope exit.
* Each undeclared name reported once.

## Known limitations
LL(1) limits: a missing `END IF` before the block's `END` gives two messages; a missing BEGIN makes statements parse as declarations (one message shown).
