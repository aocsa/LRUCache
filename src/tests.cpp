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

static int failures = 0;
static int checks = 0;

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

// ---- TTL and statistics (fake clock, never sleeps) ----

template <class K, class D>
class TestTtlLRU : public LRUCache<K, D>
{
  public:
    TestTtlLRU(int n, long long ttl = 0) : LRUCache<K, D>(n, ttl) {}
    int size() { return Cache<K, D>::queue.getSize(); }
    std::size_t indexSize() { return Cache<K, D>::expiryIndex.size(); }
    std::size_t mapSize() { return Cache<K, D>::hashMap.size(); }
};

template <class K, class D>
class TestTtlFIFO : public FIFOCache<K, D>
{
  public:
    TestTtlFIFO(int n, long long ttl = 0) : FIFOCache<K, D>(n, ttl) {}
    int size() { return Cache<K, D>::queue.getSize(); }
    std::size_t indexSize() { return Cache<K, D>::expiryIndex.size(); }
    std::size_t mapSize() { return Cache<K, D>::hashMap.size(); }
};

static void testTtlDefaultAndPerInsert()
{
  long long now = 1000;
  TestTtlLRU<std::string, int> cache(5, 100);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("def", 1);          // default ttl 100 -> expires at 1100
  cache.insertKeyValuePair("own", 2, 50);      // expires at 1050
  cache.insertKeyValuePair("forever", 3, 0);   // never expires
  CHECK(cache.indexSize() == 2);

  now = 1049;
  CHECK(cache.getValueFromKey("own") != nullptr);
  now = 1050; // boundary: now == expiresAt is expired
  CHECK(cache.getValueFromKey("own") == nullptr);
  CHECK(cache.size() == 2 && cache.mapSize() == 2 && cache.indexSize() == 1);
  now = 1099;
  CHECK(cache.getValueFromKey("def") != nullptr);
  now = 1100;
  CHECK(cache.getValueFromKey("def") == nullptr);
  now = 1000000000;
  int *v = cache.getValueFromKey("forever");
  CHECK(v != nullptr && *v == 3);
  CHECK(cache.size() == 1 && cache.mapSize() == 1 && cache.indexSize() == 0);

  // Without a default TTL nothing expires.
  long long t = 0;
  LRUCache<std::string, int> plain(2);
  plain.setClock([&t]() { return t; });
  plain.insertKeyValuePair("a", 1);
  t = 1LL << 40;
  CHECK(plain.getValueFromKey("a") != nullptr);
}

static void testTtlExpiredLookupCounters()
{
  long long now = 0;
  LRUCache<std::string, int> cache(3);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("a", 1, 10);
  CHECK(cache.getValueFromKey("a") != nullptr); // hit
  CHECK(cache.getValueFromKey("x") == nullptr); // miss
  now = 10;
  CHECK(cache.getValueFromKey("a") == nullptr); // expiration + miss
  CHECK(cache.getValueFromKey("a") == nullptr); // plain miss
  CacheStats s = cache.getStats();
  CHECK(s.hits == 1);
  CHECK(s.misses == 3);
  CHECK(s.expirations == 1);
  CHECK(s.evictions == 0);
}

static void testTtlReinsertExpired()
{
  long long now = 0;
  TestTtlLRU<std::string, int> cache(3);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("a", 1, 10);
  cache.insertKeyValuePair("b", 2);
  now = 20;
  cache.insertKeyValuePair("a", 5, 10); // expired: removed, then inserted anew
  CHECK(cache.getStats().expirations == 1);
  CHECK(cache.size() == 2 && cache.indexSize() == 1);
  CHECK(cache.getMostRecentKey() == "a");
  int *v = cache.getValueFromKey("a");
  CHECK(v != nullptr && *v == 5);
  now = 29;
  CHECK(cache.getValueFromKey("a") != nullptr);
  // Updating a live key replaces its expiry.
  cache.insertKeyValuePair("a", 6, 0);
  CHECK(cache.indexSize() == 0);
  now = 1000;
  v = cache.getValueFromKey("a");
  CHECK(v != nullptr && *v == 6);
  cache.insertKeyValuePair("b", 7, 5); // live key gets a ttl
  CHECK(cache.indexSize() == 1);
  now = 1005;
  CHECK(cache.getValueFromKey("b") == nullptr);
  CHECK(cache.size() == 1 && cache.mapSize() == 1 && cache.indexSize() == 0);
}

