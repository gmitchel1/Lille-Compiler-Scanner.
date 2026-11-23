/*
 * Gracie Mitchell | CSC-4510 | Lille Parser Phase + Semantic Analysis Phase
 * Hand-written LL(1) parser. Each function implements a grammar nonterminal;
 * decisions depend on FIRST sets, and nullable sequences stop at FOLLOW tokens.
 *
 * Semantic analysis is done in the same pass (syntax-directed translation):
 *   - declarations insert id_table_entry records into the current scope's BST;
 *   - every use of a name is looked up from the innermost scope outward;
 *   - expression functions return the expression's type so operators,
 *     assignments, conditions, calls and RETURN values can be type checked.
 * Like the syntax phase, analysis stops at the first error (the assignment only
 * requires the first semantic error), which avoids cascades of follow-on errors.
 *
 * Error numbers come from error_handler.cpp (the Lille error list):
 *   75 end name /= program name     81 undeclared         82 duplicate in scope
 *   84 int/real/string expected     85 not assignable     86 int/real var expected (READ)
 *   87 bad RETURN value             88 RETURN outside sub  89 EXIT outside loop
 *   90 not a procedure              91 illegal identifier  93 := type mismatch
 *   97 wrong # of params            98 param type mismatch 99 param kind mismatch (REF)
 *  100 too many actual params      103 boolean condition  104 integer range
 *  107 end name /= block name      109 function w/o RETURN 110 constant needs value
 *  111 literal /= declared type    114 operand types differ 115 & needs strings
 *  116 arithmetic operand needed   117 boolean operand    119 integer operand (ODD)
 *  121 function call expected      123 functions take VALUE params only
 */
#include "parser.h"
#include <stdexcept>
using S = symbol::symbol_type;
using T = lille_type::lille_ty;
namespace { struct parse_stop {}; }

/* ---------------------------------------------------------------------------
 * Token helpers
 * ------------------------------------------------------------------------- */
S parser::look() const { return lex->this_token()->get_sym(); }
bool parser::at(S s) const { return lex->have(s); }
bool parser::in(std::initializer_list<S> c) const { for (S s : c) if(at(s)) return true; return false; }
token* parser::cur() const { return lex->this_token(); }
void parser::syntax(const std::string& expected) {
    // Error 133 is reserved for a syntax mismatch. The token carries line/column.
    (void)expected;
    errors->flag(lex->this_token(),133);
    failed = true;
    throw parse_stop{}; // Stop at the first syntax error; avoids misleading cascades.
}
void parser::semantic(token* where, int error_no) {
    // Report a static-semantic error at the offending token (line, position)
    // and stop, exactly as syntax() does for grammatical errors.
    errors->flag(where, error_no);
    failed = true;
    throw parse_stop{};
}
void parser::take(S s) {
    if (!at(s)) syntax("expected token");
    lex->must_be(s); // Required terminal: consumes token and fetches lookahead.
}

/* ---------------------------------------------------------------------------
 * Semantic helpers
 * ------------------------------------------------------------------------- */
bool parser::is(lille_type t, T want) { return t.is_type(want); }
bool parser::is_arith(lille_type t) { return is(t, T::type_integer) or is(t, T::type_real); }
bool parser::compatible(lille_type a, lille_type b) {
    // Lille has no implicit conversions (that is what INT2REAL etc. are for),
    // so two types are compatible only if they are identical.
    return a.is_type(b);
}
id_table_entry* parser::lookup(token* id) {
    // Scoped lookup: innermost BST first, then each enclosing level.
    id_table_entry* e = table->lookup(id);
    if (e == nullptr) semantic(id, 81);             // Identifier not previously declared.
    return e;
}
void parser::declare(id_table_entry* e) {
    // add_table_entry() reports error 82 for a duplicate in the same scope.
    if(!table->add_table_entry(e)) { failed = true; throw parse_stop{}; }
}

/* ---------------------------------------------------------------------------
 * Declarations
 * ------------------------------------------------------------------------- */
