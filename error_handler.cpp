/* Gracie Mitchell | CSC-4510 | Error Recovery / Completed Compiler Phase
 * - Every error is labelled LEXICAL, SYNTAX or SEMANTIC and carries its number, line and position.
 * - Errors are counted per category so the final summary shows what recovery found.
 * - Fixed add_error_to_list() (it compared line and position separately, so errors could be stored out
 *   of order) and the listing constructor (err_list was never initialised and the listing file never opened).
 * - Implemented generate_listing() (the -l flag): numbered source lines with each error underneath.
 * - Missing source files now raise a lille_exception (a thrown std::string used to abort the program).
 * - New messages 134 (WHEN expected) and 135 (expression expected) used by Scheme 2 recovery.
 */
/* Gracie Mitchell | CSC-4510 | Parser Phase: add syntax error diagnostic.
 * Original author and copyright notice retained below. */
/*
 * Gracie Mitchell | CSC-4510 | Scanner Phase corrections
 * Adds descriptive lexical errors for empty strings, exponent signs, and numeric punctuation.
 */
/*
 * error_handler.cpp
 *
 * Written:            1 June 2020
 * Last modified:      1 June 2023
 *      Author: Michael Oudshoorn
 */


#include <iostream>
#include <fstream>
#include <filesystem>
#include <string>
#include <iomanip>

#include "token.h"
#include "lille_exception.h"
#include "error_handler.h"

using namespace std;


error_handler::error_handler()
// Constructor with no source file name or listing file name identified.
{
	error_num = 0;
	err_list = NULL;
	listing_required = false;
	initialize_error_messages();
	error_limit = 10000;
	listing_filename = "";
	if (filesystem::exists(string(default_source_file_name)))
	{	// Check file exists
		source_file.open(default_source_file_name); // Open source file for reading.
	}
	else
{
		throw lille_exception("File named \"" + default_source_file_name + "\" does not exist.");
}
	listing_file.open(default_listing_file_name);
}


error_handler::error_handler(string source_file_name)
// Constructor. No listing file needed
{
	error_num = 0;
	err_list = NULL;
	listing_required = false;
	initialize_error_messages();
	error_limit = 10000;
	listing_filename = "";

	if (filesystem::exists(source_file_name))
	{		// Check file exists
		source_file.open(source_file_name); // Open source file for reading.
	}
	else
		throw lille_exception("File named \"" + source_file_name + "\" does not exist.");
	// listing_file.open(default_listing_file_name);
}


error_handler::error_handler(string source_file_name, string list_file_name)
// Constructor. Specifies name of listing file.
{
	listing_required = true;
	error_num = 0;
	err_list = NULL;		// Final phase fix: was left uninitialised, so the first error could crash the listing.
	listing_filename = list_file_name;
	initialize_error_messages();
	error_limit = 10000;
	if (filesystem::exists(string(source_file_name)))
	{		// Check file exists
		source_file.open(source_file_name); // Open source file for reading.
	}
	else
		throw lille_exception("File named \"" + source_file_name + "\" does not exist.");
	listing_file.open(listing_filename);	// Final phase fix: the listing file was never opened.
}



