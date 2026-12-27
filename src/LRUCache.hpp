#ifndef LRUCACHE_HPP
#define LRUCACHE_HPP

#include "SimpleList.hpp"
#include <unordered_map>
#include <map>
#include <stdexcept>
#include <functional>
#include <chrono>
#include <climits>
#include <cstddef>

struct CacheStats
{
  unsigned long long hits, misses, evictions, expirations;
};

template <class KeyType, class DataType>
class Cache
{
  protected:
    typedef Node<KeyType, DataType> NodeType;
    typedef std::multimap<long long, NodeType*> ExpiryIndex;
    std::unordered_map<KeyType, NodeType*> hashMap;
    DLList<KeyType, DataType> queue; 
    // Entries with a TTL, ordered by expiry time.
    ExpiryIndex expiryIndex;
    int maxSize;
    long long defaultTtl;
    CacheStats stats;
    std::function<long long()> clock;
    virtual void insertCriteria() = 0;
    virtual void cacheCriteria(KeyType operatedKey) = 0;

    static long long steadyNowMs()
    {
      return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    static void checkTtl(long long ttlMs)
    {
      if (ttlMs < 0)
        throw std::invalid_argument("Cache: ttlMs must not be negative");
    }
    // Sets the expiry of a node from now and indexes it; ttl 0 never expires.
    void setExpiry(NodeType * node, long long ttlMs)
    {
      if (node -> expiresAt != 0)
      {
        expiryIndex.erase(node -> expiryPos);
        node -> expiresAt = 0;
      }
      if (ttlMs == 0)
        return;
      long long now = clock();
      long long expiresAt = (now > LLONG_MAX - ttlMs) ? LLONG_MAX : now + ttlMs;
      if (expiresAt == 0) // 0 is reserved for "never expires"
        expiresAt = 1;
      node -> expiresAt = expiresAt;
      node -> expiryPos = expiryIndex.insert(std::make_pair(expiresAt, node));
    }
    // Removes a node from the index, the hash map and the list, and frees it.
    void removeNode(NodeType * node)
    {
      if (node -> expiresAt != 0)
        expiryIndex.erase(node -> expiryPos);
      hashMap.erase(node -> key);
      queue.erase(node);
    }
    // Evicts the oldest entries (list head) while the cache is over its size.
    void evictWhileOverSize()
    {
      while (queue.getSize() > maxSize)
      {
        removeNode(queue.getHead());
        stats.evictions++;
      }
    }
  public:
    // Throws std::invalid_argument when cacheSize < 1 or defaultTtlMs < 0.
    Cache(int cacheSize, long long defaultTtlMs = 0)
    {
      if (cacheSize < 1)
        throw std::invalid_argument("Cache: cacheSize must be at least 1");
      checkTtl(defaultTtlMs);
      maxSize = cacheSize;
      defaultTtl = defaultTtlMs;
      stats = CacheStats();
      clock = &Cache::steadyNowMs;
    }
    Cache(const Cache &) = delete;
    Cache & operator=(const Cache &) = delete;
    virtual ~Cache() {}
    void insertKeyValuePair(KeyType newKey, DataType newData)
    {
      insertKeyValuePair(newKey, newData, defaultTtl);
    }
    // ttlMs 0 means the entry never expires. Throws std::invalid_argument when ttlMs < 0.
    void insertKeyValuePair(KeyType newKey, DataType newData, long long ttlMs)
    {
      checkTtl(ttlMs);
      typename std::unordered_map<KeyType, NodeType*>::iterator found = hashMap.find(newKey);
      if (found != hashMap.end())
      {
        NodeType * node = found -> second;
        if (node -> expiresAt != 0 && clock() >= node -> expiresAt)
        {
          removeNode(node);
          stats.expirations++;
        }
        else
        {
          node -> data = newData;
          setExpiry(node, ttlMs);
          cacheCriteria(newKey);
          return;
        }
      }
      if (queue.getSize() >= maxSize)
        removeExpired();
      NodeType *newNode = new NodeType(newKey, newData);
      hashMap[newKey] = newNode;
      queue.insert(newNode);
      setExpiry(newNode, ttlMs);
      insertCriteria();
    }
    // Returns a pointer to the value of the key, or nullptr if it is missing
    // or expired. The pointer stays valid until the key is evicted or
    // expires or the cache is destroyed; updating the value or using the
    // key again does not invalidate it.
    DataType * getValueFromKey(KeyType keyToSearch)
    {
      typename std::unordered_map<KeyType, NodeType*>::iterator found = hashMap.find(keyToSearch);
      if (found == hashMap.end())
      {
        stats.misses++;
        return nullptr;
      }
      NodeType * node = found -> second;
      if (node -> expiresAt != 0 && clock() >= node -> expiresAt)
      {
        removeNode(node);
        stats.expirations++;
        stats.misses++;
        return nullptr;
      }
      stats.hits++;
      cacheCriteria(keyToSearch);
      return &(node -> data);
    }
    // Never returns an expired key.
    // Throws std::out_of_range when the cache is empty.
    KeyType getMostRecentKey()
    {
      if (!expiryIndex.empty())
        removeExpired();
      if (queue.getTail() == nullptr)
        throw std::out_of_range("Cache: getMostRecentKey on an empty cache");
      return queue.getTail() -> key;
    }
    // Removes all expired entries in O(k log n) and returns how many.
    std::size_t removeExpired()
    {
      if (expiryIndex.empty())
        return 0;
      long long now = clock();
      std::size_t removed = 0;
      while (!expiryIndex.empty() && expiryIndex.begin() -> first <= now)
      {
        removeNode(expiryIndex.begin() -> second);
        stats.expirations++;
        removed++;
      }
      return removed;
    }
    CacheStats getStats() const
    {
      return stats;
    }
    void resetStats()
    {
      stats = CacheStats();
    }
    // Replaces the clock; it must return milliseconds and never go backwards.
    // Throws std::invalid_argument for an empty function.
    void setClock(std::function<long long()> nowMs)
    {
      if (!nowMs)
        throw std::invalid_argument("Cache: setClock needs a callable clock");
      clock = nowMs;
    }
    void debugFunc()
    {
      queue.debugPrint();
    }
};

template <class KeyType, class DataType>
class LRUCache : public Cache<KeyType, DataType>
{
  void insertCriteria()
  {
    Cache<KeyType, DataType>::evictWhileOverSize();
  }
  void cacheCriteria(KeyType operatedKey)
  {
    Node<KeyType, DataType> * searchedNode = Cache<KeyType, DataType>::hashMap[operatedKey];
    Cache<KeyType, DataType>::queue.moveToBack(searchedNode);
  }
  public: 
    LRUCache(int cacheSize, long long defaultTtlMs = 0) : Cache<KeyType, DataType>(cacheSize, defaultTtlMs) {}

};

template <class KeyType, class DataType>
class FIFOCache : public Cache<KeyType, DataType>
{
  void insertCriteria() // Same insert criteria as the other one.
  {
    Cache<KeyType, DataType>::evictWhileOverSize();
  }
  void cacheCriteria(KeyType)
  {
    return; // No cache criteria.
  }
  public:
    FIFOCache(int cacheSize, long long defaultTtlMs = 0) : Cache<KeyType, DataType>(cacheSize, defaultTtlMs) {}
};

#endif // LRUCACHE_HPP
