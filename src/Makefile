CXX =  g++
CXXFLAGS = -Wall -g -std=c++11
SANFLAGS = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
HEADERS = Node.hpp SimpleList.hpp LRUCache.hpp

.PHONY: clean test

lruCache: main.o 
	$(CXX) $(CXXFLAGS) -o lruCache main.o

main.o: main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c -o main.o main.cpp

tests: tests.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SANFLAGS) -o tests tests.cpp

test: tests
	ASAN_OPTIONS=detect_leaks=1 ./tests

clean:
	rm -f *.o lruCache tests
