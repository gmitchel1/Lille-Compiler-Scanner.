/*
 * Gracie Mitchell | CSC-4510 | Semantic Analysis Phase
 * id_table_entry.cpp -- implementation of a single symbol-table record.
 *
 * Most functions are simple accessors. The interesting pieces are:
 *   - add_param(): builds the formal-parameter list used to check calls
 *     (count, type and VALUE/REF mode of every actual parameter);
 *   - is_assignable(): the rule used for :=, READ and REF actual parameters;
 *   - to_string(): formats one line of the symbol-table dump.
 */

#include <iomanip>
#include <sstream>
#include <string>

#include "id_table_entry.h"

using namespace std;

id_table_entry::id_table_entry()
{
	id_entry = NULL;
	name = "";
	line = 0;
	pos = 0;
	lev = 0;
	offset = 0;
	trace = false;
	kind = lille_kind(lille_kind::unknown);
	typ = lille_type(lille_type::type_unknown);
	has_value = false;
	i_val = 0;
	r_val = 0.0;
	s_val = "";
	b_val = false;
	p_list = NULL;
	next_param = NULL;
	num_params = 0;
	r_ty = lille_type(lille_type::type_unknown);
}

id_table_entry::id_table_entry(token* tok, lille_type t, lille_kind k, int level, int off)
	: id_table_entry()
{
	// A user-declared identifier: name, line and position all come from the declaring token.
	id_entry = tok;
	name = tok->get_identifier_value();
	line = tok->get_line_number();
	pos = tok->get_pos_on_line();
	typ = t;
	kind = k;
	lev = level;
	offset = off;
}

id_table_entry::id_table_entry(string predefined_name, lille_type t, lille_kind k, int level)
	: id_table_entry()
{
	// A predefined identifier (e.g. INT2STRING) has no source token, so line/pos stay 0.
	name = predefined_name;
	typ = t;
	kind = k;
	lev = level;
}

string id_table_entry::name_of()        { return name; }
token* id_table_entry::token_of()       { return id_entry; }
int id_table_entry::line_of()           { return line; }
int id_table_entry::pos_of()            { return pos; }
int id_table_entry::level_of()          { return lev; }
int id_table_entry::offset_of()         { return offset; }
lille_type id_table_entry::type_of()    { return typ; }
lille_kind id_table_entry::kind_of()    { return kind; }
bool id_table_entry::trace_on()         { return trace; }
void id_table_entry::set_trace(bool t)  { trace = t; }
void id_table_entry::set_offset(int o)  { offset = o; }

bool id_table_entry::has_constant_value() { return has_value; }
void id_table_entry::set_int_value(int v)      { i_val = v; has_value = true; }
void id_table_entry::set_real_value(float v)   { r_val = v; has_value = true; }
void id_table_entry::set_string_value(string v){ s_val = v; has_value = true; }
void id_table_entry::set_bool_value(bool v)    { b_val = v; has_value = true; }
int id_table_entry::int_value()       { return i_val; }
float id_table_entry::real_value()    { return r_val; }
string id_table_entry::string_value() { return s_val; }
bool id_table_entry::bool_value()     { return b_val; }

string id_table_entry::value_to_string()
{
	// Only print a value that was actually supplied in the declaration.
	if (!has_value)
		return "";
	switch (typ.get_type())
	{
	case lille_type::type_integer: return std::to_string(i_val);
	case lille_type::type_real:    { ostringstream o; o << r_val; return o.str(); }
	case lille_type::type_string:  return "\"" + s_val + "\"";
	case lille_type::type_boolean: return b_val ? "TRUE" : "FALSE";
	default:                       return "";
	}
}

bool id_table_entry::is_subprogram()
{
	return typ.is_type(lille_type::type_proc) or typ.is_type(lille_type::type_func);
}

void id_table_entry::add_param(id_table_entry* param)
{
	// Parameters are kept in declaration order so the i-th actual parameter in a
	// call is matched against the i-th formal parameter here.
	if (p_list == NULL)
		p_list = param;
	else
	{
		id_table_entry* p = p_list;
		while (p->next_param != NULL)
			p = p->next_param;
		p->next_param = param;
	}
	num_params++;
}

id_table_entry* id_table_entry::first_param()   { return p_list; }
id_table_entry* id_table_entry::next_param_of() { return next_param; }
int id_table_entry::number_of_params()          { return num_params; }
void id_table_entry::set_return_type(lille_type t) { r_ty = t; }
lille_type id_table_entry::return_type()        { return r_ty; }

bool id_table_entry::is_assignable()
{
	// Error 85 in the Lille error list: "Must be a variable or reference parameter."
	// Constants, VALUE parameters, FOR-loop indices, procedures, functions and
	// the program name can never be the target of an assignment.
	return kind.is_kind(lille_kind::variable) or kind.is_kind(lille_kind::ref_param);
}

string id_table_entry::kind_to_string()
{
	// lille_kind has no value for subprograms, so name them from their type instead
	// of printing the less helpful "UNKNOWN".
	if (typ.is_type(lille_type::type_proc)) return "PROCEDURE";
	if (typ.is_type(lille_type::type_func)) return "FUNCTION";
	if (typ.is_type(lille_type::type_prog)) return "PROGRAM";
	return kind.to_string();
}

string id_table_entry::to_string()
{
	ostringstream out;
	out << left
	    << setw(16) << name
	    << setw(9)  << typ.to_string()
	    << setw(13) << kind_to_string()
	    << setw(7)  << lev
	    << setw(6)  << (line == 0 ? string("-") : std::to_string(line))
	    << setw(6)  << (line == 0 ? string("-") : std::to_string(pos))
	    << setw(8)  << offset;

	// Extra information that only applies to some identifiers.
	string extra = "";
	if (is_subprogram())
	{
		extra += "params=" + std::to_string(num_params);
		if (num_params > 0)
		{
			extra += " (";
			for (id_table_entry* p = p_list; p != NULL; p = p->next_param)
			{
				extra += p->name + ": " + (p->kind.is_kind(lille_kind::ref_param) ? "REF " : "VALUE ")
				       + p->typ.to_string();
				if (p->next_param != NULL)
					extra += "; ";
			}
			extra += ")";
		}
		if (typ.is_type(lille_type::type_func))
			extra += " returns " + r_ty.to_string();
	}
	else if (has_value)
		extra += "value=" + value_to_string();
	if (trace)
		extra += (extra.empty() ? "" : " ") + string("[TRACE]");
	out << extra;
	return out.str();
}
