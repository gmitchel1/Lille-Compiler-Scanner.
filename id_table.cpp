/*
 * Gracie Mitchell | CSC-4510 | Semantic Analysis Phase
 * Array-of-BSTs symbol table. Each array slot is one static scope level and
 * holds an independent BST keyed on identifier name:
 *
 *     sym_table[0]  ->  BST of predefined functions + program name
 *     sym_table[1]  ->  BST of the program's global declarations
 *     sym_table[2]  ->  BST of a procedure's parameters/locals (or a FOR index)
 *     ...
 *
 * Insertion always goes into sym_table[scope_level]. Lookup searches
 * sym_table[scope_level], then scope_level-1, ... down to 0, so the innermost
 * declaration hides outer ones. exit_scope() prints every active level (inorder
 * traversal = alphabetical order) BEFORE the innermost BST is freed.
 * Original author information retained below.
 */
/*
 * idtable.cpp
 *
 * Written:            1 June 2020
 * Last modified:      1 June 2023
 *      Author: Michael Oudshoorn
 */

#include <iostream>
#include <string>

#include "token.h"
#include "error_handler.h"
#include "id_table.h"
#include "lille_exception.h"

using namespace std;


id_table::id_table(error_handler* err)
{
	error = err;
	// Every scope starts as an empty tree.
	for (int i = 0; i < max_depth; i++)
	{
		sym_table[i] = NULL;
		next_offset[i] = 0;
	}
	scope_level = 0;        // Level 0 = predefined identifiers and the program name.
	add_predefined();
}


void id_table::add_predefined()
{
	// Lille's four predefined conversion functions. Each takes one VALUE parameter.
	struct { string name; lille_type::lille_ty param; lille_type::lille_ty ret; } fns[] = {
		{ "INT2REAL",    lille_type::type_integer, lille_type::type_real    },
		{ "REAL2INT",    lille_type::type_real,    lille_type::type_integer },
		{ "INT2STRING",  lille_type::type_integer, lille_type::type_string  },
		{ "REAL2STRING", lille_type::type_real,    lille_type::type_string  }
	};
	for (auto& f : fns)
	{
		id_table_entry* fn = new id_table_entry(f.name, lille_type(lille_type::type_func),
		                                        lille_kind(lille_kind::unknown), 0);
		// The formal parameter lives one level deeper, as user-defined parameters do.
		id_table_entry* p = new id_table_entry("N", lille_type(f.param), lille_kind(lille_kind::value_param), 1);
		fn->add_param(p);
		fn->set_return_type(lille_type(f.ret));
		add_table_entry(fn);
	}
}


/* ---------------------------------------------------------------------------
 * BST helpers
 * ------------------------------------------------------------------------- */

id_table::node* id_table::insert_node(node* root, id_table_entry* entry, bool& duplicate)
{
	// Standard recursive BST insert. Equal names are not inserted; the caller
	// reports them as "declared multiple times in the same block".
	if (root == NULL)
	{
		node* n = new node;
		n->entry = entry;
		n->left = NULL;
		n->right = NULL;
		return n;
	}
	if (entry->name_of() < root->entry->name_of())
		root->left = insert_node(root->left, entry, duplicate);
	else if (entry->name_of() > root->entry->name_of())
		root->right = insert_node(root->right, entry, duplicate);
	else
		duplicate = true;
	return root;
}


id_table::node* id_table::search_tree(node* root, const string& name)
{
	// O(height) search: go left for smaller names, right for larger ones.
	while (root != NULL)
	{
		if (name < root->entry->name_of())
			root = root->left;
		else if (name > root->entry->name_of())
			root = root->right;
		else
			return root;
	}
	return NULL;
}


void id_table::print_inorder(node* root)
{
	// Inorder traversal (left, node, right) prints a scope alphabetically.
	if (root == NULL)
		return;
	print_inorder(root->left);
	cout << root->entry->to_string() << endl;
	print_inorder(root->right);
}


void id_table::delete_tree(node* root)
{
	// Postorder delete of the BST nodes. The entries themselves are kept
	// alive because a subprogram's parameter list points to them.
	if (root == NULL)
		return;
	delete_tree(root->left);
	delete_tree(root->right);
	delete root;
}


