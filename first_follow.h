/*
 * Gracie Mitchell | CSC-4510 | Error Recovery / Completed Compiler Phase
 *
 * first_follow.h -- the FIRST and FOLLOW sets of the Lille grammar, used by the parser's
 * Scheme 2 error recovery (see test_and_skip() and expect() in parser.cpp).
 *
 * A symset is a set of token kinds (one bit per symbol::symbol_type). Sets can be joined with
 * "+" so that a parser function can build its synchronisation set as
 *        FOLLOW(this construct)  +  the synchronisation set it was given by its caller.
 *
 * Grammar (from "The Syntax of lille", CSC-4510):
 *   program        ::= PROGRAM ident IS block ;
 *   block          ::= { declaration } BEGIN statement_list END [ ident ]
 *   declaration    ::= ident_list : [ CONSTANT ] type [ := literal ] ;
 *                    | PROCEDURE ident [ ( param_list ) ] IS block ;
 *                    | FUNCTION  ident [ ( param_list ) ] RETURN type IS block ;
 *   param_list     ::= param { ; param }
 *   param          ::= ident_list : ( VALUE | REF ) type
 *   type           ::= INTEGER | REAL | STRING | BOOLEAN
 *   statement_list ::= statement ; { statement ; }
 *   statement      ::= ident [ ( expr {, expr} ) ] | ident := expr | NULL
 *                    | EXIT [ WHEN expr ] | RETURN [ expr ]
 *                    | READ [(] ident {, ident} [)] | WRITE [(] expr {, expr} [)]
 *                    | WRITELN [ [(] expr {, expr} [)] ]
 *                    | IF expr THEN statement_list { ELSIF expr THEN statement_list }
 *                          [ ELSE statement_list ] END IF
 *                    | WHILE expr loop_statement
 *                    | FOR ident IN [ REVERSE ] range loop_statement
 *                    | loop_statement
 *   loop_statement ::= LOOP statement_list END LOOP
 *   range          ::= simple_expr .. simple_expr
 *   expr           ::= simple_expr [ relop simple_expr | IN range ]
 *   simple_expr    ::= expr2 { & expr2 }
 *   expr2          ::= term { ( + | - | OR ) term }
 *   term           ::= factor { ( * | / | AND ) factor }
 *   factor         ::= primary [ ** primary ] | ( + | - ) primary
 *   primary        ::= NOT expr | ODD expr | ( simple_expr ) | ident [ ( expr {, expr} ) ]
 *                    | number | string | TRUE | FALSE | EOF
 */
#ifndef FIRST_FOLLOW_H_
#define FIRST_FOLLOW_H_

#include <bitset>
#include <initializer_list>

#include "symbol.h"

class symset {
public:
	using S = symbol::symbol_type;

	symset() {}
	symset(std::initializer_list<S> syms) { for (S s : syms) bits.set(s); }

	bool contains(S s) const { return bits.test(s); }

	// Set union: (A + B) contains every symbol of A and of B.
	symset operator+(const symset& other) const { symset r(*this); r.bits |= other.bits; return r; }
	symset operator+(S s) const { symset r(*this); r.bits.set(s); return r; }

private:
	std::bitset<symbol::invalid_sym + 1> bits;
};

namespace lille_sets {
	using S = symbol::symbol_type;

	// ------------------------------------------------------------------ FIRST sets
	// FIRST(type)
	inline const symset FIRST_TYPE { S::integer_sym, S::real_sym, S::string_sym, S::boolean_sym };

	// FIRST(declaration) -- a variable/constant declaration starts with its identifier list.
	inline const symset FIRST_DECL { S::identifier, S::procedure_sym, S::function_sym };

	// FIRST(block) = FIRST(declaration) + { BEGIN }   (the declaration list may be empty)
	inline const symset FIRST_BLOCK = FIRST_DECL + S::begin_sym;

	// FIRST(statement) without IDENT. These reserved words can only start a statement, so they are
	// safe places to stop skipping anywhere inside a statement. IDENT is deliberately left out of the
	// synchronisation sets passed into statements and expressions: identifiers also occur inside
	// expressions, and stopping on every identifier would produce cascades of errors.
	inline const symset STATEMENT_KEYWORDS { S::null_sym, S::exit_sym, S::return_sym, S::read_sym,
	                                         S::write_sym, S::writeln_sym, S::if_sym, S::while_sym,
	                                         S::for_sym, S::loop_sym };

	// FIRST(statement) = FIRST(statement_list)
	inline const symset FIRST_STATEMENT = STATEMENT_KEYWORDS + S::identifier;

	// FIRST(primary)
	inline const symset FIRST_PRIMARY { S::identifier, S::integer, S::real_num, S::strng, S::true_sym,
	                                    S::false_sym, S::eof_sym, S::left_paren_sym, S::not_sym, S::odd_sym };

	// FIRST(expr) = FIRST(simple_expr) = FIRST(expr2) = FIRST(term) = FIRST(factor)
	inline const symset FIRST_EXPR = FIRST_PRIMARY + S::plus_sym + S::minus_sym;

	// Literals allowed as the initial value of a declaration.
	inline const symset FIRST_LITERAL { S::integer, S::real_num, S::strng, S::true_sym, S::false_sym };

	// ------------------------------------------------------------------ operator sets
	inline const symset RELOPS     { S::equals_sym, S::not_equals_sym, S::less_than_sym,
	                                 S::less_or_equal_sym, S::greater_than_sym, S::greater_or_equal_sym };
	inline const symset ADDOPS     { S::plus_sym, S::minus_sym, S::or_sym };
	inline const symset MULOPS     { S::asterisk_sym, S::slash_sym, S::and_sym };

	// ------------------------------------------------------------------ FOLLOW sets
	// FOLLOW(program) -- nothing may follow the final ';' except end of file.
	inline const symset FOLLOW_PROGRAM { S::end_of_program };

	// FOLLOW(block) = { ; }   (both "PROGRAM id IS block ;" and "... IS block ;")
	inline const symset FOLLOW_BLOCK { S::semicolon_sym };

	// FOLLOW(declaration) = FIRST(declaration) + { BEGIN }
	inline const symset FOLLOW_DECL = FIRST_DECL + S::begin_sym;

	// FOLLOW(param_list) = { ) }
	inline const symset FOLLOW_PARAMS { S::right_paren_sym };

	// FOLLOW(statement) = { ; }
	inline const symset FOLLOW_STATEMENT { S::semicolon_sym };

	// FOLLOW(statement_list) depends on the enclosing construct:
	//   in a block or LOOP ... END LOOP:   { END }
	//   in IF/ELSIF ... THEN:              { ELSIF, ELSE, END }
	//   after ELSE:                        { END }
	inline const symset FOLLOW_STMT_LIST_END { S::end_sym };
	inline const symset FOLLOW_STMT_LIST_IF  { S::elsif_sym, S::else_sym, S::end_sym };

	// FOLLOW(expr) -- every symbol that can come after a complete expression in some statement.
	inline const symset FOLLOW_EXPR { S::semicolon_sym, S::then_sym, S::loop_sym, S::comma_sym,
	                                  S::right_paren_sym };

	// FOLLOW(simple_expr) = FOLLOW(expr) + relational operators + { IN, .. }
	inline const symset FOLLOW_SIMPLE_EXPR = FOLLOW_EXPR + RELOPS + S::in_sym + S::range_sym;
}

#endif /* FIRST_FOLLOW_H_ */
