/*
 * Gracie Mitchell | CSC-4510 | Error Recovery / Completed Compiler Phase
 *
 * Recursive-descent parser for Lille with SCHEME 2 SYNTAX ERROR RECOVERY.
 * The parser no longer stops at the first error; it reports the error, resynchronises using the
 * FIRST and FOLLOW sets of the grammar (first_follow.h) and carries on, so several independent
 * errors in one program are all found.
 *
 * How Scheme 2 works here
 * -----------------------
 * Each grammar function is given a synchronisation set "follow": the FOLLOW set of its construct
 * in the current context PLUS the synchronisation set of its caller (so an outer construct can
 * still stop a skip that started deep inside an expression).
 *
 *   test_and_skip(FIRST, FOLLOW, err)  -- used where a construct must START.
 *       If the current token is in FIRST, nothing happens. Otherwise error err is reported and
 *       tokens are skipped until a token in FIRST or FOLLOW (or EOF) is reached.
 *         stopped on FIRST  -> returns true:  parse the construct (resume inside it)
 *         stopped on FOLLOW -> returns false: the construct is abandoned; the caller processes the
 *                                             token, which is NOT consumed
 *
 *   expect(sym, RESUME, FOLLOW)        -- used for a required terminal in the MIDDLE of a construct.
 *       RESUME is the FIRST set of what comes after sym in the production. If sym is missing,
 *       "sym expected" is reported and tokens are skipped until sym, a RESUME token or a FOLLOW
 *       token. On sym: it is consumed. On RESUME: sym is treated as missing and the construct
 *       continues. On FOLLOW/EOF: returns false so the caller can abandon the construct.
 *
 * Cascade control: after one syntax error, further syntax errors are not printed until the parser
 * accepts a token as part of the grammar (accept()); skipped tokens do not count. Lexical errors
 * (tokens the scanner already rejected, symbol nul) are skipped by advance() and also start
 * suppression, so a bad number does not also produce a syntax error.
 *
 * EOF: end_of_program is a member of every stop set, skip loops end there, and advance() never asks
 * the scanner for a token past it. Every loop in the parser either consumes a token per iteration or
 * exits, so recovery cannot loop forever.
 *
 * Integration with semantic analysis
 * ----------------------------------
 *   - Semantic errors are reported and analysis continues (no exception / early stop).
 *   - An expression that could not be analysed (syntax error, undeclared name) has type_unknown;
 *     no type rule is checked against an unknown type, so a syntax error does not cause misleading
 *     type errors later.
 *   - Checks that need a complete construct (missing RETURN 109, argument count 97/100, CONSTANT
 *     without value 110, ...) are skipped when the construct contained a syntax error ("damage").
 *   - Scopes are always entered and exited in pairs, even when a construct is abandoned, so the
 *     symbol table stays consistent and is printed on every scope exit.
 *   - Identifiers whose declaration was damaged are still declared (with type unknown when the
 *     type was lost), and each undeclared name is reported only once.
 *
 * Gracie Mitchell | CSC-4510 | Lille Parser Phase + Semantic Analysis Phase
 * Hand-written LL(1) parser. Each function implements a grammar nonterminal; decisions depend on
 * FIRST sets, and nullable sequences stop at FOLLOW tokens. Semantic analysis is done in the same
 * pass (syntax-directed translation): declarations insert id_table_entry records into the current
 * scope's BST, every use of a name is looked up from the innermost scope outward, and expression
 * functions return the expression's type so operators, assignments, conditions, calls and RETURN
 * values can be type checked.
 *
 * Error numbers come from error_handler.cpp (the Lille error list):
 *  syntax:   0-59 "<symbol> expected"  77 text after program  78 declaration or BEGIN expected
 *            80 statement expected     94 parameter mode      96 type name expected
 *            112 literal expected      135 expression expected
 *  semantic: 75 end name /= program name     81 undeclared         82 duplicate in scope
 *            84 int/real/string expected     85 not assignable     86 int/real var expected (READ)
 *            87 bad RETURN value             88 RETURN outside sub  89 EXIT outside loop
 *            90 not a procedure              91 illegal identifier  93 := type mismatch
 *            97 wrong # of params            98 param type mismatch 99 param kind mismatch (REF)
 *           100 too many actual params      103 boolean condition  104 integer range
 *           107 end name /= block name      109 function w/o RETURN 110 constant needs value
 *           111 literal /= declared type    114 operand types differ 115 & needs strings
 *           116 arithmetic operand needed   117 boolean operand    119 integer operand (ODD)
 *           121 function call expected      123 functions take VALUE params only
 */
#include "parser.h"
#include <iostream>

using S = symbol::symbol_type;
using T = lille_type::lille_ty;
using namespace lille_sets;

/* ===========================================================================
 * Token helpers
 * ========================================================================= */
S parser::look() const { return lex->this_token()->get_sym(); }
bool parser::at(S s) const { return lex->have(s); }
bool parser::in(const symset& set) const { return set.contains(look()); }
token* parser::cur() const { return lex->this_token(); }

static std::string describe(token* t)
// Readable form of a token for the -t recovery trace.
{
    std::string s;
    switch (t->get_sym()) {
        case symbol::identifier:     s = "identifier " + t->get_identifier_value(); break;
        case symbol::integer:        s = "integer literal " + std::to_string(t->get_integer_value()); break;
        case symbol::real_num:       s = "real literal"; break;
        case symbol::strng:          s = "string literal \"" + t->get_string_value() + "\""; break;
        case symbol::end_of_program: s = "END OF FILE"; break;
        default:                     s = t->get_symbol()->symtostr();
    }
    return "'" + s + "' at (" + std::to_string(t->get_line_number()) + ", "
           + std::to_string(t->get_pos_on_line()) + ")";
}

