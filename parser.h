/*
 * Gracie Mitchell | CSC-4510 | Error Recovery / Completed Compiler Phase
 * Recursive-descent parser for Lille with Scheme 2 (FIRST/FOLLOW) syntax error recovery.
 *
 *   - Every grammar function receives a synchronisation set ("follow"): the FOLLOW set of the
 *     construct in its current context, joined with the sets inherited from its callers.
 *   - test_and_skip(FIRST, FOLLOW, err) and expect(sym, RESUME, FOLLOW) report an error and skip
 *     tokens until a FIRST token (resume inside the current construct) or a FOLLOW token (give up
 *     on the construct and return to the caller, leaving the token unconsumed) or EOF.
 *   - After an error, further syntax errors are suppressed until a token is accepted by the
 *     grammar again, so one mistake produces one message.
 *   - Semantic analysis continues after errors. An expression whose type could not be
 *     determined gets type_unknown, and no type check is made against an unknown type.
 *
 * Gracie Mitchell | CSC-4510 | Lille Parser Phase + Semantic Analysis Phase
 *   - Declarations are entered into the array-of-BSTs id_table, and scopes are
 *     opened/closed for the program, each procedure/function and each FOR loop.
 *   - Every expression-parsing function RETURNS the type of the expression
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
#include "first_follow.h"
#include <set>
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

    // ---- Error-recovery state ----
    bool suppressing = false;           // true from a syntax error until the grammar accepts a token
    int damage = 0;                     // syntax + lexical errors so far (suppressed ones included).
                                        // A construct whose parse changed this value is "damaged",
                                        // and semantic checks that need complete information are skipped.
    bool trace_recovery = false;        // -t flag: print what recovery skips (off by default)
    std::set<std::string> undeclared;   // names already reported as undeclared (report each name once)

    // ---- Context used by statement-level semantic checks ----
    id_table_entry* current_sub = nullptr;  // subprogram whose body is being parsed (nullptr = main program)
    bool saw_return = false;            // has the current function executed a RETURN yet?
    int loop_depth = 0;                 // number of enclosing LOOP/WHILE/FOR statements

    // ---- Token helpers ----
    S look() const;
    bool at(S s) const;
    bool in(const symset& set) const;
    token* cur() const;
    void advance();                     // next token; skips tokens the scanner rejected; never passes EOF
    void accept();                      // the grammar matched the current token: consume it

    // ---- Scheme 2 error recovery ----
    void syntax_error(int error_no, const char* where);
    void skip_to(const symset& stop, const char* where);
    bool test_and_skip(const symset& first, const symset& follow, int error_no, const char* where);
    bool expect(S s, const symset& resume, const symset& follow, const char* where);
    token* expect_ident(const symset& resume, const symset& follow, const char* where);
    void end_closer(S closer, const symset& follow, const char* where);

    // ---- Semantic helpers ----
    void semantic(token* where, int error_no);
    static bool is(lille_type t, T want);
    static bool known(lille_type t);
    static bool is_arith(lille_type t);
    static bool compatible(lille_type a, lille_type b);
    id_table_entry* lookup(token* id);
    bool declare(id_table_entry* e);
    void check_call(id_table_entry* sub, token* id);

    // ---- Grammar nonterminals (each receives its synchronisation set) ----
    void program();
    token* block(token* owner, int end_error, const symset& follow);
    void variable_declaration(const symset& follow);
    void subprogram(const symset& outer);
    void param_list(id_table_entry* sub, bool function, const symset& follow);
    void param(id_table_entry* sub, bool function, const symset& follow);
    lille_type type(const symset& follow);
    std::vector<token*> ident_list(const symset& follow);
    void statement_list(const symset& follow);
    void statement(const symset& list_follow);
    void identifier_statement(const symset& sync);
    void if_statement(const symset& list_follow);
    void while_statement(const symset& list_follow);
    void for_statement(const symset& list_follow);
    void loop_statement(const symset& list_follow);
    void exit_statement(const symset& sync);
    void return_statement(const symset& sync);
    void read_statement(const symset& sync);
    void write_statement(const symset& sync);
    void args(id_table_entry* sub, const symset& follow);
    void condition(int error_no, const symset& follow);
    expr_info expression(const symset& follow);
    expr_info simple_expr(const symset& follow);
    expr_info expr2(const symset& follow);
    expr_info term(const symset& follow);
    expr_info factor(const symset& follow);
    expr_info primary(const symset& follow);
public:
    parser(scanner* s, error_handler* e, id_table* t) : lex(s), errors(e), table(t) {}
    void set_trace(bool on) { trace_recovery = on; }
    void parse();
};
#endif
