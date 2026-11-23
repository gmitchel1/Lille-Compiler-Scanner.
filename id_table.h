/*
 * Gracie Mitchell | CSC-4510 | Semantic Analysis Phase
 * Implemented the symbol (identifier) table as an ARRAY OF BINARY SEARCH TREES:
 * sym_table[k] is the root of the BST holding every identifier declared at
 * static scope level k. Added scope entry/exit, insertion, scoped lookup,
 * tracing support for pragmas, and the symbol-table dump printed on scope exit.
 * Original author information retained below.
 */
/*
 * idtable.h
 *
 * Written:            1 June 2020
 * Last modified:      1 June 2023
 *      Author: Michael Oudshoorn
 */

#ifndef ID_TABLE_H_
#define ID_TABLE_H_

#include <iostream>
#include <string>

#include "token.h"
#include "error_handler.h"
#include "id_table_entry.h"

using namespace std;

class id_table {
private:
	error_handler* error;

	// One node of a scope's BST. Ordered by identifier name (identifiers are
	// already upper-case, so ordinary string comparison is case-insensitive
	// with respect to the source program).
	struct node {
		id_table_entry* entry;
		node* left;
		node* right;
	};

	static const int max_depth = 100;   // Maximum static nesting depth supported.
	node* sym_table[max_depth];         // sym_table[level] = root of the BST for that scope level.
	int scope_level;                    // Index of the innermost (current) scope.
	int next_offset[max_depth];         // Next free data slot in each scope (variables/params get 0, 1, 2, ...).
	bool debugging {false};             // Extra tracing output; off for submission (pragma DEBUG(ON) turns it on).

	// Recursive BST helpers.
	node* insert_node(node* root, id_table_entry* entry, bool& duplicate);
	node* search_tree(node* root, const string& name);
	void print_inorder(node* root);
	void delete_tree(node* root);
	void add_predefined();              // INT2REAL, REAL2INT, INT2STRING, REAL2STRING at level 0.

public:
	id_table(error_handler* err);

	// Scope management.
	void enter_scope();                 // Open a new, empty BST one level deeper.
	void exit_scope();                  // Print the whole table, then discard the innermost BST.
	int scope();                        // Current scope level.

	// Insertion. Returns false (and flags error 82) if the name already
	// exists in the CURRENT scope; shadowing an outer declaration is allowed.
	bool add_table_entry(id_table_entry* entry);

	// Lookups. Both search from the current scope outward to level 0 and return
	// the innermost declaration, or NULL if the identifier is not declared.
	id_table_entry* lookup(string name);
	id_table_entry* lookup(token* tok);
	id_table_entry* lookup_current_scope(string name);  // Only the innermost BST.

	// Pragma support.
	void trace(string name, bool on);
	void set_debugging(bool on);

	void dump_id_table(bool dump_all = true);
};

#endif /* ID_TABLE_H_ */