token* parser::name() { token* t = cur(); take(S::identifier); return t; }
lille_type parser::type() {
    lille_type t;
    if(at(S::integer_sym)) t = lille_type(T::type_integer);
    else if(at(S::real_sym)) t = lille_type(T::type_real);
    else if(at(S::string_sym)) t = lille_type(T::type_string);
    else if(at(S::boolean_sym)) t = lille_type(T::type_boolean);
    else syntax("type");
    take(look());
    return t;
}
std::vector<token*> parser::identifiers() {
    std::vector<token*> ids{name()};
    while(at(S::comma_sym)) { take(S::comma_sym); ids.push_back(name()); }
    return ids;
}
void parser::declaration() {
    // FIRST(variable declaration) = IDENTIFIER; CONST is an optional qualifier.
    std::vector<token*> ids = identifiers(); take(S::colon_sym);
    bool is_const = false;
    if(at(S::constant_sym)) { take(S::constant_sym); is_const = true; }
    lille_type ty = type();
    // Grammar permits literal initialization (not an arbitrary expression).
    token* lit = nullptr;
    if(at(S::becomes_sym)) {
        take(S::becomes_sym);
        lit = cur();
        if(in({S::integer,S::real_num,S::strng,S::true_sym,S::false_sym})) take(look());
        else syntax("numeric, string or boolean literal after :=");
    }
    // A CONSTANT must be given a value, and the literal must match the declared type.
    if(is_const and lit == nullptr) semantic(cur(), 110);
    if(lit != nullptr) {
        S k = lit->get_sym();
        T lit_ty = (k == S::integer) ? T::type_integer : (k == S::real_num) ? T::type_real
                 : (k == S::strng) ? T::type_string : T::type_boolean;
        if(!is(ty, lit_ty)) semantic(lit, 111);     // Constant expression does not match type declaration.
    }
    take(S::semicolon_sym);
    // Every name in the list gets its own entry in the CURRENT scope's BST.
    for(token* id : ids) {
        id_table_entry* e = new id_table_entry(id, ty,
            lille_kind(is_const ? lille_kind::constant : lille_kind::variable), table->scope(), 0);
        if(lit != nullptr) {
            switch(lit->get_sym()) {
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
void parser::parameters(id_table_entry* sub, bool function) {
    // When parentheses are present, <param_list> requires at least one param.
    // Its FIRST set starts with IDENTIFIER, never RIGHT_PAREN.
    if(!at(S::identifier)) syntax("nonempty parameter list");
    for(;;) {
        std::vector<token*> ids = identifiers(); take(S::colon_sym);
        lille_kind mode;
        token* mode_tok = cur();
        if(at(S::value_sym)) mode = lille_kind(lille_kind::value_param);
        else if(at(S::ref_sym)) mode = lille_kind(lille_kind::ref_param);
        else syntax("parameter mode VALUE or REF");
        take(look());
        if(function and mode.is_kind(lille_kind::ref_param)) semantic(mode_tok, 123);  // Functions: VALUE params only.
        lille_type ty = type();
        // Each formal goes into the subprogram's own scope AND onto the
        // subprogram's parameter list (used later to check calls).
        for(token* id : ids) {
            id_table_entry* p = new id_table_entry(id, ty, mode, table->scope(), 0);
            declare(p);
            sub->add_param(p);
        }
        if(!at(S::semicolon_sym)) break;
        take(S::semicolon_sym);
    }
}
void parser::subprogram() {
    const bool function = at(S::function_sym);
    take(look());
    token* id = name();
    id_table_entry* sub = new id_table_entry(id, lille_type(function ? T::type_func : T::type_proc),
                                             lille_kind(lille_kind::unknown), table->scope(), 0);
    declare(sub);          // the NAME belongs to the enclosing scope (so callers can see it) ...
    table->enter_scope();  // ... while parameters and locals get a brand-new BST.
    if(at(S::left_paren_sym)) { take(S::left_paren_sym); parameters(sub, function); take(S::right_paren_sym); }
    if(function) { take(S::return_sym); sub->set_return_type(type()); }
    take(S::is_sym);

    // Save the enclosing context; nested subprograms have their own RETURN/EXIT context.
    id_table_entry* outer_sub = current_sub;
    bool outer_return = saw_return;
    int outer_loops = loop_depth;
    current_sub = sub; saw_return = false; loop_depth = 0;

    block();
    token* end_tok = cur();
    take(S::end_sym);
    if(function and !saw_return) semantic(end_tok, 109);   // Functions must have at least 1 return statement.
    if(at(S::identifier)) {                                 // optional repeated subprogram name
        token* end_name = name();
        if(end_name->get_identifier_value() != id->get_identifier_value()) semantic(end_name, 107);
    }
    take(S::semicolon_sym);
    table->exit_scope();   // prints the whole table, then discards this subprogram's BST

    current_sub = outer_sub; saw_return = outer_return; loop_depth = outer_loops;
}
void parser::block() {
    // FIRST(declaration) = IDENTIFIER | PROCEDURE | FUNCTION.
    // FOLLOW(declarations) = BEGIN, so BEGIN selects the epsilon production.
    while(in({S::identifier,S::procedure_sym,S::function_sym})) {
        if(at(S::identifier)) declaration(); else subprogram();
    }
    take(S::begin_sym);
    statements({S::end_sym});
}

/* ---------------------------------------------------------------------------
 * Statements
 * ------------------------------------------------------------------------- */
void parser::statements(std::initializer_list<S> follow) {
    // FIRST(statement_list) = FIRST(statement), so the first statement is required.
    // FOLLOW(statement_list) contains END, ELSIF, and ELSE depending on context.
    if(!starts_statement()) syntax("at least one statement");
    do { statement(); } while(starts_statement());
    if(!in(follow)) syntax("statement or block terminator");
}
bool parser::starts_statement() const {
    return in({S::identifier,S::null_sym,S::read_sym,S::write_sym,S::writeln_sym,
               S::if_sym,S::while_sym,S::for_sym,S::loop_sym,S::exit_sym,S::return_sym});
}
void parser::check_call(id_table_entry* sub, token* id) {
    // Parameterless use of a subprogram name: it must not expect parameters.
    if(sub->number_of_params() != 0) semantic(id, 97);
}
void parser::args(id_table_entry* sub, token* id) {
    // Walk the actual parameters and the formal parameter list in step:
    // count, type and mode must all agree.
    take(S::left_paren_sym);
    id_table_entry* formal = sub->first_param();
    for(;;) {
        token* start = cur();
        expr_info actual = expression();
        if(formal == nullptr) semantic(start, 100);                       // Too many actual parameters.
        if(formal->kind_of().is_kind(lille_kind::ref_param)) {
            // A REF formal is an alias, so the actual must be a variable or REF
            // parameter -- not a literal, expression, constant or VALUE param.
            if(actual.var == nullptr or !actual.var->is_assignable()) semantic(start, 99);
        }
        if(!compatible(formal->type_of(), actual.ty)) semantic(start, 98); // Parameter types do not match.
        formal = formal->next_param_of();
        if(!at(S::comma_sym)) break;
        take(S::comma_sym);
    }
    token* close = cur();
    take(S::right_paren_sym);
    if(formal != nullptr) semantic(close, 97);                            // Too few actual parameters.
    (void)id;
}
void parser::output() {
    const S kind=look(); take(kind);
    // Parentheses around output expressions are optional; WRITELN can be empty.
    // Each item written must be an integer, real or string expression.
    bool paren = at(S::left_paren_sym);
    if(paren) take(S::left_paren_sym);
    if(starts_expr()) {
        for(;;) {
            token* start = cur();
            expr_info e = expression();
            if(!(is_arith(e.ty) or is(e.ty, T::type_string))) semantic(start, 84);
            if(!at(S::comma_sym)) break;
            take(S::comma_sym);
        }
    } else if(kind==S::write_sym) syntax("expression for WRITE");
    if(paren) take(S::right_paren_sym);
    take(S::semicolon_sym);
}
void parser::read_statement() {
    // READ targets must be declared, assignable (variable or REF parameter),
    // and of a readable type (integer, real or string).
    take(S::read_sym);
    bool paren=at(S::left_paren_sym);
    if(paren) take(S::left_paren_sym);
    for(token* id : identifiers()) {
        id_table_entry* e = lookup(id);
        if(!e->is_assignable()) semantic(id, 85);
        if(!(is_arith(e->type_of()) or is(e->type_of(), T::type_string))) semantic(id, 86);
    }
    if(paren) take(S::right_paren_sym);
    take(S::semicolon_sym);
}
void parser::condition(int error_no) {
    // IF / ELSIF / WHILE / EXIT WHEN conditions must be boolean.
    token* start = cur();
    expr_info c = expression();
    if(!is(c.ty, T::type_boolean)) semantic(start, error_no);
}
void parser::statement() {
    if(at(S::identifier)) {
        token* id = name();
        id_table_entry* e = lookup(id);
        if(at(S::becomes_sym)) {
            // Assignment: LHS must be assignable and RHS must have the same type.
            take(S::becomes_sym);
            if(!e->is_assignable()) semantic(id, 85);
            token* start = cur();
            expr_info rhs = expression();
            if(!compatible(e->type_of(), rhs.ty)) semantic(start, 93);
        } else {
            // Procedure call (with or without an argument list).
            if(!is(e->type_of(), T::type_proc)) semantic(id, 90);
            if(at(S::left_paren_sym)) args(e, id);
            else check_call(e, id);
        }
        take(S::semicolon_sym);
    } else if(at(S::null_sym)) { take(S::null_sym); take(S::semicolon_sym); }
    else if(in({S::write_sym,S::writeln_sym})) output();
    else if(at(S::read_sym)) read_statement();
    else if(at(S::if_sym)) {
        take(S::if_sym); condition(103); take(S::then_sym);
        statements({S::elsif_sym,S::else_sym,S::end_sym});
        while(at(S::elsif_sym)) { take(S::elsif_sym); condition(103); take(S::then_sym); statements({S::elsif_sym,S::else_sym,S::end_sym}); }
        if(at(S::else_sym)) { take(S::else_sym); statements({S::end_sym}); }
        take(S::end_sym); take(S::if_sym); take(S::semicolon_sym);
    } else if(at(S::while_sym)) {
        take(S::while_sym); condition(103); take(S::loop_sym);
        loop_depth++;
        statements({S::end_sym}); take(S::end_sym); take(S::loop_sym); take(S::semicolon_sym);
        loop_depth--;
    } else if(at(S::for_sym)) {
        take(S::for_sym); token* index = name(); take(S::in_sym);
        if(at(S::reverse_sym)) take(S::reverse_sym);
        // The range bounds are evaluated in the ENCLOSING scope, before the index exists.
        token* lo_tok = cur();
        expr_info lo = simple();
        if(!is(lo.ty, T::type_integer)) semantic(lo_tok, 104);
        take(S::range_sym);
        token* hi_tok = cur();
        expr_info hi = simple();
        if(!is(hi.ty, T::type_integer)) semantic(hi_tok, 104);
        take(S::loop_sym);
        // The loop index is implicitly declared (integer, FOR_IDENT kind, so it
        // cannot be assigned) in its own scope; it may hide an outer variable.
        table->enter_scope();
        declare(new id_table_entry(index, lille_type(T::type_integer), lille_kind(lille_kind::for_ident), table->scope(), 0));
        loop_depth++;
        statements({S::end_sym}); take(S::end_sym); take(S::loop_sym); take(S::semicolon_sym);
        loop_depth--;
        table->exit_scope();
    } else if(at(S::loop_sym)) {
        take(S::loop_sym);
        loop_depth++;
        statements({S::end_sym}); take(S::end_sym); take(S::loop_sym); take(S::semicolon_sym);
        loop_depth--;
    } else if(at(S::exit_sym)) {
        token* ex = cur();
        take(S::exit_sym);
        if(loop_depth == 0) semantic(ex, 89);   // Exit statement is only valid inside a loop.
        if(at(S::when_sym)) { take(S::when_sym); condition(103); }
        take(S::semicolon_sym);
    } else if(at(S::return_sym)) {
        token* ret = cur();
        take(S::return_sym);
        if(current_sub == nullptr) semantic(ret, 88);  // RETURN only valid in a procedure or function.
        bool is_func = is(current_sub->type_of(), T::type_func);
        if(starts_expr()) {
            // Only a function returns a value, and it must match the declared return type.
            token* start = cur();
            expr_info v = expression();
            if(!is_func or !compatible(current_sub->return_type(), v.ty)) semantic(start, 87);
        } else if(is_func) semantic(cur(), 87);         // A function's RETURN needs a value.
        saw_return = true;
        take(S::semicolon_sym);
    } else syntax("statement");
}

/* ---------------------------------------------------------------------------
 * Expressions -- each level returns the type it produced.
 * ------------------------------------------------------------------------- */
bool parser::starts_expr() const {
    return in({S::identifier,S::integer,S::real_num,S::strng,S::true_sym,S::false_sym,
               S::left_paren_sym,S::plus_sym,S::minus_sym,S::not_sym,S::odd_sym,S::eof_sym});
}
parser::expr_info parser::expression() {
    // <expr> ::= <simple_expr> [<relop> <simple_expr>] | <simple_expr> in <range>
    token* start = cur();
    expr_info left = simple();
    if(in({S::equals_sym,S::not_equals_sym,S::less_than_sym,S::less_or_equal_sym,
           S::greater_than_sym,S::greater_or_equal_sym})) {
        token* op = cur();
        bool ordering = !in({S::equals_sym,S::not_equals_sym});
        take(look());
        expr_info right = simple();
        // Both sides must have the same type. = and <> work on any type;
        // < <= > >= need an ordered type (integer, real or string).
        if(!compatible(left.ty, right.ty)) semantic(op, 114);
        if(ordering and !(is_arith(left.ty) or is(left.ty, T::type_string))) semantic(op, 84);
        return {lille_type(T::type_boolean), nullptr};
    } else if(at(S::in_sym)) {
        // Membership test: value and both range bounds must be integers.
        if(!is(left.ty, T::type_integer)) semantic(start, 104);
        take(S::in_sym);
        token* lo_tok = cur();
        expr_info lo = simple();
        if(!is(lo.ty, T::type_integer)) semantic(lo_tok, 104);
        take(S::range_sym);
        token* hi_tok = cur();
        expr_info hi = simple();
        if(!is(hi.ty, T::type_integer)) semantic(hi_tok, 104);
        return {lille_type(T::type_boolean), nullptr};
    }
    return left;   // no operator: type (and variable) pass straight through
}
parser::expr_info parser::simple() {
    // & joins <expr2> operands; additive and OR operators bind more tightly.
    // String concatenation: both operands must be strings.
    expr_info left = term();
    while(at(S::ampersand_sym)) {
        token* op = cur();
        take(S::ampersand_sym);
        expr_info right = term();
        if(!is(left.ty, T::type_string) or !is(right.ty, T::type_string)) semantic(op, 115);
        left = {lille_type(T::type_string), nullptr};
    }
    return left;
}
parser::expr_info parser::term() {
    // <expr2> ::= <term> {(+|-|or) <term>}*
    expr_info left = unary();
    while(in({S::plus_sym,S::minus_sym,S::or_sym})) {
        token* op = cur();
        bool logical = at(S::or_sym);
        take(look());
        expr_info right = unary();
        if(logical) {
            if(!is(left.ty, T::type_boolean) or !is(right.ty, T::type_boolean)) semantic(op, 117);
            left = {lille_type(T::type_boolean), nullptr};
        } else {
            // + and - need two arithmetic operands of the SAME type (no int/real mixing).
            if(!is_arith(left.ty) or !is_arith(right.ty)) semantic(op, 116);
            if(!compatible(left.ty, right.ty)) semantic(op, 114);
            left = {left.ty, nullptr};
        }
    }
    return left;
}
parser::expr_info parser::unary() {
    // <term> ::= <factor> {(*|/|and) <factor>}*
    expr_info left = power();
    while(in({S::asterisk_sym,S::slash_sym,S::and_sym})) {
        token* op = cur();
        bool logical = at(S::and_sym);
        take(look());
        expr_info right = power();
        if(logical) {
            if(!is(left.ty, T::type_boolean) or !is(right.ty, T::type_boolean)) semantic(op, 117);
            left = {lille_type(T::type_boolean), nullptr};
        } else {
            if(!is_arith(left.ty) or !is_arith(right.ty)) semantic(op, 116);
            if(!compatible(left.ty, right.ty)) semantic(op, 114);
            left = {left.ty, nullptr};   // integer / integer stays integer (integer division)
        }
    }
    return left;
}
parser::expr_info parser::power() {
    // FIRST(factor) includes +, -, and FIRST(primary).
    if(in({S::plus_sym,S::minus_sym})) {
        token* op = cur();
        take(look());
        expr_info p = primary();
        if(!is_arith(p.ty)) semantic(op, 116);          // unary sign needs a number
        return {p.ty, nullptr};
    }
    expr_info base = primary();
    if(at(S::power_sym)) {
        token* op = cur();
        take(S::power_sym);
        expr_info exp = primary();
        if(!is_arith(base.ty) or !is_arith(exp.ty)) semantic(op, 116);
        if(!compatible(base.ty, exp.ty)) semantic(op, 114);
        return {base.ty, nullptr};
    }
    return base;
}
parser::expr_info parser::primary() {
    if(at(S::not_sym)) {
        // Their operand is an <expr> according to the supplied grammar.
        token* op = cur(); take(S::not_sym);
        expr_info e = expression();
        if(!is(e.ty, T::type_boolean)) semantic(op, 117);
        return {lille_type(T::type_boolean), nullptr};
    } else if(at(S::odd_sym)) {
        token* op = cur(); take(S::odd_sym);
        expr_info e = expression();
        if(!is(e.ty, T::type_integer)) semantic(op, 119);
        return {lille_type(T::type_boolean), nullptr};
    } else if(in({S::integer,S::real_num,S::strng,S::true_sym,S::false_sym,S::eof_sym})) {
        // Literal: its type is determined by the token itself.
        S k = look(); take(k);
        T t = (k == S::integer) ? T::type_integer : (k == S::real_num) ? T::type_real
            : (k == S::strng) ? T::type_string : T::type_boolean;   // TRUE, FALSE, EOF
        return {lille_type(t), nullptr};
    } else if(at(S::identifier)) {
        token* id = name();
        id_table_entry* e = lookup(id);
        if(at(S::left_paren_sym)) {
            // NAME(args) in an expression must be a function call.
            if(!is(e->type_of(), T::type_func)) semantic(id, 121);
            args(e, id);
            return {e->return_type(), nullptr};
        }
        if(is(e->type_of(), T::type_func)) {
            // Parameterless function call.
            check_call(e, id);
            return {e->return_type(), nullptr};
        }
        // Procedures and the program name have no value.
        if(is(e->type_of(), T::type_proc) or is(e->type_of(), T::type_prog)) semantic(id, 91);
        return {e->type_of(), e};   // a plain variable / constant / parameter / FOR index
    } else if(at(S::left_paren_sym)) {
        take(S::left_paren_sym);
        expr_info inner = simple();
        take(S::right_paren_sym);
        return {inner.ty, nullptr};  // parenthesised: a value, no longer a variable
    } else syntax("primary expression");
    return {lille_type(), nullptr};  // unreachable: syntax() throws
}

/* ---------------------------------------------------------------------------
 * Program
 * ------------------------------------------------------------------------- */
void parser::parse() {
    lex->get_token(); // Prime LL(1) lookahead.
    try {
        take(S::program_sym); token* prog = name();
        // The program name is recorded at level 0 beside the predefined functions.
        declare(new id_table_entry(prog, lille_type(T::type_prog), lille_kind(lille_kind::unknown), table->scope(), 0));
        take(S::is_sym);
        table->enter_scope();   // global declarations live at level 1
        block(); take(S::end_sym);
        if(at(S::identifier)) {           // optional final program name must match
            token* end_name = name();
            if(end_name->get_identifier_value() != prog->get_identifier_value()) semantic(end_name, 75);
        }
        take(S::semicolon_sym);
        take(S::end_of_program); // Disallows trailing tokens after final semicolon.
        table->exit_scope();     // final dump: levels 0 and 1
    } catch(const parse_stop&) { /* one informative error already recorded */ }
}
