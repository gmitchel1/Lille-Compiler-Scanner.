/*
 * Gracie Mitchell | CSC-4510 | Semantic Analysis Phase
 * id_table_entry.h -- one identifier record stored in the symbol table.
 *
 * Every identifier the compiler sees in a declaration (program name, variable,
 * constant, parameter, procedure, function, FOR-loop index, predefined function)
 * becomes one id_table_entry. The entry records everything later phases need:
 * name, type, kind, scope level, source line/position, offset, constant value,
 * and -- for procedures/functions -- the formal parameter list and return type.
 */

#ifndef ID_TABLE_ENTRY_H_
#define ID_TABLE_ENTRY_H_

#include <string>

#include "token.h"
#include "lille_type.h"
#include "lille_kind.h"

using namespace std;

class id_table_entry {
private:
	token* id_entry;        // Token that declared the identifier (name, line, position). NULL for predefined names.
	string name;            // Upper-case identifier name (the scanner upper-cases identifiers, so Lille is case-insensitive).
	int line;               // Source line of the declaration (0 for predefined identifiers).
	int pos;                // Position on the line of the declaration (0 for predefined identifiers).
	int lev;                // Static scope level where the identifier was declared.
	int offset;             // Storage offset. Kept for the code-generation phase; not computed meaningfully yet.
	bool trace;             // Set by pragma TRACE / UNTRACE.
	lille_kind kind;        // variable, constant, value_param, ref_param, for_ident, unknown.
	lille_type typ;         // integer, real, string, boolean, proc, func, prog.

	// Constant / initial values (only one is meaningful, depending on typ).
	bool has_value;         // True when a constant (or initialised variable) has a literal value.
	int i_val;
	float r_val;
	string s_val;
	bool b_val;

	// Procedure / function information.
	id_table_entry* p_list; // Head of the formal parameter list (linked through next_param).
	id_table_entry* next_param; // When this entry is a formal parameter: the next parameter of the same subprogram.
	int num_params;         // Number of formal parameters.
	lille_type r_ty;        // Return type (functions only).

public:
	id_table_entry();
	id_table_entry(token* tok, lille_type typ, lille_kind kind, int level, int offset);
	id_table_entry(string predefined_name, lille_type typ, lille_kind kind, int level);   // predefined identifiers

	// Basic attributes.
	string name_of();
	token* token_of();
	int line_of();
	int pos_of();
	int level_of();
	int offset_of();
	lille_type type_of();
	lille_kind kind_of();
	bool trace_on();
	void set_trace(bool t);
	void set_offset(int o);

	// Constant values.
	bool has_constant_value();
	void set_int_value(int v);
	void set_real_value(float v);
	void set_string_value(string v);
	void set_bool_value(bool v);
	int int_value();
	float real_value();
	string string_value();
	bool bool_value();
	string value_to_string();       // Printable representation of the stored constant value.

	// Subprogram (procedure / function) information.
	bool is_subprogram();           // True for procedures and functions.
	void add_param(id_table_entry* param);  // Append a formal parameter to the end of p_list.
	id_table_entry* first_param();
	id_table_entry* next_param_of();
	int number_of_params();
	void set_return_type(lille_type t);
	lille_type return_type();

	// A variable or REF parameter may appear on the left of := or in READ / as a REF actual.
	bool is_assignable();

	string kind_to_string();        // Kind as printed in the symbol table (PROCEDURE / FUNCTION / PROGRAM for those types).
	string to_string();             // One formatted line for the symbol-table dump.
};

#endif /* ID_TABLE_ENTRY_H_ */