void parser::advance() {
    // EOF safety: once the end of the input is reached the parser never asks for another token.
    if (at(S::end_of_program)) return;
    lex->get_token();
    // A nul token means the scanner found a lexical error and has already reported it.
    // Skip it here, and suppress the syntax error its absence would otherwise cause.
    while (at(S::nul)) {
        damage++;
        suppressing = true;
        lex->get_token();
    }
}

void parser::accept() {
    // The current token is part of a correct parse: recovery is complete, report errors again.
    suppressing = false;
    advance();
}

/* ===========================================================================
 * Scheme 2 error recovery
 * ========================================================================= */
void parser::syntax_error(int error_no, const char* where) {
    damage++;
    bool shown = !suppressing;          // one message per error, not per follow-on mismatch
    if (shown) errors->flag(cur(), error_no);
    suppressing = true;
    if (trace_recovery)
        std::cout << "    [recovery:" << where << "] error #" << error_no << " at " << describe(cur())
                  << (shown ? "" : " (not printed: follows an earlier error, no token accepted since)") << std::endl;
}

void parser::skip_to(const symset& stop, const char* where) {
    // Discard tokens until one is in the stop set. end_of_program is always a stopping point,
    // so this loop always terminates.
    while (!in(stop) and !at(S::end_of_program)) {
        if (trace_recovery) std::cout << "    [recovery:" << where << "] skip " << describe(cur()) << std::endl;
        advance();
    }
}

bool parser::test_and_skip(const symset& first, const symset& follow, int error_no, const char* where) {
    // Called where a construct has to begin. Returns true if parsing of the construct can go
    // ahead (current token in FIRST), false if it must be abandoned (current token in FOLLOW or EOF).
    if (in(first)) return true;
    syntax_error(error_no, where);
    skip_to(first + follow, where);
    bool resume = in(first);
    if (trace_recovery)
        std::cout << "    [recovery:" << where << "] stop at " << describe(cur())
                  << (resume ? " -- in FIRST: resume this construct" : " -- in FOLLOW/EOF: return to caller") << std::endl;
    return resume;
}

bool parser::expect(S s, const symset& resume, const symset& follow, const char* where) {
    // A required terminal s. RESUME = FIRST of whatever follows s in the production.
    if (at(s)) { accept(); return true; }
    int error_no = expected_symbol_error(s);
    syntax_error(error_no, where);
    skip_to(symset{s} + resume + follow, where);
    if (at(s)) {                        // extra tokens were skipped; the symbol itself is here
        if (trace_recovery) std::cout << "    [recovery:" << where << "] found the expected symbol -- continue" << std::endl;
        accept();
        return true;
    }
    bool go_on = in(resume);            // symbol missing, but the rest of the construct starts here
    if (trace_recovery)
        std::cout << "    [recovery:" << where << "] stop at " << describe(cur())
                  << (go_on ? " -- in FIRST of the rest: continue this construct" : " -- in FOLLOW/EOF: return to caller") << std::endl;
    return go_on;
}

token* parser::expect_ident(const symset& resume, const symset& follow, const char* where) {
    // Like expect(IDENTIFIER, ...) but returns the identifier token (nullptr if missing).
    if (at(S::identifier)) { token* t = cur(); accept(); return t; }
    syntax_error(0, where);             // Identifier expected.
    skip_to(symset{S::identifier} + resume + follow, where);
    if (at(S::identifier)) { token* t = cur(); accept(); return t; }
    return nullptr;                     // caller continues if in RESUME, otherwise gives up
}

void parser::end_closer(S closer, const symset& follow, const char* where) {
    // After END in "END IF" / "END LOOP". A wrong closer word (END LOOP for an IF) is reported and
    // consumed here; otherwise IF/LOOP -- which also start statements -- would be re-parsed as a new
    // statement and cause a second, misleading error.
    if (at(closer)) { accept(); return; }
    if (at(S::if_sym) or at(S::loop_sym)) {
        syntax_error(expected_symbol_error(closer), __func__);
        advance();
        return;
    }
    expect(closer, symset{}, follow, where);
}

/* ===========================================================================
 * Semantic helpers
 * ========================================================================= */
void parser::semantic(token* where, int error_no) {
    // Report a static-semantic error at the offending token (line, position) and keep going.
    errors->flag(where, error_no);
}
bool parser::is(lille_type t, T want) { return t.is_type(want); }
bool parser::known(lille_type t) { return !t.is_type(T::type_unknown); }
bool parser::is_arith(lille_type t) { return is(t, T::type_integer) or is(t, T::type_real); }
bool parser::compatible(lille_type a, lille_type b) {
    // Lille has no implicit conversions (that is what INT2REAL etc. are for),
    // so two types are compatible only if they are identical.
    return a.is_type(b);
}
id_table_entry* parser::lookup(token* id) {
    // Scoped lookup: innermost BST first, then each enclosing level.
    id_table_entry* e = table->lookup(id);
    if (e == nullptr and undeclared.insert(id->get_identifier_value()).second)
        semantic(id, 81);               // Identifier not previously declared (reported once per name).
    return e;
}
bool parser::declare(id_table_entry* e) {
    // add_table_entry() reports error 82 for a duplicate in the same scope.
    return table->add_table_entry(e);
}
void parser::check_call(id_table_entry* sub, token* id) {
    // Parameterless use of a subprogram name: it must not expect parameters.
    if (sub->number_of_params() != 0) semantic(id, 97);
}

