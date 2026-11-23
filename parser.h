/*
 * Gracie Mitchell | CSC-4510 | Lille Parser Phase + Semantic Analysis Phase
 * Predictive LL(1) recursive-descent syntax analysis using the starter scanner.
 *
 * Semantic phase additions:
 *   - Declarations are entered into the array-of-BSTs id_table, and scopes are
 *     opened/closed for the program, each procedure/function and each FOR loop.
 *   - Every expression-parsing function now RETURNS the type of the expression
 *     it recognised (a synthesized attribute), so type rules are checked as the
 *     parse proceeds -- no separate AST pass is needed.
 *   - The parser tracks context (current subprogram, loop depth) to check
 *     RETURN and EXIT placement.
 */
#ifndef LILLE_PARSER_H
#define LILLE_PARSER_H
#include "scanner.h"
#include "error_handler.h"
#include "id_table.h"
#include "id_table_entry.h"
#include "lille_type.h"
#include "lille_kind.h"
#include <initializer_list>
#include <string>
#include <vector>

class parser {
    using S = symbol::symbol_type;
    using T = lille_type::lille_ty;

    // Result of analysing an expression: its type, plus the symbol-table entry
    // when the whole expression is just one variable/parameter name. The entry
    // is needed to check that a REF actual parameter is assignable.
    struct expr_info {
        lille_type ty;
        id_table_entry* var;
    };

    scanner* lex;
    error_handler* errors;
    id_table* table;                    // symbol table shared with the scanner (pragmas)
    bool failed = false;

    // Context used by statement-level checks.
    id_table_entry* current_sub = nullptr;  // subprogram whose body is being parsed (nullptr = main program)
    bool saw_return = false;            // has the current function executed a RETURN yet?
    int loop_depth = 0;                 // number of enclosing LOOP/WHILE/FOR statements

    // Token helpers.
    S look() const;
    bool at(S s) const;
    bool in(std::initializer_list<S> choices) const;
    token* cur() const;
    void take(S s);
    void syntax(const std::string& expected);
    void semantic(token* where, int error_no);

    // Semantic helpers.
    static bool is(lille_type t, T want);
    static bool is_arith(lille_type t);
    static bool compatible(lille_type a, lille_type b);
    id_table_entry* lookup(token* id);
    void declare(id_table_entry* e);
    void check_call(id_table_entry* sub, token* id);

    // Grammar nonterminals.
    token* name();
    lille_type type();
    std::vector<token*> identifiers();
    void declaration();
    void parameters(id_table_entry* sub, bool function);
    void subprogram();
    void block();
    void statements(std::initializer_list<S> follow);
    void statement();
    void args(id_table_entry* sub, token* id);
    void output();
    void read_statement();
    void condition(int error_no);
    expr_info expression();
    expr_info simple();
    expr_info term();
    expr_info unary();
    expr_info power();
    expr_info primary();
    bool starts_expr() const;
    bool starts_statement() const;
public:
    parser(scanner* s, error_handler* e, id_table* t) : lex(s), errors(e), table(t) {}
    void parse();
};
#endif
