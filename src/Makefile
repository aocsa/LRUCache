CXX =  g++
CXXFLAGS = -Wall -g -std=c++11 -pthread
SANFLAGS = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
TSANFLAGS = -fsanitize=thread -fno-omit-frame-pointer -DCONCURRENT_TESTS_ONLY
# Some kernels randomise mmap more than this TSan supports; run without ASLR
# when setarch is available.
NOASLR = $(shell setarch $$(uname -m) -R true >/dev/null 2>&1 && echo setarch $$(uname -m) -R)
HEADERS = Node.hpp SimpleList.hpp LRUCache.hpp ConcurrentCache.hpp

.PHONY: clean test tsan

lruCache: main.o 
	$(CXX) $(CXXFLAGS) -o lruCache main.o

main.o: main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c -o main.o main.cpp

tests: tests.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SANFLAGS) -o tests tests.cpp

tests_tsan: tests.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(TSANFLAGS) -o tests_tsan tests.cpp

tsan: tests_tsan
	TSAN_OPTIONS=halt_on_error=1 $(NOASLR) ./tests_tsan

test: tests tests_tsan
	ASAN_OPTIONS=detect_leaks=1 ./tests
	TSAN_OPTIONS=halt_on_error=1 $(NOASLR) ./tests_tsan

clean:
	rm -f *.o lruCache tests tests_tsan