/* ===========================================================================
 * Program and block
 * ========================================================================= */
void parser::parse() {
    lex->get_token();                   // prime the LL(1) lookahead
    while (at(S::nul)) { damage++; suppressing = true; lex->get_token(); }
    program();
}

void parser::program() {
    // program ::= PROGRAM ident IS block ;          FOLLOW(program) = { EOF }
    const symset follow = FOLLOW_PROGRAM;
    // Scheme 2 at the start of the input: skip to PROGRAM (FIRST) or to the rest of the header /
    // the start of the block. A misspelt keyword ("progam p is") is skipped together with the name,
    // instead of being mistaken for the program name.
    token* prog = nullptr;
    if (test_and_skip(symset{S::program_sym}, symset{S::is_sym, S::begin_sym, S::procedure_sym, S::function_sym} + follow, 47, __func__)) {
        accept();
        prog = expect_ident(symset{S::is_sym} + FIRST_BLOCK, follow, __func__);
    }
    // The program name is recorded at level 0 beside the predefined functions.
    if (prog != nullptr)
        declare(new id_table_entry(prog, lille_type(T::type_prog), lille_kind(lille_kind::unknown), table->scope(), 0));
    expect(S::is_sym, FIRST_BLOCK, follow, __func__);

    table->enter_scope();               // global declarations live at level 1
    block(prog, 75, follow);
    expect(S::semicolon_sym, symset{}, follow, __func__);
    if (!at(S::end_of_program)) {       // nothing may follow the final ';'
        syntax_error(77, __func__);
        skip_to(follow, __func__);
    }
    table->exit_scope();                // final dump: levels 0 and 1
}

token* parser::block(token* owner, int end_error, const symset& follow) {
    // block ::= { declaration } BEGIN statement_list END [ ident ]
    // FIRST(block) = { IDENT, PROCEDURE, FUNCTION, BEGIN }. The ';' after the block is the caller's.
    // follow = synchronisation set of the enclosing construct (never contains IDENT).
    // Returns the END token (used for error 109), or nullptr if END was missing.
    const symset no_begin  = STATEMENT_KEYWORDS + S::end_sym + follow;   // BEGIN forgotten / block over

    test_and_skip(FIRST_BLOCK, no_begin, 78, __func__);
    while (in(FIRST_DECL)) {
        if (at(S::identifier)) variable_declaration(follow);
        else subprogram(follow);
        // After a declaration only another declaration or BEGIN may come.
        if (!in(FIRST_BLOCK)) test_and_skip(FIRST_BLOCK, no_begin, 78, __func__);
    }
    // If BEGIN is missing but a statement starts here, carry on with the statements.
    expect(S::begin_sym, FIRST_STATEMENT, symset{S::end_sym} + follow, __func__);
    statement_list(FOLLOW_STMT_LIST_END + follow);

    token* end_tok = cur();
    if (!expect(S::end_sym, symset{}, follow, __func__)) return nullptr;
    if (at(S::identifier)) {            // optional repeated program / subprogram name must match
        token* end_name = cur();
        accept();
        if (owner != nullptr and end_name->get_identifier_value() != owner->get_identifier_value())
            semantic(end_name, end_error);
    }
    return end_tok;
}

/* ===========================================================================
 * Declarations
 * ========================================================================= */
std::vector<token*> parser::ident_list(const symset& follow) {
    // ident_list ::= ident { , ident }
    std::vector<token*> ids;
    token* t = expect_ident(symset{S::comma_sym}, follow, __func__);
    if (t != nullptr) ids.push_back(t);
    while (at(S::comma_sym) or at(S::identifier)) {
        if (at(S::comma_sym)) accept();
        else syntax_error(7, __func__);           // "x y : integer" -- comma missing; FIRST(ident) lets us resume
        t = expect_ident(symset{S::comma_sym}, follow, __func__);
        if (t != nullptr) ids.push_back(t);
    }
    return ids;
}

lille_type parser::type(const symset& follow) {
    // type ::= INTEGER | REAL | STRING | BOOLEAN
    if (!test_and_skip(FIRST_TYPE, follow, 96, __func__)) return lille_type(T::type_unknown);
    lille_type t;
    if (at(S::integer_sym)) t = lille_type(T::type_integer);
    else if (at(S::real_sym)) t = lille_type(T::type_real);
    else if (at(S::string_sym)) t = lille_type(T::type_string);
    else t = lille_type(T::type_boolean);
    accept();
    return t;
}