void error_handler::initialize_error_messages()
// Array of error messages is initialized. This allows the language of the error messages to be changed easily.
{
	error_message[0]  = "Identifier expected.";
	error_message[1]  = "A string is expected.";
	error_message[2]  = "A real number is expected.";
	error_message[3]  = "An integer is expected.";
	error_message[4]  = "End of program expected.";
	error_message[5]  = "A semicolon (;) is expected.";
	error_message[6]  = "A colon (:) is expected.";
	error_message[7]  = "A comma (,) is expected.";
	error_message[8]  = "An equals (=) sign is expected.";
	error_message[9]  = "A not equals (<>) sign is expected.";
	error_message[10] = "A less than (<) symbol expected.";
	error_message[11] = "A greater than (>) symbol expected.";
	error_message[12] = "A less then or equal (<=) symbol expected.";
	error_message[13] = "A greater than or equal )>=) symbol expected.";
	error_message[14] = "A plus (+) sign is expected.";
	error_message[15] = "A minus (-) sign is expected.";
	error_message[16] = "A slash (/) sign is expected.";
	error_message[17] = "An asterisk (*) is expected.";
	error_message[18] = "A power (**) sign is expected.";
	error_message[19] = "An ampersand (&) is expected.";
	error_message[20] = "A left parenthesis (() is expected.";
	error_message[21] = "A right parenthesis ()) is expected.";
	error_message[22] = "A range symbol (..) is expected.";
	error_message[23] = "A becomes (:=) symbol is expected.";
	error_message[24] = "An AND symbol is expected.";
	error_message[25] = "A BEGIN symbol is expected.";
	error_message[26] = "A BOOLEAN symbol is expected.";
	error_message[27] = "A CONSTANT symbol is expected.";
	error_message[28] = "An ELSE symbol is expected.";
	error_message[29] = "An ELSIF symbol is expected.";
	error_message[30] = "An END symbol is expected.";
	error_message[31] = "An EOF symbol is expected.";
	error_message[32] = "An EXIT symbol is expected.";
	error_message[33] = "A FALSE symbol is expected.";
	error_message[34] = "A FOR symbol is expected.";
	error_message[35] = "A FUNCTION symbol is expected.";
	error_message[36] = "An IF symbol is expected.";
	error_message[37] = "An IN symbol is expected.";
	error_message[38] = "An INTEGER symbol is expected.";
	error_message[39] = "An IS symbol is expected.";
	error_message[40] = "A LOOP symbol is expected.";
	error_message[41] = "A NOT symbol is expected.";
	error_message[42] = "A NULL symbol is expected.";
	error_message[43] = "An ODD symbol is expected.";
	error_message[44] = "An OR symbol is expected.";
	error_message[45] = "A PRAGMA symbol is expected.";
	error_message[46] = "A PROCEDURE symbol is expected.";
	error_message[47] = "A PROGRAM symbol is expected.";
	error_message[48] = "A READ symbol is expected.";
	error_message[49] = "A REAL symbol is expected.";
	error_message[50] = "A REF symbol is expected.";
	error_message[51] = "A RETURN symbol is expected.";
	error_message[52] = "A REVVERSE symbol is expected.";
	error_message[53] = "A STRING symbol is expected.";
	error_message[54] = "A THEN symbol is expected.";
	error_message[55] = "A TRUE symbol is expected.";
	error_message[56] = "A VALUE symbol is expected.";
	error_message[57] = "A WHILE symbol is expected.";
	error_message[58] = "A WRITE statement is expected.";
	error_message[59] = "A WRITELN symbol is expected.";
	error_message[60] = "String must be terminated before the end of line is encountered.";
	error_message[61] = "Illegal underscore in identifier.";
	error_message[62] = "Number too large.";
	error_message[63] = "Real number must have digits after the dot/period.";
	error_message[64] = "Must have digits after exponent symbol.";
	error_message[65] = "Too many digits in the exponent.";
	error_message[66] = "Floating point number too large or malformed.";
	error_message[67] = "An integer can only have a positive exponent.";
	error_message[68] = "Integer number too large or malformed.";
	error_message[69] = "Malformed pragma.";
	error_message[70] = "Illegal pragma name.";
	error_message[71] = "Pragma ERROR_LIMIT requires a numeric argument.";
	error_message[72] = "Variable name expected.";
	error_message[73] = "ON or OFF expected.";
	error_message[74] = "illegal character.";
	// Scanner-specific lexical errors; keep legacy numeric codes unchanged.
	error_message[133] = "Syntax error: unexpected token or missing required symbol.";
	error_message[130] = "Empty string literals are not permitted.";
	error_message[131] = "Exponent sign (+ or -) required after E.";
	error_message[132] = "Malformed numeric literal: unexpected decimal point.";
	error_message[75] = "Identifier name must match program name.";
	error_message[76] = "Block expected.";
	error_message[77] = "End of program expected. No symbols permitted after end of program.";
	error_message[78] = "Declaration or 'begin' expected.";
	error_message[79] = "Error in statement.";
	error_message[80] = "Statement expected.";
	error_message[81] = "Identifier not previously declared.";
	error_message[82] = "Identifier declared multiple times in same block.";
	error_message[83] = "A simple statement expected.";
	error_message[84] = "Integer, real, or string expression expected.";
	error_message[85] = "Identifier is not assignable. Must be a variable or reference parameter.";
	error_message[86] = "Integer or real variable expected.";
	error_message[87] = "Type of expression does not match function return type.";
	error_message[88] = "Return statement only valid in a procedure or a function.";
	error_message[89] = "Exit statement is only valid inside a loop.";
	error_message[90] = "Identifier must be a procedure name in this context.";
	error_message[91] = "Identifier illegal in this context.";
	error_message[92] = "String or expression expected.";
	error_message[93] = "LHS and RHS of assignment are not type compatible.";
	error_message[94] = "Parameter mode expected.";
	error_message[95] = "Parameter list terminated abnormally.";
	error_message[96] = "Type name integer, real, string or boolean expected.";
	error_message[97] = "Number of actual and formal parameters does not match.";
	error_message[98] = "Actual and formal parameter types do not match.";
	error_message[99] = "Actual and formal parameter kinds do not match.";
	error_message[100] = "Too many actual parameters.";
	error_message[101] = "Compound statement expected.";
	error_message[102] = "Expression must be of type integer.";
	error_message[103] = "Boolean expression expected.";
	error_message[104] = "Ranges of integers only are permitted.";
	error_message[105] = "Relational operator expected.";
	error_message[106] = "Variable, procedure or function declaration expected.";
	error_message[107] = "Identifier must match name of the block.";
	error_message[108] = "Type expected.";
	error_message[109] = "Functions must have at least 1 return statement.";
	error_message[110] = "Expected value for constant declaration.";
	error_message[111] = "Constant expression does not match type declaration.";
	error_message[112] = "Literal expected.";
	error_message[113] = "Illegal symbol follows expression.";
	error_message[114] = "Types of expressions must match.";
	error_message[115] = "Both expressions must be strings.";
	error_message[116] = "Arithmetic expression expected.";
	error_message[117] = "Boolean expression expected.";
	error_message[118] = "Integer or real expression expected.";
	error_message[119] = "Integer expression expected.";
	error_message[120] = "Boolean expression expected.";
	error_message[121] = "Function call expected.";
	error_message[122] = "Formal and actual parameter types do not match.";
	error_message[123] = "Functions can only have value parameters.";
	// Final phase (Scheme 2 error recovery).
	error_message[134] = "A WHEN symbol is expected.";
	error_message[135] = "An expression is expected (identifier, literal, '(', NOT, ODD, + or -).";

}


