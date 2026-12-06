# CSC-4510 Lille Compiler — Semantic Analysis Phase

Gracie Mitchell | CSC-4510

## Build and run

```sh
make clean
make
./compiler program5                                  # valid: nested scopes, 0 errors
./compiler semantic_tests/valid_nested_scopes.lille  # valid: 4 scope levels, shadowing, constants
./compiler semantic_tests/err_undeclared.lille       # semantic error #81
./compiler semantic_tests/err_assign_type.lille      # semantic error #93
```

To run every test at once:

```sh
for f in program? semantic_tests/*.lille; do echo "== $f"; ./compiler $f | tail -1; done
```

## Files added or changed in this phase

| File | Change |
|---|---|
| `id_table_entry.h/.cpp` | **New.** One symbol-table record: name, type, kind, level, line, position, offset, constant value, parameter list, return type, trace flag. |
| `id_table.h/.cpp` | Array-of-BSTs symbol table: `enter_scope`, `exit_scope`, `add_table_entry`, `lookup`, `lookup_current_scope`, `dump_id_table`, predefined functions. |
| `parser.h/.cpp` | Semantic actions added to the recursive-descent parser; expression functions return types. |
| `compiler.cpp` | Creates the `id_table` and passes it to the scanner and parser. |
| `scanner.cpp` | Pragmas `TRACE`, `UNTRACE`, `DEBUG`, `ERROR_LIMIT` now act on the table / error handler. |
| `makefile` | Builds `id_table_entry`, `lille_type`, `lille_kind`; `make clean` also removes `compiler`. |
| `semantic_tests/` | New test programs (1 valid, 27 with one semantic error each). |

## Symbol table design (array of BSTs)

```
sym_table[0] -> BST: INT2REAL, INT2STRING, <program name>, REAL2INT, REAL2STRING
sym_table[1] -> BST: global variables, constants, procedures, functions
sym_table[2] -> BST: parameters + locals of a subprogram (or a FOR-loop index)
sym_table[3] -> ...  deeper nesting
```

* **Insert** (`add_table_entry`) — BST insert into `sym_table[scope_level]`, keyed on the upper-case name. If the name is already in *that* tree, error 82 is reported. A name in an outer tree may be redeclared (shadowing).
* **Lookup** (`lookup`) — search `sym_table[scope_level]`, then `scope_level-1`, … down to 0; the first match is the innermost visible declaration. Not found → error 81.
* **Enter scope** — `scope_level++` and start an empty tree. Done for the program body, each procedure/function (after its name is inserted in the enclosing scope), and each FOR loop.
* **Exit scope** — print *all* active levels (format follows the reference output) with an inorder traversal (alphabetical), then delete the innermost tree's nodes and `scope_level--`. Entries are kept alive because a subprogram's parameter list still points to them.

## Semantic rules checked

The parser stops at the **first** error (syntax or semantic), as the assignment allows. Errors print the message, error number, and `(line, position)`; positions are 0-based columns, the convention the scanner already used.

| # | Rule |
|---|---|
| 81 / 82 | Undeclared identifier / duplicate declaration in the same scope |
| 85 | `:=` and `READ` targets must be a variable or REF parameter (not a constant, VALUE parameter, FOR index, procedure, function or program name) |
| 93 | Assignment: LHS and RHS types must be identical (no implicit int↔real; use `INT2REAL` etc.) |
| 114 / 116 | `+ - * / **` need arithmetic operands of the same type |
| 115 | `&` needs two strings |
| 117 / 119 | `and`, `or`, `not` need booleans; `odd` needs an integer |
| 114 / 84 | Relational operands must match; `< <= > >=` need integer, real or string |
| 103 / 104 | IF/ELSIF/WHILE/EXIT WHEN conditions must be boolean; FOR and `IN` ranges must be integer |
| 84 / 86 | WRITE/WRITELN items must be integer, real or string; READ targets integer, real or string |
| 90 / 91 / 121 | Call statements must name a procedure; procedures/program name can't be used as values; `name(args)` in an expression must be a function |
| 97 / 100 / 98 / 99 | Actual vs formal parameters: count, too many, type, and REF actuals must be assignable variables |
| 123 | Functions may only have VALUE parameters |
| 87 / 88 / 109 | RETURN value must match the function's type (procedures return no value); RETURN not allowed in the main program; a function needs at least one RETURN |
| 89 | EXIT only inside LOOP/WHILE/FOR |
| 107 / 75 | `end name` must match the subprogram / program name |
| 110 / 111 | A CONSTANT needs a value; an initial literal must match the declared type |

## Testing

| Test | Expected | Result |
|---|---|---|
| `program1` … `program9` | 0 errors, table printed on each scope exit | ✔ |
| `semantic_tests/valid_nested_scopes.lille` | 0 errors, levels 0–3 printed, `COUNT` shadowed in `OUTER` | ✔ |
| `semantic_tests/err_*.lille` (27 files) | exactly the error named in the file name | ✔ |
| `parser_tests/valid_precedence.lille` | now error 115: `1 + 2 * 3 & " test"` concatenates an integer | ✔ (syntactically valid, semantically invalid) |

`parser_tests/declaration_after_begin.lille` and `invalid_empty_call_args.lille` now report error 81 (undeclared `x` / `hello`) instead of a syntax error, because in a one-pass compiler that use comes before the syntax problem.

## Notes

* Debugging output in `scanner.h` and `id_table.h` is off. The symbol-table dump is not tied to the debug flag and is always printed.
* Offsets: each data item gets the next slot in its scope (0, 1, 2, …), as in the reference output. They are placeholders until code generation.
* Interpretation choices where the Lille documentation should be checked: VALUE parameters are read-only (error 85's wording); `READ` accepts string variables; `**` requires both operands to have the same arithmetic type.

> **Final phase update:** the parser no longer stops at the first error (see ERROR_RECOVERY_README.md), and READ now requires integer or real variables (error 86).