static void testTtlFullCacheDropsExpiredFirst()
{
  long long now = 0;
  TestTtlLRU<std::string, int> cache(3);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("old", 1);          // LRU, no ttl
  cache.insertKeyValuePair("short", 2, 5);
  cache.insertKeyValuePair("live", 3);
  now = 5;
  cache.insertKeyValuePair("new", 4);          // drops "short", keeps "old"
  CHECK(cache.size() == 3);
  CHECK(cache.getStats().expirations == 1);
  CHECK(cache.getStats().evictions == 0);
  CHECK(cache.getValueFromKey("old") != nullptr);
  CHECK(cache.getValueFromKey("short") == nullptr);
  // Nothing expired now: the LRU entry ("live") is evicted.
  cache.insertKeyValuePair("newer", 5);
  CHECK(cache.size() == 3 && cache.mapSize() == 3);
  CHECK(cache.getStats().evictions == 1);
  CHECK(cache.getValueFromKey("live") == nullptr);
}

static void testTtlMostRecentKey()
{
  long long now = 0;
  LRUCache<std::string, int> cache(3);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("a", 1);
  cache.insertKeyValuePair("b", 2, 10);
  CHECK(cache.getMostRecentKey() == "b");
  now = 10;
  CHECK(cache.getMostRecentKey() == "a"); // skips the expired tail
  CHECK(cache.getStats().expirations == 1);

  LRUCache<std::string, int> all(3, 5);
  all.setClock([&now]() { return now; });
  all.insertKeyValuePair("x", 1);
  all.insertKeyValuePair("y", 2);
  now = 15;
  bool thrown = false;
  try { all.getMostRecentKey(); }
  catch (const std::out_of_range &) { thrown = true; }
  CHECK(thrown);
  CHECK(all.getStats().expirations == 2);
}

static void testStatsAndReset()
{
  long long now = 0;
  LRUCache<std::string, int> cache(2);
  cache.setClock([&now]() { return now; });
  CacheStats s = cache.getStats();
  CHECK(s.hits == 0 && s.misses == 0 && s.evictions == 0 && s.expirations == 0);
  cache.insertKeyValuePair("a", 1);
  cache.insertKeyValuePair("b", 2);
  cache.insertKeyValuePair("c", 3);  // evicts "a"
  cache.getValueFromKey("b");        // hit
  cache.getValueFromKey("a");        // miss
  cache.insertKeyValuePair("d", 4, 1);  // evicts "c"
  now = 1;
  CHECK(cache.removeExpired() == 1);
  CHECK(cache.removeExpired() == 0);
  s = cache.getStats();
  CHECK(s.hits == 1 && s.misses == 1 && s.evictions == 2 && s.expirations == 1);
  cache.resetStats();
  s = cache.getStats();
  CHECK(s.hits == 0 && s.misses == 0 && s.evictions == 0 && s.expirations == 0);
  CHECK(cache.getValueFromKey("b") != nullptr);
  CHECK(cache.getStats().hits == 1);
}

static void testTtlFIFO()
{
  long long now = 0;
  TestTtlFIFO<std::string, int> cache(3, 10);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("a", 1, 0);   // never expires, oldest
  cache.insertKeyValuePair("b", 2);      // expires at 10
  cache.insertKeyValuePair("c", 3, 20);  // expires at 20
  CHECK(cache.getValueFromKey("a") != nullptr); // does not refresh "a"
  now = 10;
  CHECK(cache.getValueFromKey("b") == nullptr);
  CHECK(cache.getStats().expirations == 1 && cache.getStats().misses == 1);
  cache.insertKeyValuePair("d", 4, 0);
  cache.insertKeyValuePair("e", 5, 0);   // full, nothing expired: evicts "a"
  CHECK(cache.getStats().evictions == 1);
  CHECK(cache.getValueFromKey("a") == nullptr);
  now = 20;
  cache.insertKeyValuePair("f", 6, 0);   // full: drops "c" instead of "d"
  CHECK(cache.getStats().evictions == 1);
  CHECK(cache.getStats().expirations == 2);
  CHECK(cache.getValueFromKey("d") != nullptr);
  CHECK(cache.getMostRecentKey() == "f");
  CHECK(cache.size() == 3 && cache.mapSize() == 3 && cache.indexSize() == 0);
}

static void testNegativeTtl()
{
  bool thrown = false;
  try { LRUCache<std::string, int> c(2, -1); }
  catch (const std::invalid_argument &) { thrown = true; }
  CHECK(thrown);
  thrown = false;
  try { FIFOCache<std::string, int> c(2, -5); }
  catch (const std::invalid_argument &) { thrown = true; }
  CHECK(thrown);
  LRUCache<std::string, int> cache(2);
  thrown = false;
  try { cache.insertKeyValuePair("a", 1, -1); }
  catch (const std::invalid_argument &) { thrown = true; }
  CHECK(thrown);
  CHECK(cache.getValueFromKey("a") == nullptr);
}

