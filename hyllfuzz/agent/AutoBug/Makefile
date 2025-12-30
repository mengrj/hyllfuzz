CXX = g++
CXXFLAGS = -I parsers/lib/include -std=c++11 -Wall -O2

debug: lib
	g++ -I parsers/lib/include -std=c++11 -Wall -O0 -g -o autobug AutoBug.cpp \
        parsers/c-parser.o parsers/lib/src/libtree-sitter.a

all: lib
	$(CXX) $(CXXFLAGS) -o autobug AutoBug.cpp \
        parsers/c-parser.o parsers/lib/src/libtree-sitter.a

lib: parsers/c-parser.o parsers/lib/src/libtree-sitter.a

parsers/c-parser.o:
	(cd parsers; make)

parsers/lib/src/libtree-sitter.a:
	(cd parsers/lib/src/; make -j 8)

