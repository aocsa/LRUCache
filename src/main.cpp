#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include "LRUCache.hpp"
#include "EnvConfig.hpp"

typedef LRUCache<std::string, int> DemoCache;

static void printMostRecentKey(DemoCache &cache)
{
  std::cout << "The most recently used key was: ";
  try
  {
    std::cout << cache.getMostRecentKey() << "\n";
  }
  catch (const std::out_of_range &)
  {
    std::cout << "none\n";
  }
}

static void printValue(DemoCache &cache, const std::string &key)
{
  std::cout << "The value from key '" << key << "' is: ";
  int *value = cache.getValueFromKey(key);
  if (value != nullptr)
    std::cout << *value << "\n";
  else
    std::cout << "not found\n";
}

int main()
{
  long long size = 0;
  long long ttl = 0;
  try
  {
    size = readEnvSetting("LRUCACHE_SIZE", 3, 1, 1000000);
    ttl = readEnvSetting("LRUCACHE_TTL_MS", 0, 0, 86400000);
  }
  catch (const std::exception &e)
  {
    std::cerr << "error: " << e.what() << "\n";
    return 1;
  }

  std::unique_ptr<DemoCache> sampleCache(new DemoCache(static_cast<int>(size), ttl));

  sampleCache -> insertKeyValuePair("b",2);
  sampleCache -> insertKeyValuePair("a",1);
  sampleCache -> insertKeyValuePair("c",3);
  printMostRecentKey(*sampleCache);
  printValue(*sampleCache, "a");
  printMostRecentKey(*sampleCache);
  sampleCache -> insertKeyValuePair("d",4);
  std::cout << "The value from key 'b' is: \n";
  sampleCache -> getValueFromKey("b");
  sampleCache -> insertKeyValuePair("a",5);
  printValue(*sampleCache, "a");
  return 0;
}
