// Tests without a framework. Build and run with: make -C src test
#include <iostream>
#include <string>
#include <stdexcept>
#include <type_traits>
// Included twice on purpose: this only compiles with include guards.
#include "Node.hpp"
#include "SimpleList.hpp"
#include "LRUCache.hpp"
#include "Node.hpp"
#include "SimpleList.hpp"
#include "LRUCache.hpp"
#include "ConcurrentCache.hpp"
#include "ConcurrentCache.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

// Atomic because the concurrent tests CHECK from several threads.
static std::atomic<int> failures(0);
static std::atomic<int> checks(0);

#define CHECK(cond)                                                     \
  do {                                                                  \
    ++checks;                                                           \
    if (!(cond)) {                                                      \
      ++failures;                                                       \
      std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: "    \
                << #cond << "\n";                                       \
    }                                                                   \
  } while (0)

typedef Node<std::string, int> SNode;
typedef DLList<std::string, int> SList;

static_assert(!std::is_copy_constructible<SList>::value, "DLList must not be copyable");
static_assert(!std::is_copy_assignable<SList>::value, "DLList must not be copy assignable");
static_assert(!std::is_copy_constructible<LRUCache<std::string, int> >::value, "Cache must not be copyable");
static_assert(!std::is_copy_assignable<LRUCache<std::string, int> >::value, "Cache must not be copy assignable");
static_assert(!std::is_copy_constructible<FIFOCache<std::string, int> >::value, "Cache must not be copyable");
static_assert(std::has_virtual_destructor<Cache<std::string, int> >::value, "Cache needs a virtual destructor");

// Test subclasses that expose the size of the queue.
template <class K, class D>
class TestLRU : public LRUCache<K, D>
{
  public:
    TestLRU(int n) : LRUCache<K, D>(n) {}
    int size() { return Cache<K, D>::queue.getSize(); }
    K oldestKey() { return Cache<K, D>::queue.getHead() -> key; }
};

template <class K, class D>
class TestFIFO : public FIFOCache<K, D>
{
  public:
    TestFIFO(int n) : FIFOCache<K, D>(n) {}
    int size() { return Cache<K, D>::queue.getSize(); }
};

static void testListEmpty()
{
  SList list;
  CHECK(list.getSize() == 0);
  CHECK(list.getHead() == nullptr);
  CHECK(list.getTail() == nullptr);
  list.popFront(); // does nothing on an empty list
  CHECK(list.getSize() == 0);
  CHECK(list.getHead() == nullptr);
  CHECK(list.getTail() == nullptr);
}

static void testListInsertAndPop()
{
  SList list;
  SNode *a = new SNode("a", 1);
  SNode *b = new SNode("b", 2);
  SNode *c = new SNode("c", 3);
  list.insert(a);
  CHECK(list.getSize() == 1);
  CHECK(list.getHead() == a && list.getTail() == a);
  list.insert(b);
  list.insert(c);
  CHECK(list.getSize() == 3);
  CHECK(list.getHead() == a && list.getTail() == c);
  CHECK(a->next == b && b->prev == a && b->next == c && c->prev == b);
  CHECK(a->prev == nullptr && c->next == nullptr);

  list.popFront();
  CHECK(list.getSize() == 2);
  CHECK(list.getHead() == b && b->prev == nullptr);
  list.popFront();
  CHECK(list.getSize() == 1);
  CHECK(list.getHead() == c && list.getTail() == c);
  list.popFront(); // only node
  CHECK(list.getSize() == 0);
  CHECK(list.getHead() == nullptr && list.getTail() == nullptr);

  // The list is usable again after becoming empty.
  SNode *d = new SNode("d", 4);
  list.insert(d);
  CHECK(list.getSize() == 1);
  CHECK(list.getHead() == d && list.getTail() == d && d->prev == nullptr);
}

static void testListErase()
{
  SList list;
  SNode *n[5];
  for (int i = 0; i < 5; ++i)
  {
    n[i] = new SNode(std::string(1, char('a' + i)), i);
    list.insert(n[i]);
  }
  CHECK(list.getSize() == 5);

  list.erase(n[0]); // head
  CHECK(list.getSize() == 4);
  CHECK(list.getHead() == n[1] && n[1]->prev == nullptr);

  list.erase(n[4]); // tail
  CHECK(list.getSize() == 3);
  CHECK(list.getTail() == n[3] && n[3]->next == nullptr);

  list.erase(n[2]); // middle
  CHECK(list.getSize() == 2);
  CHECK(n[1]->next == n[3] && n[3]->prev == n[1]);

  list.erase(n[1]); // head again
  CHECK(list.getSize() == 1);
  CHECK(list.getHead() == n[3] && list.getTail() == n[3]);

  list.erase(n[3]); // only node
  CHECK(list.getSize() == 0);
  CHECK(list.getHead() == nullptr && list.getTail() == nullptr);
}

static void testListMoveToBack()
{
  SList list;
  SNode *a = new SNode("a", 1);
  SNode *b = new SNode("b", 2);
  SNode *c = new SNode("c", 3);
  list.insert(a);
  list.insert(b);
  list.insert(c);
  list.moveToBack(a); // head
  CHECK(list.getSize() == 3);
  CHECK(list.getHead() == b && list.getTail() == a);
  list.moveToBack(c); // middle
  CHECK(list.getHead() == b && list.getTail() == c);
  CHECK(b->next == a && a->prev == b && a->next == c && c->next == nullptr);
  list.moveToBack(c); // tail
  CHECK(list.getSize() == 3);
  CHECK(list.getTail() == c);
  // Remaining nodes are freed by the destructor (checked by LeakSanitizer).
}

static void testLRUEviction()
{
  TestLRU<std::string, int> cache(3);
  cache.insertKeyValuePair("a", 1);
  CHECK(cache.size() == 1);
  cache.insertKeyValuePair("b", 2);
  cache.insertKeyValuePair("c", 3);
  CHECK(cache.size() == 3);
  CHECK(cache.getMostRecentKey() == "c");
  CHECK(cache.oldestKey() == "a");

  // Refresh "a": now "b" is the oldest.
  int *pa = cache.getValueFromKey("a");
  CHECK(pa != nullptr && *pa == 1);
  CHECK(cache.getMostRecentKey() == "a");
  CHECK(cache.oldestKey() == "b");

  cache.insertKeyValuePair("d", 4); // evicts "b"
  CHECK(cache.size() == 3);
  CHECK(cache.getValueFromKey("b") == nullptr);
  CHECK(cache.oldestKey() == "c");

  cache.insertKeyValuePair("e", 5); // evicts "c"
  CHECK(cache.size() == 3);
  CHECK(cache.getValueFromKey("c") == nullptr);

  int *v = cache.getValueFromKey("a");
  CHECK(v != nullptr && *v == 1);
  v = cache.getValueFromKey("d");
  CHECK(v != nullptr && *v == 4);
  v = cache.getValueFromKey("e");
  CHECK(v != nullptr && *v == 5);

  for (int i = 0; i < 20; ++i)
  {
    cache.insertKeyValuePair("k" + std::to_string(i), i);
    CHECK(cache.size() <= 3);
  }
  CHECK(cache.size() == 3);
  CHECK(cache.getMostRecentKey() == "k19");
  CHECK(cache.oldestKey() == "k17");

  // Max 1 keeps a single entry.
  TestLRU<std::string, int> one(1);
  one.insertKeyValuePair("x", 1);
  one.insertKeyValuePair("y", 2);
  CHECK(one.size() == 1);
  CHECK(one.getValueFromKey("x") == nullptr);
  CHECK(one.getMostRecentKey() == "y");
}

static void testLRUUpdate()
{
  TestLRU<std::string, int> cache(3);
  cache.insertKeyValuePair("a", 1);
  cache.insertKeyValuePair("b", 2);
  cache.insertKeyValuePair("c", 3);
  cache.insertKeyValuePair("a", 10); // update, refreshes "a"
  CHECK(cache.size() == 3);
  CHECK(cache.getMostRecentKey() == "a");
  CHECK(cache.oldestKey() == "b");
  int *v = cache.getValueFromKey("a");
  CHECK(v != nullptr && *v == 10);
  cache.insertKeyValuePair("d", 4); // evicts "b"
  CHECK(cache.getValueFromKey("b") == nullptr);
  CHECK(cache.size() == 3);
}

static void testPointerStability()
{
  LRUCache<std::string, int> cache(3);
  cache.insertKeyValuePair("a", 1);
  cache.insertKeyValuePair("b", 2);
  int *p = cache.getValueFromKey("a");
  CHECK(p != nullptr && *p == 1);
  cache.getValueFromKey("b");
  int *q = cache.getValueFromKey("a"); // same key used again
  CHECK(q == p);
  CHECK(*p == 1); // AddressSanitizer reports here if the node was freed
  cache.insertKeyValuePair("a", 7); // update
  CHECK(*p == 7);
  cache.insertKeyValuePair("c", 3);
  cache.getValueFromKey("b");
  CHECK(*p == 7);
}

static void testFIFO()
{
  TestFIFO<std::string, int> cache(3);
  CHECK(cache.size() == 0);
  cache.insertKeyValuePair("a", 1);
  cache.insertKeyValuePair("b", 2);
  cache.insertKeyValuePair("c", 3);
  CHECK(cache.size() == 3);
  int *v = cache.getValueFromKey("a"); // does not refresh "a"
  CHECK(v != nullptr && *v == 1);
  CHECK(cache.getMostRecentKey() == "c");
  cache.insertKeyValuePair("a", 11); // update does not refresh either
  CHECK(cache.size() == 3);
  CHECK(*v == 11);
  cache.insertKeyValuePair("d", 4); // evicts "a", the first inserted
  CHECK(cache.size() == 3);
  CHECK(cache.getValueFromKey("a") == nullptr);
  v = cache.getValueFromKey("b");
  CHECK(v != nullptr && *v == 2);
  cache.insertKeyValuePair("e", 5); // evicts "b"
  CHECK(cache.getValueFromKey("b") == nullptr);
  CHECK(cache.getValueFromKey("c") != nullptr);
  CHECK(cache.size() == 3);

  // Through the base class, destroyed through a base pointer.
  Cache<std::string, int> *base = new FIFOCache<std::string, int>(2);
  base->insertKeyValuePair("x", 1);
  base->insertKeyValuePair("y", 2);
  base->insertKeyValuePair("z", 3);
  CHECK(base->getValueFromKey("x") == nullptr);
  delete base;
}

static void testExceptions()
{
  LRUCache<std::string, int> empty(2);
  bool thrown = false;
  try { empty.getMostRecentKey(); }
  catch (const std::out_of_range &) { thrown = true; }
  CHECK(thrown);

  FIFOCache<std::string, int> emptyFifo(2);
  thrown = false;
  try { emptyFifo.getMostRecentKey(); }
  catch (const std::out_of_range &) { thrown = true; }
  CHECK(thrown);

  int bad[] = {0, -1};
  for (int i = 0; i < 2; ++i)
  {
    thrown = false;
    try { LRUCache<std::string, int> c(bad[i]); }
    catch (const std::invalid_argument &) { thrown = true; }
    CHECK(thrown);
    thrown = false;
    try { FIFOCache<std::string, int> c(bad[i]); }
    catch (const std::invalid_argument &) { thrown = true; }
    CHECK(thrown);
  }
}

static void testMissingKey()
{
  LRUCache<std::string, int> cache(2);
  CHECK(cache.getValueFromKey("nope") == nullptr);
  cache.insertKeyValuePair("a", 1);
  CHECK(cache.getValueFromKey("nope") == nullptr);
  CHECK(cache.getMostRecentKey() == "a");
}

// ---------------------------------------------------------------------------
// ConcurrentCache

static_assert(!std::is_copy_constructible<ConcurrentCache<int, int> >::value, "ConcurrentCache must not be copyable");
static_assert(!std::is_copy_assignable<ConcurrentCache<int, int> >::value, "ConcurrentCache must not be copy assignable");

// C++11 has no std::barrier: every thread waits until all have arrived.
class Barrier
{
    std::mutex m;
    std::condition_variable cv;
    int waiting;
  public:
    explicit Barrier(int n) : waiting(n) {}
    void arriveAndWait()
    {
      std::unique_lock<std::mutex> lock(m);
      if (--waiting == 0)
        cv.notify_all();
      else
        cv.wait(lock, [this] { return waiting == 0; });
    }
};

// Spins until flag is set or the timeout runs out; returns the flag.
static bool waitFor(const std::atomic<bool> &flag, int ms)
{
  std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
  while (!flag.load())
  {
    if (std::chrono::steady_clock::now() > end)
      return false;
    std::this_thread::yield();
  }
  return true;
}

static void testConcurrentSingleThread()
{
  ConcurrentCache<std::string, int> lru(2);
  int v = 0;
  CHECK(lru.size() == 0);
  CHECK(!lru.get("a", v));
  bool thrown = false;
  try { lru.mostRecentKey(); }
  catch (const std::out_of_range &) { thrown = true; }
  CHECK(thrown);
  lru.insert("a", 1);
  lru.insert("b", 2);
  CHECK(lru.get("a", v) && v == 1); // refreshes "a"
  CHECK(lru.mostRecentKey() == "a");
  lru.insert("c", 3); // evicts "b"
  CHECK(lru.size() == 2);
  CHECK(!lru.get("b", v));
  CHECK(lru.get("c", v) && v == 3);
  v = 0;
  lru.insert("c", 30); // update
  CHECK(lru.get("c", v) && v == 30);
  CHECK(lru.getOrCompute("a", [] { return 99; }) == 1); // hit: not computed
  CHECK(lru.getOrCompute("d", [] { return 4; }) == 4);  // miss: computed and stored
  CHECK(lru.get("d", v) && v == 4);
  CHECK(lru.mostRecentKey() == "d");

  ConcurrentCache<std::string, int, FIFOCache> fifo(2);
  fifo.insert("a", 1);
  fifo.insert("b", 2);
  CHECK(fifo.get("a", v) && v == 1); // does not refresh "a"
  CHECK(fifo.mostRecentKey() == "b");
  fifo.insert("c", 3); // evicts "a"
  CHECK(!fifo.get("a", v));
  CHECK(fifo.get("b", v) && v == 2);
  CHECK(fifo.size() == 2);
  CHECK(fifo.getOrCompute("e", [] { return 5; }) == 5); // evicts "b"
  CHECK(!fifo.get("b", v));

  int bad[] = {0, -1};
  for (int i = 0; i < 2; ++i)
  {
    thrown = false;
    try { ConcurrentCache<int, int> c(bad[i]); }
    catch (const std::invalid_argument &) { thrown = true; }
    CHECK(thrown);
    thrown = false;
    try { ConcurrentCache<int, int, FIFOCache> c(bad[i]); }
    catch (const std::invalid_argument &) { thrown = true; }
    CHECK(thrown);
  }
}

template <template <class, class> class Policy>
static void runConcurrentMixed()
{
  const int cacheSize = 16, threadCount = 8, ops = 2000, keyCount = 64;
  ConcurrentCache<int, int, Policy> cache(cacheSize);
  cache.insert(0, 0); // never empty, so mostRecentKey does not throw
  std::vector<std::thread> threads;
  for (int t = 0; t < threadCount; ++t)
  {
    threads.push_back(std::thread([&cache, t, ops, keyCount, cacheSize] {
      for (int i = 0; i < ops; ++i)
      {
        int key = (i * 7 + t * 13) % keyCount;
        int v = -1;
        switch (i % 5)
        {
          case 0: cache.insert(key, key * 10); break;
          case 1: if (cache.get(key, v)) CHECK(v == key * 10); break;
          case 2: CHECK(cache.size() <= cacheSize && cache.size() >= 1); break;
          case 3: { int k = cache.mostRecentKey(); CHECK(k >= 0 && k < keyCount); } break;
          case 4: CHECK(cache.getOrCompute(key, [key] { return key * 10; }) == key * 10); break;
        }
      }
    }));
  }
  for (size_t i = 0; i < threads.size(); ++i)
    threads[i].join();
  CHECK(cache.size() <= cacheSize);
}

static void testConcurrentMixed()
{
  runConcurrentMixed<LRUCache>();
  runConcurrentMixed<FIFOCache>();
}

static void testConcurrentComputeOnce()
{
  const int threadCount = 8;
  ConcurrentCache<std::string, int> cache(4);
  std::atomic<int> calls(0);
  Barrier barrier(threadCount);
  std::vector<int> results(threadCount, -1);
  std::vector<std::thread> threads;
  for (int t = 0; t < threadCount; ++t)
  {
    threads.push_back(std::thread([&, t] {
      barrier.arriveAndWait();
      results[t] = cache.getOrCompute("key", [&calls]() -> int {
        ++calls;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return 42;
      });
    }));
  }
  for (size_t i = 0; i < threads.size(); ++i)
    threads[i].join();
  CHECK(calls.load() == 1);
  for (int t = 0; t < threadCount; ++t)
    CHECK(results[t] == 42);
}

static void testConcurrentOtherKeysNotBlocked()
{
  ConcurrentCache<std::string, int> cache(4);
  std::atomic<bool> startedA(false), doneB(false), finishedA(false);
  int resultA = -1;
  // A only finishes once B is done: if B waited for A this would time out.
  std::thread a([&] {
    resultA = cache.getOrCompute("A", [&]() -> int {
      startedA = true;
      return waitFor(doneB, 10000) ? 1 : -1;
    });
    finishedA = true;
  });
  CHECK(waitFor(startedA, 10000));
  CHECK(cache.getOrCompute("B", [] { return 2; }) == 2);
  cache.insert("C", 3);
  int v = 0;
  CHECK(!cache.get("A", v)); // get does not wait for the computation
  CHECK(cache.get("C", v) && v == 3);
  CHECK(!finishedA.load());
  doneB = true;
  a.join();
  CHECK(resultA == 1);
  CHECK(cache.get("A", v) && v == 1);
}

static void testConcurrentException()
{
  const int waiterCount = 6;
  ConcurrentCache<std::string, int> cache(4);
  std::atomic<int> calls(0), caught(0);
  std::atomic<bool> started(false), release(false);

  auto failing = [&]() -> int {
    ++calls;
    started = true;
    waitFor(release, 10000);
    throw std::runtime_error("compute failed");
    return 0;
  };

  std::vector<std::thread> threads;
  threads.push_back(std::thread([&] {
    try { cache.getOrCompute("k", failing); }
    catch (const std::runtime_error &) { ++caught; }
  }));
  CHECK(waitFor(started, 10000));
  for (int t = 0; t < waiterCount; ++t)
  {
    threads.push_back(std::thread([&] {
      try { cache.getOrCompute("k", failing); }
      catch (const std::runtime_error &) { ++caught; }
    }));
  }
  // Give the waiters time to reach the in-flight entry.
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  release = true;
  for (size_t i = 0; i < threads.size(); ++i)
    threads[i].join();
  CHECK(calls.load() == 1);
  CHECK(caught.load() == waiterCount + 1);
  int v = 0;
  CHECK(!cache.get("k", v));
  CHECK(cache.size() == 0);

  // The next call computes again.
  CHECK(cache.getOrCompute("k", [&calls]() -> int { ++calls; return 7; }) == 7);
  CHECK(calls.load() == 2);
  CHECK(cache.get("k", v) && v == 7);
}

// get copies the value: changing the copy does not touch the cache.
static void testConcurrentCopies()
{
  ConcurrentCache<std::string, std::string> cache(2);
  cache.insert("a", "alpha");
  std::string out;
  CHECK(cache.get("a", out) && out == "alpha");
  out += "-changed";
  std::string again;
  CHECK(cache.get("a", again) && again == "alpha");
  std::string computed = cache.getOrCompute("a", [] { return std::string("other"); });
  CHECK(computed == "alpha");
  computed += "!";
  CHECK(cache.get("a", again) && again == "alpha");
  // A missing key leaves out untouched.
  out = "keep";
  CHECK(!cache.get("missing", out));
  CHECK(out == "keep");
}

// compute() runs without the lock: it may use the same cache itself.
static void testConcurrentReentrantCompute()
{
  ConcurrentCache<std::string, int> cache(4);
  int r = cache.getOrCompute("outer", [&cache]() -> int {
    cache.insert("x", 5);
    int v = 0;
    bool got = cache.get("x", v);
    int inner = cache.getOrCompute("inner", [] { return 3; });
    return (got ? v : 0) + inner + cache.size();
  });
  CHECK(r == 5 + 3 + 2);
  int v = 0;
  CHECK(cache.get("outer", v) && v == 10);
  CHECK(cache.get("inner", v) && v == 3);
  CHECK(cache.size() == 3);
}

// After success the in-flight entry is gone: an evicted key is computed again.
static void testConcurrentRecomputeAfterEviction()
{
  ConcurrentCache<int, int> cache(1);
  int calls = 0;
  CHECK(cache.getOrCompute(1, [&calls] { ++calls; return 10; }) == 10);
  CHECK(cache.getOrCompute(1, [&calls] { ++calls; return 11; }) == 10); // hit
  CHECK(calls == 1);
  cache.insert(2, 20); // evicts 1
  int v = 0;
  CHECK(!cache.get(1, v));
  CHECK(cache.getOrCompute(1, [&calls] { ++calls; return 12; }) == 12);
  CHECK(calls == 2);
  CHECK(cache.size() == 1);
  CHECK(cache.mostRecentKey() == 1);
}

// Many keys in parallel, each computed exactly once (no eviction), and every
// caller gets the value of its own key.
static void testConcurrentManyKeysComputeOnce()
{
  const int keyCount = 8, threadCount = 16;
  ConcurrentCache<int, int, FIFOCache> cache(keyCount);
  std::vector<std::atomic<int> > calls(keyCount);
  for (int k = 0; k < keyCount; ++k)
    calls[k] = 0;
  Barrier barrier(threadCount);
  std::vector<std::thread> threads;
  for (int t = 0; t < threadCount; ++t)
  {
    threads.push_back(std::thread([&, t] {
      barrier.arriveAndWait();
      for (int i = 0; i < keyCount; ++i)
      {
        int key = (i + t) % keyCount;
        int r = cache.getOrCompute(key, [&calls, key]() -> int {
          ++calls[key];
          std::this_thread::sleep_for(std::chrono::milliseconds(5));
          return key * 100;
        });
        CHECK(r == key * 100);
      }
    }));
  }
  for (size_t i = 0; i < threads.size(); ++i)
    threads[i].join();
  for (int k = 0; k < keyCount; ++k)
    CHECK(calls[k].load() == 1);
  CHECK(cache.size() == keyCount);
}

// Waiters get the value from the in-flight entry even when the cache is too
// small to keep it: with size 1, other keys evict it right away.
static void testConcurrentWaitersSurviveEviction()
{
  const int waiterCount = 6;
  ConcurrentCache<std::string, int> cache(1);
  std::atomic<bool> started(false), release(false);
  std::atomic<int> calls(0), good(0);
  auto slow = [&]() -> int {
    ++calls;
    started = true;
    waitFor(release, 10000);
    return 77;
  };
  std::vector<std::thread> threads;
  threads.push_back(std::thread([&] { if (cache.getOrCompute("k", slow) == 77) ++good; }));
  CHECK(waitFor(started, 10000));
  for (int t = 0; t < waiterCount; ++t)
    threads.push_back(std::thread([&, t] {
      if (cache.getOrCompute("k", slow) == 77) ++good;
      cache.insert("other" + std::to_string(t), t); // evicts "k"
    }));
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  release = true;
  for (size_t i = 0; i < threads.size(); ++i)
    threads[i].join();
  CHECK(calls.load() == 1);
  CHECK(good.load() == waiterCount + 1);
  CHECK(cache.size() == 1);
}

// The exception keeps its type for the caller and the waiters, and a
// non-std exception is passed on as well.
struct CustomError { int code; };

static void testConcurrentExceptionType()
{
  ConcurrentCache<int, int> cache(2);
  std::atomic<bool> started(false), release(false);
  std::atomic<int> calls(0), caughtCustom(0), caughtOther(0);
  auto failing = [&]() -> int {
    ++calls;
    started = true;
    waitFor(release, 10000);
    throw CustomError{42};
  };
  auto call = [&] {
    try { cache.getOrCompute(1, failing); }
    catch (const CustomError &e) { if (e.code == 42) ++caughtCustom; else ++caughtOther; }
    catch (...) { ++caughtOther; }
  };
  std::vector<std::thread> threads;
  threads.push_back(std::thread(call));
  CHECK(waitFor(started, 10000));
  for (int t = 0; t < 3; ++t)
    threads.push_back(std::thread(call));
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  release = true;
  for (size_t i = 0; i < threads.size(); ++i)
    threads[i].join();
  CHECK(calls.load() == 1);
  CHECK(caughtCustom.load() == 4);
  CHECK(caughtOther.load() == 0);
  CHECK(cache.size() == 0);

  // A failure on one key leaves other keys and later calls working.
  cache.insert(2, 2);
  bool thrown = false;
  try { cache.getOrCompute(1, []() -> int { throw std::logic_error("again"); }); }
  catch (const std::logic_error &) { thrown = true; }
  CHECK(thrown);
  int v = 0;
  CHECK(cache.get(2, v) && v == 2);
  CHECK(cache.getOrCompute(1, [] { return 1; }) == 1);
  CHECK(cache.size() == 2);
}

static void runConcurrentTests()
{
  testConcurrentCopies();
  testConcurrentReentrantCompute();
  testConcurrentRecomputeAfterEviction();
  testConcurrentManyKeysComputeOnce();
  testConcurrentWaitersSurviveEviction();
  testConcurrentExceptionType();
  testConcurrentSingleThread();
  testConcurrentMixed();
  testConcurrentComputeOnce();
  testConcurrentOtherKeysNotBlocked();
  testConcurrentException();
}

#ifdef CONCURRENT_TESTS_ONLY
static const bool concurrentOnly = true;
#else
static const bool concurrentOnly = false;
#endif

int main()
{
  if (!concurrentOnly)
  {
    testListEmpty();
    testListInsertAndPop();
    testListErase();
    testListMoveToBack();
    testLRUEviction();
    testLRUUpdate();
    testPointerStability();
    testFIFO();
    testExceptions();
    testMissingKey();
  }
  runConcurrentTests();

  if (failures)
  {
    std::cerr << failures << " of " << checks << " checks failed\n";
    return 1;
  }
  std::cout << "All " << checks << " checks passed\n";
  return 0;
}