void parser::variable_declaration(const symset& outer) {
    // declaration ::= ident_list : [ CONSTANT ] type [ := literal ] ;
    // outer = synchronisation set of the enclosing block.
    // follow = FOLLOW(declaration) = { IDENT, PROCEDURE, FUNCTION, BEGIN } + outer
    // inner  = the same without IDENT, used inside the declaration: a misspelt type name such as
    //          "intger" is an identifier and must be skipped, not taken as the next declaration.
    const symset follow = FOLLOW_DECL + outer;
    const symset inner = symset{S::procedure_sym, S::function_sym, S::begin_sym} + outer;
    const int before = damage;
    const symset after_colon = FIRST_TYPE + S::constant_sym;
    std::vector<token*> ids = ident_list(symset{S::colon_sym} + after_colon + S::semicolon_sym + follow);

    // Missing ':' but a type follows ("x integer;") -> resume at the type.
    bool have_colon = expect(S::colon_sym, after_colon, symset{S::semicolon_sym} + follow, __func__);
    if (have_colon) {
        bool is_const = false;
        if (at(S::constant_sym)) { accept(); is_const = true; }
        lille_type ty = type(symset{S::becomes_sym, S::semicolon_sym} + inner);   // FOLLOW(type) = { :=, ; }

        // Grammar permits literal initialization (not an arbitrary expression).
        token* lit = nullptr;
        if (at(S::becomes_sym)) {
            accept();
            if (test_and_skip(FIRST_LITERAL, symset{S::semicolon_sym} + inner, 112, __func__)) {
                lit = cur();
                accept();
            }
        }
        // A CONSTANT must be given a value, and the literal must match the declared type.
        // Only checked when the declaration was complete, so a syntax error does not cascade.
        if (damage == before) {
            if (is_const and lit == nullptr) semantic(cur(), 110);
            if (lit != nullptr) {
                S k = lit->get_sym();
                T lit_ty = (k == S::integer) ? T::type_integer : (k == S::real_num) ? T::type_real
                         : (k == S::strng) ? T::type_string : T::type_boolean;
                if (!is(ty, lit_ty)) semantic(lit, 111);
            }
        }
        // Every name in the list gets its own entry in the CURRENT scope's BST. If the type was
        // lost to a syntax error it is UNKNOWN; later uses of the name are then not type checked
        // (and are not reported as undeclared).
        for (token* id : ids) {
            id_table_entry* e = new id_table_entry(id, ty,
                lille_kind(is_const ? lille_kind::constant : lille_kind::variable), table->scope(), 0);
            if (lit != nullptr and known(ty) and damage == before) {
                switch (lit->get_sym()) {
                    case S::integer:  e->set_int_value(lit->get_integer_value()); break;
                    case S::real_num: e->set_real_value(lit->get_real_value()); break;
                    case S::strng:    e->set_string_value(lit->get_string_value()); break;
                    case S::true_sym: e->set_bool_value(true); break;
                    default:          e->set_bool_value(false); break;
                }
            }
            declare(e);
        }
    }
    // FOLLOW(declaration) holds the start of the next declaration, so a missing ';' just resumes.
    expect(S::semicolon_sym, symset{}, follow, __func__);
}

void parser::param(id_table_entry* sub, bool function, const symset& follow) {
    // param ::= ident_list : ( VALUE | REF ) type
    std::vector<token*> ids = ident_list(symset{S::colon_sym, S::value_sym, S::ref_sym} + FIRST_TYPE + follow);
    lille_kind mode(lille_kind::value_param);
    lille_type ty(T::type_unknown);

    if (expect(S::colon_sym, symset{S::value_sym, S::ref_sym} + FIRST_TYPE, follow, __func__)) {
        token* mode_tok = cur();
        // Mode missing ("a : integer") -> report and resume at the type.
        if (test_and_skip(symset{S::value_sym, S::ref_sym}, FIRST_TYPE + follow, 94, __func__)) {
            if (at(S::ref_sym)) mode = lille_kind(lille_kind::ref_param);
            accept();
            if (function and mode.is_kind(lille_kind::ref_param)) semantic(mode_tok, 123);  // Functions: VALUE params only.
        }
        ty = type(follow);
    }
    // Each formal goes into the subprogram's own scope AND onto the subprogram's parameter list
    // (used later to check calls). Damaged parameters are kept (type unknown) so that the body
    // and the calls are not flooded with "undeclared" / "wrong number of parameters" errors.
    for (token* id : ids) {
        id_table_entry* p = new id_table_entry(id, ty, mode, table->scope(), 0);
        if (declare(p)) sub->add_param(p);
    }
}

void parser::param_list(id_table_entry* sub, bool function, const symset& follow) {
    // param_list ::= param { ; param }       FIRST(param) = { IDENT }   FOLLOW(param_list) = { ) }
    if (!test_and_skip(symset{S::identifier}, follow, 0, __func__)) return;   // "()" is not allowed
    for (;;) {
        param(sub, function, symset{S::semicolon_sym} + follow);
        if (at(S::semicolon_sym)) {
            accept();
            if (!test_and_skip(symset{S::identifier}, follow, 0, __func__)) return;
        } else if (at(S::identifier)) {
            syntax_error(5, __func__);            // ';' missing between parameters: FIRST(param) -> resume
        } else return;
    }
}

