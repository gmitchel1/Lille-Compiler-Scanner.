# Gracie Mitchell | CSC-4510 | Error Recovery / Completed Compiler Phase
# parser.o now also depends on first_follow.h (FIRST/FOLLOW sets for Scheme 2 recovery).
# `make test` runs every sample / test program (see run_tests.sh).
#
# Gracie Mitchell | CSC-4510 | Semantic Analysis Phase
# Adds the symbol-table modules (id_table, id_table_entry) and the lille_type /
# lille_kind classes they depend on. Run `make` to build ./compiler, `make clean`
# to remove object files and the executable.

CXX      = g++
CXXFLAGS = -std=c++20 -Wall

OBJS = compiler.o error_handler.o lille_exception.o scanner.o parser.o \
       id_table.o id_table_entry.o lille_type.o lille_kind.o symbol.o token.o

.PHONY: all test clean

all:	compiler

compiler:	$(OBJS)
	$(CXX) -o compiler $(OBJS)
	@echo Compilation complete.

compiler.o:	compiler.cpp scanner.h parser.h first_follow.h id_table.h error_handler.h symbol.h lille_exception.h
	$(CXX) $(CXXFLAGS) -c compiler.cpp

error_handler.o: error_handler.h error_handler.cpp token.h lille_exception.h
	$(CXX) $(CXXFLAGS) -c error_handler.cpp

id_table.o:	id_table.h id_table.cpp id_table_entry.h token.h error_handler.h lille_type.h lille_kind.h
	$(CXX) $(CXXFLAGS) -c id_table.cpp

id_table_entry.o: id_table_entry.h id_table_entry.cpp token.h lille_type.h lille_kind.h
	$(CXX) $(CXXFLAGS) -c id_table_entry.cpp

lille_exception.o:	lille_exception.h lille_exception.cpp
	$(CXX) $(CXXFLAGS) -c lille_exception.cpp

lille_type.o:	lille_type.h lille_type.cpp lille_exception.h
	$(CXX) $(CXXFLAGS) -c lille_type.cpp

lille_kind.o:	lille_kind.h lille_kind.cpp
	$(CXX) $(CXXFLAGS) -c lille_kind.cpp

scanner.o: scanner.h scanner.cpp token.h symbol.h error_handler.h id_table.h id_table_entry.h
	$(CXX) $(CXXFLAGS) -c scanner.cpp

parser.o: parser.h parser.cpp first_follow.h scanner.h error_handler.h id_table.h id_table_entry.h lille_type.h lille_kind.h symbol.h
	$(CXX) $(CXXFLAGS) -c parser.cpp

symbol.o: symbol.h symbol.cpp
	$(CXX) $(CXXFLAGS) -c symbol.cpp

token.o: token.h token.cpp symbol.h lille_exception.h
	$(CXX) $(CXXFLAGS) -c token.cpp

test:	compiler
	./run_tests.sh

clean:
	rm -f *.o compiler
	@echo Clean complete.
