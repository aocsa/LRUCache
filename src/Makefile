CXX =  g++
CXXFLAGS = -Wall -g -std=c++11
SANFLAGS = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
HEADERS = Node.hpp SimpleList.hpp LRUCache.hpp

.PHONY: clean test

lruCache: main.o 
	$(CXX) $(CXXFLAGS) -o lruCache main.o

main.o: main.cpp EnvConfig.hpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c -o main.o main.cpp

tests: tests.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SANFLAGS) -o tests tests.cpp

envtests: envtests.cpp EnvConfig.hpp
	$(CXX) $(CXXFLAGS) $(SANFLAGS) -o envtests envtests.cpp

test: tests envtests lruCache
	ASAN_OPTIONS=detect_leaks=1 ./tests
	ASAN_OPTIONS=detect_leaks=1 ./envtests
	env -u LRUCACHE_SIZE -u LRUCACHE_TTL_MS ./lruCache | diff - expected_default_output.txt
	@if LRUCACHE_SIZE=abc ./lruCache >/dev/null 2>lruCache.err; then \
	  echo "LRUCACHE_SIZE=abc should fail"; rm -f lruCache.err; exit 1; fi; \
	grep -q LRUCACHE_SIZE lruCache.err || { echo "stderr does not name LRUCACHE_SIZE"; rm -f lruCache.err; exit 1; }; \
	if LRUCACHE_TTL_MS=-5 ./lruCache >/dev/null 2>lruCache.err; then \
	  echo "LRUCACHE_TTL_MS=-5 should fail"; rm -f lruCache.err; exit 1; fi; \
	grep -q LRUCACHE_TTL_MS lruCache.err || { echo "stderr does not name LRUCACHE_TTL_MS"; rm -f lruCache.err; exit 1; }; \
	rm -f lruCache.err; echo "env checks passed"

clean:
	rm -f *.o lruCache tests envtests lruCache.err