/* ---------------------------------------------------------------------------
 * Scope management
 * ------------------------------------------------------------------------- */

void id_table::enter_scope()
{
	// A new block (program body, procedure, function or FOR loop) starts with
	// its own empty BST one level deeper than the current one.
	if (scope_level + 1 >= max_depth)
		throw lille_exception("Internal compiler error: scopes nested too deeply.");
	scope_level++;
	sym_table[scope_level] = NULL;
	next_offset[scope_level] = 0;       // data slots are numbered from 0 in every new scope
	if (debugging)
		cout << "[id_table] enter scope " << scope_level << endl;
}


void id_table::exit_scope()
{
	// Requirement: print the full table (all active levels, including the one
	// being exited) BEFORE that level's identifiers are removed.
	dump_id_table(true);
	delete_tree(sym_table[scope_level]);
	sym_table[scope_level] = NULL;
	if (scope_level > 0)
		scope_level--;
	if (debugging)
		cout << "[id_table] back in scope " << scope_level << endl;
}


int id_table::scope()
{
	return scope_level;
}


/* ---------------------------------------------------------------------------
 * Insertion and lookup
 * ------------------------------------------------------------------------- */

bool id_table::add_table_entry(id_table_entry* entry)
{
	// Only the CURRENT scope is checked for duplicates; a name declared in an
	// enclosing scope may legally be redeclared (it is then shadowed).
	bool duplicate = false;
	sym_table[scope_level] = insert_node(sym_table[scope_level], entry, duplicate);
	if (duplicate)
	{
		if (entry->token_of() != NULL)
			error->flag(entry->token_of(), 82);     // Identifier declared multiple times in same block.
		return false;
	}
	// Data items (not procedures, functions or the program name) get the next
	// slot in this scope. Every PAL value has size 1, so slots are 0, 1, 2, ...
	// These offsets are a simple placeholder until code generation.
	if (!entry->is_subprogram() and !entry->type_of().is_type(lille_type::type_prog))
		entry->set_offset(next_offset[scope_level]++);
	if (debugging)
		cout << "[id_table] insert " << entry->to_string() << endl;
	return true;
}


id_table_entry* id_table::lookup(string name)
{
	// Innermost scope first, then outward: this is what gives Lille its static
	// (lexical) scoping and lets inner declarations hide outer ones.
	for (int level = scope_level; level >= 0; level--)
	{
		node* n = search_tree(sym_table[level], name);
		if (n != NULL)
			return n->entry;
	}
	return NULL;
}


id_table_entry* id_table::lookup(token* tok)
{
	return lookup(tok->get_identifier_value());
}


id_table_entry* id_table::lookup_current_scope(string name)
{
	node* n = search_tree(sym_table[scope_level], name);
	return (n == NULL) ? NULL : n->entry;
}


/* ---------------------------------------------------------------------------
 * Pragma support
 * ------------------------------------------------------------------------- */

void id_table::trace(string name, bool on)
{
	// pragma TRACE(x) / UNTRACE(x): silently ignore unknown names (as the
	// scanner's comments specify).
	id_table_entry* e = lookup(name);
	if (e != NULL)
		e->set_trace(on);
}


void id_table::set_debugging(bool on)
{
	debugging = on;
}


/* ---------------------------------------------------------------------------
 * Output
 * ------------------------------------------------------------------------- */

void id_table::dump_id_table(bool dump_all)
{
	// Format follows the reference output: a "scope level N" heading, a rule,
	// then one line per identifier in inorder (alphabetical) order.
	if (!dump_all)
	{
		cout << "Dump of idtable for current scope only." << endl;
		cout << "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~" << endl;
		cout << "scope level " << scope_level << endl;
		cout << "------------------" << endl;
		print_inorder(sym_table[scope_level]);
	}
	else
	{
		cout << endl;
		cout << "Dump of the entire symbol table (exiting scope level " << scope_level << ")." << endl;
		cout << "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~" << endl;
		// Outermost first, so the dump reads from global to local.
		for (int level = 0; level <= scope_level; level++)
		{
			cout << "scope level " << level << endl;
			cout << "------------------" << endl;
			if (sym_table[level] == NULL)
				cout << "(no identifiers declared)" << endl;
			else
				print_inorder(sym_table[level]);
		}
	}
}