void error_handler::add_error_to_list(int line, int pos, int err)
// Add error details to list so it can be added to listing file later.
// Final phase fix: the list is kept sorted by (line, position). The original code compared the line
// and the position independently, so an error on a later line but an earlier column could be put first.
// Errors at the same place keep the order in which they were found (stable insertion).
{
	error_list* next_err = new error_list;
	next_err->line_no = line;
	next_err->pos_no = pos;
	next_err->err_no = err;
	next_err->next = NULL;

	auto before = [](error_list* a, error_list* b) {	// true if a must be listed before b
		return (a->line_no < b->line_no) or ((a->line_no == b->line_no) and (a->pos_no < b->pos_no));
	};

	if ((err_list == NULL) or before(next_err, err_list))
	{
		next_err->next = err_list;		// new head of the list
		err_list = next_err;
	}
	else
	{
		error_list* temp = err_list;
		while ((temp->next != NULL) and !before(next_err, temp->next))
			temp = temp->next;
		next_err->next = temp->next;
		temp->next = next_err;
	}
}

string error_handler::category_of(int error_no)
// Which compiler phase detected an error with this number when reported against a token.
// (Errors reported by line/position come from the scanner and are always LEXICAL.)
{
	switch (error_no)
	{
	case 75: case 81: case 82: case 84: case 85: case 86: case 87: case 88: case 89: case 90:
	case 91: case 93: case 97: case 98: case 99: case 100: case 102: case 103: case 104:
	case 107: case 109: case 110: case 111: case 114: case 115: case 116: case 117: case 118:
	case 119: case 120: case 121: case 122: case 123:
		return "SEMANTIC";
	default:
		return "SYNTAX";
	}
}