void parser::subprogram(const symset& outer) {
    // PROCEDURE ident [ ( param_list ) ] IS block ;
    // FUNCTION  ident [ ( param_list ) ] RETURN type IS block ;
    // outer = synchronisation set of the enclosing block (no IDENT).
    const bool function = at(S::function_sym);
    accept();
    const symset follow = FOLLOW_DECL + outer;                 // FOLLOW(declaration)
    const symset inner = symset{S::procedure_sym, S::function_sym, S::begin_sym} + outer;   // without IDENT (see variable_declaration)
    const symset header = symset{S::left_paren_sym, S::return_sym, S::is_sym};

    token* id = expect_ident(header, inner, __func__);
    id_table_entry* sub;
    if (id != nullptr) {
        sub = new id_table_entry(id, lille_type(function ? T::type_func : T::type_proc),
                                 lille_kind(lille_kind::unknown), table->scope(), 0);
        declare(sub);   // the NAME belongs to the enclosing scope (so callers can see it) ...
    } else {
        // Name missing: analyse the body anyway with a placeholder that is not in the table.
        sub = new id_table_entry("?", lille_type(function ? T::type_func : T::type_proc), lille_kind(lille_kind::unknown), table->scope());
    }
    table->enter_scope();               // ... while parameters and locals get a brand-new BST.

    // Save the enclosing context; nested subprograms have their own RETURN/EXIT context.
    id_table_entry* outer_sub = current_sub;
    bool outer_return = saw_return;
    int outer_loops = loop_depth;
    current_sub = sub; saw_return = false; loop_depth = 0;
    const int before = damage;

    if (at(S::left_paren_sym)) {
        accept();
        param_list(sub, function, symset{S::right_paren_sym, S::return_sym, S::is_sym} + inner);
        expect(S::right_paren_sym, symset{S::return_sym, S::is_sym}, inner, __func__);
    }
    if (function) {
        expect(S::return_sym, FIRST_TYPE, symset{S::is_sym} + inner, __func__);
        sub->set_return_type(type(symset{S::is_sym} + inner));        // FOLLOW(type) = { IS } here
    }
    // FIRST(block) is in follow, so "procedure p begin ..." (IS missing) continues with the block.
    expect(S::is_sym, FIRST_BLOCK, follow, __func__);

    // Nested statement lists may also stop at the next PROCEDURE/FUNCTION or the enclosing BEGIN
    // (e.g. when this subprogram's END is missing).
    token* end_tok = block(id, 107, symset{S::procedure_sym, S::function_sym, S::begin_sym} + outer);
    expect(S::semicolon_sym, symset{}, follow, __func__);

    // A function needs a RETURN -- unless a syntax error may have swallowed it.
    if (function and !saw_return and damage == before)
        semantic(end_tok != nullptr ? end_tok : cur(), 109);
    table->exit_scope();   // prints the whole table, then discards this subprogram's BST

    current_sub = outer_sub; saw_return = outer_return; loop_depth = outer_loops;
}

/* ===========================================================================
 * Statements
 * ========================================================================= */
void parser::statement_list(const symset& follow) {
    // statement_list ::= statement ; { statement ; }
    // FIRST = FIRST(statement); follow = FOLLOW(statement_list) in this context ({END} or
    // {ELSIF, ELSE, END}) + outer synchronisation set.
    if (!test_and_skip(FIRST_STATEMENT, follow, 80, __func__)) return;
    for (;;) {
        statement(follow);              // always consumes at least its first token
        // FOLLOW(statement) = { ; }
        if (at(S::semicolon_sym)) accept();
        else {
            // ';' missing. If the next statement starts here (FIRST), resume with it; otherwise
            // skip to a ';', the next statement or the end of the list.
            syntax_error(5, __func__);
            skip_to(FIRST_STATEMENT + S::semicolon_sym + follow, __func__);
            if (at(S::semicolon_sym)) accept();
        }
        if (in(FIRST_STATEMENT)) continue;
        if (in(follow)) return;
        // Neither another statement nor the end of the list (e.g. a stray ')' or ';').
        if (!test_and_skip(FIRST_STATEMENT, follow, 80, __func__)) return;
    }
}

void parser::statement(const symset& list_follow) {
    // Synchronisation set used inside a statement: FOLLOW(statement) = { ; }, the keywords that
    // can only start a new statement, and the end of the enclosing statement list.
    const symset sync = FOLLOW_STATEMENT + STATEMENT_KEYWORDS + list_follow;
    switch (look()) {
        case S::identifier:  identifier_statement(sync); break;
        case S::null_sym:    accept(); break;
        case S::write_sym:
        case S::writeln_sym: write_statement(sync); break;
        case S::read_sym:    read_statement(sync); break;
        case S::if_sym:      if_statement(list_follow); break;
        case S::while_sym:   while_statement(list_follow); break;
        case S::for_sym:     for_statement(list_follow); break;
        case S::loop_sym:    loop_statement(list_follow); break;
        case S::exit_sym:    exit_statement(sync); break;
        case S::return_sym:  return_statement(sync); break;
        default:             test_and_skip(FIRST_STATEMENT, list_follow, 80, __func__); break;  // not reached: caller checked FIRST
    }
}

void parser::identifier_statement(const symset& sync) {
    // ident := expr   |   ident [ ( expr {, expr} ) ]
    token* id = cur();
    const int before = damage;
    accept();
    id_table_entry* e = lookup(id);     // may be nullptr (error 81 reported once)

    if (at(S::becomes_sym) or at(S::equals_sym) or (in(FIRST_EXPR) and !at(S::left_paren_sym))) {
        // Assignment. "x = 1" or "x 1": ':=' is missing but an expression follows -> report and
        // resume with the expression (FIRST-based recovery).
        if (at(S::becomes_sym)) accept();
        else {
            syntax_error(23, __func__);
            if (at(S::equals_sym)) advance();
        }
        if (e != nullptr and !e->is_assignable() and known(e->type_of())) semantic(id, 85);
        token* start = cur();
        expr_info rhs = expression(sync);
        // LHS and RHS must have the same type. Not checked if the statement contained a syntax or
        // lexical error: the right-hand side might not be what the programmer wrote.
        if (e != nullptr and known(e->type_of()) and known(rhs.ty) and damage == before
            and !compatible(e->type_of(), rhs.ty))
            semantic(start, 93);
    } else {
        // Procedure call (with or without an argument list).
        if (e != nullptr and known(e->type_of()) and !is(e->type_of(), T::type_proc)) semantic(id, 90);
        id_table_entry* callee = (e != nullptr and e->is_subprogram()) ? e : nullptr;
        if (at(S::left_paren_sym)) args(callee, sync);
        else if (callee != nullptr) check_call(callee, id);
    }
}

