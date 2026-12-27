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

  if (failures)
  {
    std::cerr << failures << " of " << checks << " checks failed\n";
    return 1;
  }
  std::cout << "All " << checks << " checks passed\n";
  return 0;
}