void error_handler::flag(int line_number, int pos_on_line, int error_no)
// Error detected by scanner at specified position.
{
	error_num++;
	lexical_num++;
	if (error_num <= error_limit)
	{
		cerr << "*** LEXICAL ERROR: " << error_message[error_no] << " Error #" << error_no
		     << " at (" << line_number << ", " << pos_on_line << ")." << endl;
		add_error_to_list(line_number, pos_on_line, error_no);
	}
}


void error_handler::flag(token* tok, int error_no)
// Error detected at token tok.
{
	// Generate an error message and retain the token and message in an appropriate data structure
	// so that a listing file can be generated at the completion of the compilation.
	// Every error is counted (and so reflected in the final error count), even past the error limit.
	string category = category_of(error_no);
	error_num++;
	if (category == "SEMANTIC")
		semantic_num++;
	else
		syntax_num++;
	if (error_num <= error_limit)
	{
		cerr << "*** " << category << " ERROR: " << error_message[error_no] << " Error #"  << error_no
		     << " at (" << tok->get_line_number() << ", " << tok->get_pos_on_line() << ")." << endl;
		add_error_to_list(tok->get_line_number(), tok->get_pos_on_line(), error_no);
	}
	else if (error_num == error_limit + 1)
		cerr << "*** Error limit (" << error_limit << ") reached; further errors are counted but not shown." << endl;
}


void error_handler::set_error_limit(int i)
{
	error_limit = i;
}


void error_handler::generate_listing()
// generate a listing file: every source line with its line number, and each error recorded
// for that line printed underneath with a caret under the reported position.
{
	if (!listing_required or !listing_file.is_open())
		return;		// no listing file name was provided.

	string source_line;
	int line_number = 1;
	error_list* err = err_list;		// sorted by (line, position)

	source_file.clear();
	source_file.seekg(0);
	while (getline(source_file, source_line))
	{
		listing_file << setw(4) << line_number << "  " << source_line << endl;
		while ((err != NULL) and (err->line_no <= line_number))
		{
			// Copy tabs from the source line so the caret lines up under the reported column.
			string pad = "";
			for (int i = 0; i < err->pos_no and i < (int) source_line.length(); i++)
				pad += (source_line[i] == '\t') ? '\t' : ' ';
			listing_file << "      " << pad << "^" << endl;
			listing_file << "*** ERROR #" << err->err_no << ": " << error_message[err->err_no] << endl;
			err = err->next;
		}
		line_number++;
	}
	// Errors reported at end of file (e.g. a missing END) are listed after the last line.
	for (; err != NULL; err = err->next)
		listing_file << "*** ERROR #" << err->err_no << " at end of file: " << error_message[err->err_no] << endl;
	listing_file << endl << error_num << " errors found (" << lexical_num << " lexical, " << syntax_num
	             << " syntax, " << semantic_num << " semantic)." << endl;
	listing_file.close();
}


int error_handler::error_count()
// Return number of errors found to date
{
	return error_num;
}

int error_handler::lexical_count()  { return lexical_num; }
int error_handler::syntax_count()   { return syntax_num; }
int error_handler::semantic_count() { return semantic_num; }