void parser::args(id_table_entry* sub, const symset& follow) {
    // ( expr { , expr } ) -- walk the actual parameters and the formal parameter list in step:
    // count, type and mode must all agree. sub == nullptr: parse only (nothing to check against).
    accept();                           // '('
    const symset arg_sync = symset{S::comma_sym, S::right_paren_sym} + follow;
    const int before = damage;
    id_table_entry* formal = (sub != nullptr) ? sub->first_param() : nullptr;
    bool too_many = false;
    for (;;) {
        token* start = cur();
        const int d0 = damage;
        expr_info actual = expression(arg_sync);
        const bool clean = (damage == d0);
        if (sub != nullptr) {
            if (formal == nullptr) {
                if (!too_many and clean) semantic(start, 100);   // Too many actual parameters.
                too_many = true;
            } else {
                // A REF formal is an alias, so the actual must be a variable or REF parameter --
                // not a literal, expression, constant or VALUE param.
                if (clean and formal->kind_of().is_kind(lille_kind::ref_param)
                    and (actual.var == nullptr or !actual.var->is_assignable()))
                    semantic(start, 99);
                if (known(formal->type_of()) and known(actual.ty) and !compatible(formal->type_of(), actual.ty))
                    semantic(start, 98);   // Parameter types do not match.
                formal = formal->next_param_of();
            }
        }
        if (at(S::comma_sym)) { accept(); continue; }
        if (in(FIRST_EXPR)) { syntax_error(7, __func__); continue; }   // ',' missing: next argument starts here
        break;
    }
    token* close = cur();
    expect(S::right_paren_sym, symset{}, follow, __func__);
    if (sub != nullptr and formal != nullptr and damage == before)
        semantic(close, 97);            // Too few actual parameters.
}

void parser::write_statement(const symset& sync) {
    // WRITE [(] expr {, expr} [)]   |   WRITELN [ [(] expr {, expr} [)] ]
    const S kind = look();
    accept();
    // Parentheses around output expressions are optional; WRITELN can be empty.
    bool paren = at(S::left_paren_sym);
    if (paren) accept();
    if (kind == S::write_sym or paren or in(FIRST_EXPR)) {
        if (test_and_skip(FIRST_EXPR, symset{S::right_paren_sym} + sync, 135, __func__)) {
            const symset item_sync = symset{S::comma_sym, S::right_paren_sym} + sync;
            for (;;) {
                // Each item written must be an integer, real or string expression.
                token* start = cur();
                expr_info e = expression(item_sync);
                if (known(e.ty) and !(is_arith(e.ty) or is(e.ty, T::type_string))) semantic(start, 84);
                if (at(S::comma_sym)) { accept(); continue; }
                if (in(FIRST_EXPR) and !paren) { syntax_error(7, __func__); continue; }
                break;
            }
        }
    }
    if (paren) expect(S::right_paren_sym, symset{}, sync, __func__);
}

void parser::read_statement(const symset& sync) {
    // READ [(] ident {, ident} [)]
    // READ targets must be declared, assignable (variable or REF parameter), and of a type the
    // PAL machine can read: integer or real (error 86 "Integer or real variable expected").
    accept();
    bool paren = at(S::left_paren_sym);
    if (paren) accept();
    for (token* id : ident_list(symset{S::right_paren_sym} + sync)) {
        id_table_entry* e = lookup(id);
        if (e == nullptr or !known(e->type_of())) continue;
        if (!e->is_assignable()) semantic(id, 85);
        else if (!is_arith(e->type_of())) semantic(id, 86);
    }
    if (paren) expect(S::right_paren_sym, symset{}, sync, __func__);
}

void parser::condition(int error_no, const symset& follow) {
    // IF / ELSIF / WHILE / EXIT WHEN conditions must be boolean.
    token* start = cur();
    expr_info c = expression(follow);
    if (known(c.ty) and !is(c.ty, T::type_boolean)) semantic(start, error_no);
}

void parser::if_statement(const symset& list_follow) {
    // IF expr THEN stmts { ELSIF expr THEN stmts } [ ELSE stmts ] END IF
    const symset sync = FOLLOW_STATEMENT + STATEMENT_KEYWORDS + list_follow;
    const symset branch_end = FOLLOW_STMT_LIST_IF + list_follow;   // FOLLOW(statement_list) here
    accept();                           // IF
    condition(103, symset{S::then_sym} + sync);
    expect(S::then_sym, FIRST_STATEMENT, branch_end, __func__);    // THEN missing -> resume at the statement
    statement_list(branch_end);
    while (at(S::elsif_sym)) {
        accept();
        condition(103, symset{S::then_sym} + sync);
        expect(S::then_sym, FIRST_STATEMENT, branch_end, __func__);
        statement_list(branch_end);
    }
    if (at(S::else_sym)) {
        accept();
        statement_list(FOLLOW_STMT_LIST_END + list_follow);
    }
    if (expect(S::end_sym, symset{S::if_sym}, sync, __func__))
        end_closer(S::if_sym, sync, __func__);
}

void parser::loop_statement(const symset& list_follow) {
    // LOOP statement_list END LOOP   (also the body of WHILE and FOR)
    const symset sync = FOLLOW_STATEMENT + STATEMENT_KEYWORDS + list_follow;
    const symset body_end = FOLLOW_STMT_LIST_END + list_follow;
    expect(S::loop_sym, FIRST_STATEMENT, body_end, __func__);       // LOOP missing -> resume at the body
    loop_depth++;
    statement_list(body_end);
    loop_depth--;
    if (expect(S::end_sym, symset{S::loop_sym}, sync, __func__))
        end_closer(S::loop_sym, sync, __func__);
}

void parser::while_statement(const symset& list_follow) {
    // WHILE expr loop_statement
    const symset sync = FOLLOW_STATEMENT + STATEMENT_KEYWORDS + list_follow;
    accept();
    condition(103, symset{S::loop_sym} + sync);
    loop_statement(list_follow);
}