static void testTtlDestructorFreesIndexed()
{
  // Entries still in the expiry index are freed by the destructor (LeakSanitizer).
  long long now = 0;
  Cache<std::string, int> *base = new LRUCache<std::string, int>(4, 100);
  base->setClock([&now]() { return now; });
  base->insertKeyValuePair("a", 1);
  base->insertKeyValuePair("b", 2, 0);
  base->insertKeyValuePair("c", 3, 7);
  delete base;
}

static void testNoTtlLookupDoesNotCallClock()
{
  int calls = 0;
  LRUCache<std::string, int> cache(3);
  cache.setClock([&calls]() { ++calls; return 5LL; });
  cache.insertKeyValuePair("a", 1);
  cache.insertKeyValuePair("b", 2, 0);
  calls = 0;
  CHECK(cache.getValueFromKey("a") != nullptr);
  CHECK(cache.getValueFromKey("b") != nullptr);
  CHECK(cache.getValueFromKey("zz") == nullptr);
  CHECK(cache.getMostRecentKey() == "b");
  CHECK(cache.removeExpired() == 0);
  CHECK(calls == 0);
}

static void testFullCacheDropsAllExpired()
{
  long long now = 0;
  TestTtlLRU<std::string, int> cache(4);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("keep", 1);
  cache.insertKeyValuePair("e1", 2, 3);
  cache.insertKeyValuePair("e2", 3, 2);
  cache.insertKeyValuePair("late", 4, 100);
  now = 3;
  cache.insertKeyValuePair("new", 5);
  CHECK(cache.size() == 3 && cache.mapSize() == 3 && cache.indexSize() == 1);
  CacheStats s = cache.getStats();
  CHECK(s.expirations == 2 && s.evictions == 0);
  CHECK(s.hits == 0 && s.misses == 0); // inserts do not count hits or misses
  CHECK(cache.getValueFromKey("keep") != nullptr);
  CHECK(cache.getValueFromKey("late") != nullptr);
  CHECK(cache.getMostRecentKey() == "late");
}

static void testUpdateLiveKeyUsesDefaultTtl()
{
  long long now = 0;
  TestTtlLRU<std::string, int> cache(2, 10);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("a", 1);       // expires at 10
  now = 8;
  cache.insertKeyValuePair("a", 2);       // live update: expires at 18
  CHECK(cache.size() == 1 && cache.indexSize() == 1);
  CHECK(cache.getStats().expirations == 0);
  now = 17;
  int *v = cache.getValueFromKey("a");
  CHECK(v != nullptr && *v == 2);
  now = 18;
  CHECK(cache.getValueFromKey("a") == nullptr);
  CHECK(cache.size() == 0 && cache.mapSize() == 0 && cache.indexSize() == 0);
}

static void testFIFOMostRecentKeyAndThrows()
{
  long long now = 0;
  FIFOCache<std::string, int> cache(3);
  cache.setClock([&now]() { return now; });
  cache.insertKeyValuePair("a", 1, 50);
  cache.insertKeyValuePair("b", 2, 10);
  CHECK(cache.getMostRecentKey() == "b");
  now = 10;
  CHECK(cache.getMostRecentKey() == "a");
  now = 50;
  bool thrown = false;
  try { cache.getMostRecentKey(); }
  catch (const std::out_of_range &) { thrown = true; }
  CHECK(thrown);
  CHECK(cache.getStats().expirations == 2);
  thrown = false;
  try { cache.insertKeyValuePair("c", 1, -3); }
  catch (const std::invalid_argument &) { thrown = true; }
  CHECK(thrown);
}

int main()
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
  testTtlDefaultAndPerInsert();
  testTtlExpiredLookupCounters();
  testTtlReinsertExpired();
  testTtlFullCacheDropsExpiredFirst();
  testTtlMostRecentKey();
  testStatsAndReset();
  testTtlFIFO();
  testNegativeTtl();
  testTtlDestructorFreesIndexed();
  testNoTtlLookupDoesNotCallClock();
  testFullCacheDropsAllExpired();
  testUpdateLiveKeyUsesDefaultTtl();
  testFIFOMostRecentKeyAndThrows();

  if (failures)
  {
    std::cerr << failures << " of " << checks << " checks failed\n";
    return 1;
  }
  std::cout << "All " << checks << " checks passed\n";
  return 0;
}
