#ifndef LRUCACHE_HPP
#define LRUCACHE_HPP

#include "SimpleList.hpp"
#include <unordered_map>
#include <stdexcept>

template <class KeyType, class DataType>
class Cache
{
  protected:
    std::unordered_map<KeyType, Node<KeyType, DataType>*> hashMap;
    DLList<KeyType, DataType> queue; 
    int maxSize;
    virtual void insertCriteria() = 0;
    virtual void cacheCriteria(KeyType operatedKey) = 0;
  public:
    // Throws std::invalid_argument when cacheSize < 1.
    Cache(int cacheSize)
    {
      if (cacheSize < 1)
        throw std::invalid_argument("Cache: cacheSize must be at least 1");
      maxSize = cacheSize;
    }
    Cache(const Cache &) = delete;
    Cache & operator=(const Cache &) = delete;
    virtual ~Cache() {}
    void insertKeyValuePair(KeyType newKey, DataType newData)
    {
      typename std::unordered_map<KeyType, Node<KeyType, DataType>*>::iterator found = hashMap.find(newKey);
      if (found != hashMap.end())
      {
        found -> second -> data = newData;
        cacheCriteria(newKey);
      }
      else
      {
        Node<KeyType, DataType> *newNode = new Node<KeyType, DataType>(newKey, newData);
        hashMap[newKey] = newNode;
        queue.insert(newNode);
        insertCriteria();
      }
    }
    // Returns a pointer to the value of the key, or nullptr if it is missing.
    // The pointer stays valid until the key is evicted or the cache is
    // destroyed; updating the value or using the key again does not
    // invalidate it.
    DataType * getValueFromKey(KeyType keyToSearch)
    {
      typename std::unordered_map<KeyType, Node<KeyType, DataType>*>::iterator found = hashMap.find(keyToSearch);
      if (found == hashMap.end())
      {
        return nullptr;
      }
      else
      {
        cacheCriteria(keyToSearch);
        return &(found -> second -> data);
      }
    }
    // Throws std::out_of_range when the cache is empty.
    KeyType getMostRecentKey()
    {
      if (queue.getTail() == nullptr)
        throw std::out_of_range("Cache: getMostRecentKey on an empty cache");
      return queue.getTail() -> key;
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
    while (Cache<KeyType, DataType>::queue.getSize() > Cache<KeyType, DataType>::maxSize)
    {
      KeyType keyToDelete = Cache<KeyType, DataType>::queue.getHead() -> key;
      Cache<KeyType, DataType>::queue.popFront();
      Cache<KeyType, DataType>::hashMap.erase(keyToDelete);
    } 
  }
  void cacheCriteria(KeyType operatedKey)
  {
    Node<KeyType, DataType> * searchedNode = Cache<KeyType, DataType>::hashMap[operatedKey];
    Cache<KeyType, DataType>::queue.moveToBack(searchedNode);
  }
  public: 
    LRUCache(int cacheSize) : Cache<KeyType, DataType>(cacheSize) {}

};

template <class KeyType, class DataType>
class FIFOCache : public Cache<KeyType, DataType>
{
  void insertCriteria() // Same insert criteria as the other one.
  {
    while (Cache<KeyType, DataType>::queue.getSize() > Cache<KeyType, DataType>::maxSize)
    {
      KeyType keyToDelete = Cache<KeyType, DataType>::queue.getHead() -> key;
      Cache<KeyType, DataType>::queue.popFront();
      Cache<KeyType, DataType>::hashMap.erase(keyToDelete);
    } 
  }
  void cacheCriteria(KeyType)
  {
    return; // No cache criteria.
  }
  public:
    FIFOCache(int cacheSize) : Cache<KeyType, DataType>(cacheSize) {}
};

#endif // LRUCACHE_HPP