void parser::for_statement(const symset& list_follow) {
    // FOR ident IN [ REVERSE ] simple_expr .. simple_expr loop_statement
    const symset sync = FOLLOW_STATEMENT + STATEMENT_KEYWORDS + list_follow;
    accept();
    token* index = expect_ident(symset{S::in_sym, S::reverse_sym}, symset{S::loop_sym} + sync, __func__);
    expect(S::in_sym, symset{S::reverse_sym} + FIRST_EXPR, symset{S::loop_sym} + sync, __func__);
    if (at(S::reverse_sym)) accept();

    // The range bounds are evaluated in the ENCLOSING scope, before the index exists.
    token* lo_tok = cur();
    expr_info lo = simple_expr(symset{S::range_sym, S::loop_sym} + sync);
    if (known(lo.ty) and !is(lo.ty, T::type_integer)) semantic(lo_tok, 104);
    expect(S::range_sym, FIRST_EXPR, symset{S::loop_sym} + sync, __func__);
    token* hi_tok = cur();
    expr_info hi = simple_expr(symset{S::loop_sym} + sync);
    if (known(hi.ty) and !is(hi.ty, T::type_integer)) semantic(hi_tok, 104);

    // The loop index is implicitly declared (integer, FOR_IDENT kind, so it cannot be assigned)
    // in its own scope; it may hide an outer variable. The scope is opened and closed even if the
    // header was damaged, so scope levels stay balanced.
    table->enter_scope();
    if (index != nullptr)
        declare(new id_table_entry(index, lille_type(T::type_integer), lille_kind(lille_kind::for_ident), table->scope(), 0));
    loop_statement(list_follow);
    table->exit_scope();
}

void parser::exit_statement(const symset& sync) {
    // EXIT [ WHEN expr ]
    token* ex = cur();
    accept();
    if (loop_depth == 0) semantic(ex, 89);   // Exit statement is only valid inside a loop.
    if (at(S::when_sym)) { accept(); condition(103, sync); }
}

void parser::return_statement(const symset& sync) {
    // RETURN [ expr ]
    token* ret = cur();
    accept();
    if (current_sub == nullptr) semantic(ret, 88);   // RETURN only valid in a procedure or function.
    bool is_func = (current_sub != nullptr) and is(current_sub->type_of(), T::type_func);
    if (in(FIRST_EXPR)) {
        // Only a function returns a value, and it must match the declared return type.
        token* start = cur();
        expr_info v = expression(sync);
        if (current_sub != nullptr) {
            if (!is_func) semantic(start, 87);
            else if (known(current_sub->return_type()) and known(v.ty) and !compatible(current_sub->return_type(), v.ty))
                semantic(start, 87);
        }
    } else if (is_func) semantic(cur(), 87);      // A function's RETURN needs a value.
    saw_return = true;
}

/* ===========================================================================
 * Expressions -- each level returns the type it produced (type_unknown if it
 * could not be determined), and passes its operators down in the sync set so
 * that a missing operand stops at the next operator instead of skipping it.
 * ========================================================================= */
parser::expr_info parser::expression(const symset& follow) {
    // expr ::= simple_expr [ relop simple_expr | IN range ]
    token* start = cur();
    expr_info left = simple_expr(follow + RELOPS + S::in_sym);
    if (in(RELOPS)) {
        token* op = cur();
        bool ordering = !(at(S::equals_sym) or at(S::not_equals_sym));
        accept();
        expr_info right = simple_expr(follow);
        // Both sides must have the same type. = and <> work on any type;
        // < <= > >= need an ordered type (integer, real or string).
        if (known(left.ty) and known(right.ty)) {
            if (!compatible(left.ty, right.ty)) semantic(op, 114);
            else if (ordering and !(is_arith(left.ty) or is(left.ty, T::type_string))) semantic(op, 84);
        }
        return {lille_type(T::type_boolean), nullptr};
    } else if (at(S::in_sym)) {
        // Membership test: value and both range bounds must be integers.
        if (known(left.ty) and !is(left.ty, T::type_integer)) semantic(start, 104);
        accept();
        token* lo_tok = cur();
        expr_info lo = simple_expr(follow + S::range_sym);
        if (known(lo.ty) and !is(lo.ty, T::type_integer)) semantic(lo_tok, 104);
        expect(S::range_sym, FIRST_EXPR, follow, __func__);
        token* hi_tok = cur();
        expr_info hi = simple_expr(follow);
        if (known(hi.ty) and !is(hi.ty, T::type_integer)) semantic(hi_tok, 104);
        return {lille_type(T::type_boolean), nullptr};
    }
    return left;   // no operator: type (and variable) pass straight through
}

parser::expr_info parser::simple_expr(const symset& follow) {
    // simple_expr ::= expr2 { & expr2 }  -- string concatenation: both operands must be strings.
    expr_info left = expr2(follow + S::ampersand_sym);
    while (at(S::ampersand_sym)) {
        token* op = cur();
        accept();
        expr_info right = expr2(follow + S::ampersand_sym);
        if ((known(left.ty) and !is(left.ty, T::type_string)) or (known(right.ty) and !is(right.ty, T::type_string)))
            semantic(op, 115);
        left = {lille_type(T::type_string), nullptr};
    }
    return left;
}

parser::expr_info parser::expr2(const symset& follow) {
    // expr2 ::= term { ( + | - | OR ) term }
    expr_info left = term(follow + ADDOPS);
    while (in(ADDOPS)) {
        token* op = cur();
        bool logical = at(S::or_sym);
        accept();
        expr_info right = term(follow + ADDOPS);
        if (logical) {
            if ((known(left.ty) and !is(left.ty, T::type_boolean)) or (known(right.ty) and !is(right.ty, T::type_boolean)))
                semantic(op, 117);
            left = {lille_type(T::type_boolean), nullptr};
        } else if (known(left.ty) and known(right.ty)) {
            // + and - need two arithmetic operands of the SAME type (no int/real mixing).
            if (!is_arith(left.ty) or !is_arith(right.ty)) { semantic(op, 116); left = {lille_type(), nullptr}; }
            else if (!compatible(left.ty, right.ty)) { semantic(op, 114); left = {lille_type(), nullptr}; }
            else left = {left.ty, nullptr};
        } else left = {lille_type(), nullptr};     // an operand is unknown -> so is the result
    }
    return left;
}

parser::expr_info parser::term(const symset& follow) {
    // term ::= factor { ( * | / | AND ) factor }
    expr_info left = factor(follow + MULOPS);
    while (in(MULOPS)) {
        token* op = cur();
        bool logical = at(S::and_sym);
        accept();
        expr_info right = factor(follow + MULOPS);
        if (logical) {
            if ((known(left.ty) and !is(left.ty, T::type_boolean)) or (known(right.ty) and !is(right.ty, T::type_boolean)))
                semantic(op, 117);
            left = {lille_type(T::type_boolean), nullptr};
        } else if (known(left.ty) and known(right.ty)) {
            if (!is_arith(left.ty) or !is_arith(right.ty)) { semantic(op, 116); left = {lille_type(), nullptr}; }
            else if (!compatible(left.ty, right.ty)) { semantic(op, 114); left = {lille_type(), nullptr}; }
            else left = {left.ty, nullptr};   // integer / integer stays integer (integer division)
        } else left = {lille_type(), nullptr};
    }
    return left;
}

parser::expr_info parser::factor(const symset& follow) {
    // factor ::= primary [ ** primary ] | ( + | - ) primary
    if (at(S::plus_sym) or at(S::minus_sym)) {
        token* op = cur();
        accept();
        expr_info p = primary(follow);
        if (known(p.ty) and !is_arith(p.ty)) { semantic(op, 116); return {lille_type(), nullptr}; }  // unary sign needs a number
        return {p.ty, nullptr};
    }
    expr_info base = primary(follow + S::power_sym);
    if (at(S::power_sym)) {
        token* op = cur();
        accept();
        expr_info exp = primary(follow);
        if (!known(base.ty) or !known(exp.ty)) return {lille_type(), nullptr};
        if (!is_arith(base.ty) or !is_arith(exp.ty)) { semantic(op, 116); return {lille_type(), nullptr}; }
        if (!compatible(base.ty, exp.ty)) { semantic(op, 114); return {lille_type(), nullptr}; }
        return {base.ty, nullptr};
    }
    return base;
}

parser::expr_info parser::primary(const symset& follow) {
    // primary ::= NOT expr | ODD expr | ( simple_expr ) | ident [ ( args ) ] | literal
    // Scheme 2: if no primary starts here, skip to FIRST(primary) (resume) or to the
    // synchronisation set (operators, ';', THEN, ... -> give up and return an unknown type).
    if (!test_and_skip(FIRST_PRIMARY, follow, 135, __func__)) return {lille_type(), nullptr};

    if (at(S::not_sym) or at(S::odd_sym)) {
        // Their operand is an <expr> according to the supplied grammar.
        token* op = cur();
        bool is_not = at(S::not_sym);
        accept();
        expr_info e = expression(follow);
        if (known(e.ty)) {
            if (is_not and !is(e.ty, T::type_boolean)) semantic(op, 117);
            if (!is_not and !is(e.ty, T::type_integer)) semantic(op, 119);
        }
        return {lille_type(T::type_boolean), nullptr};
    }
    if (in(FIRST_LITERAL) or at(S::eof_sym)) {
        // Literal: its type is determined by the token itself.
        S k = look();
        accept();
        T t = (k == S::integer) ? T::type_integer : (k == S::real_num) ? T::type_real
            : (k == S::strng) ? T::type_string : T::type_boolean;   // TRUE, FALSE, EOF
        return {lille_type(t), nullptr};
    }
    if (at(S::identifier)) {
        token* id = cur();
        accept();
        id_table_entry* e = lookup(id);
        if (at(S::left_paren_sym)) {
            // NAME(args) in an expression must be a function call.
            if (e != nullptr and known(e->type_of()) and !is(e->type_of(), T::type_func)) semantic(id, 121);
            bool func = (e != nullptr and is(e->type_of(), T::type_func));
            args(func ? e : nullptr, follow);
            return {func ? e->return_type() : lille_type(), nullptr};
        }
        if (e == nullptr) return {lille_type(), nullptr};        // undeclared: already reported
        if (is(e->type_of(), T::type_func)) {
            check_call(e, id);                                  // parameterless function call
            return {e->return_type(), nullptr};
        }
        // Procedures and the program name have no value.
        if (is(e->type_of(), T::type_proc) or is(e->type_of(), T::type_prog)) {
            semantic(id, 91);
            return {lille_type(), nullptr};
        }
        return {e->type_of(), e};   // a plain variable / constant / parameter / FOR index
    }
    // ( simple_expr )
    accept();
    expr_info inner = simple_expr(follow + S::right_paren_sym);
    expect(S::right_paren_sym, symset{}, follow, __func__);
    return {inner.ty, nullptr};  // parenthesised: a value, no longer a variable
}
