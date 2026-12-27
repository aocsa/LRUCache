#ifndef CONCURRENTCACHE_HPP
#define CONCURRENTCACHE_HPP

#include "LRUCache.hpp"
#include <exception>
#include <future>
#include <mutex>
#include <unordered_map>

// Thread-safe wrapper around LRUCache or FIFOCache.
// One mutex guards the inner cache and the table of values being computed.
// Values are always copied out: no pointer or reference into the cache is
// ever handed to a caller.
template <class K, class D, template <class, class> class Policy = LRUCache>
class ConcurrentCache
{
  private:
    class Inner : public Policy<K, D>
    {
      public:
        explicit Inner(int n) : Policy<K, D>(n) {}
        int size() { return Cache<K, D>::queue.getSize(); }
    };

    std::mutex mtx;
    Inner cache;
    // Keys whose value is being computed by getOrCompute.
    std::unordered_map<K, std::shared_future<D> > inFlight;

  public:
    // Throws std::invalid_argument when cacheSize < 1.
    explicit ConcurrentCache(int cacheSize) : cache(cacheSize) {}
    ConcurrentCache(const ConcurrentCache &) = delete;
    ConcurrentCache & operator=(const ConcurrentCache &) = delete;

    void insert(const K &key, const D &value)
    {
      std::lock_guard<std::mutex> lock(mtx);
      cache.insertKeyValuePair(key, value);
    }

    // Copies the value into out; returns false if the key is missing.
    // Does not wait for a value that is being computed.
    bool get(const K &key, D &out)
    {
      std::lock_guard<std::mutex> lock(mtx);
      D *found = cache.getValueFromKey(key);
      if (found == nullptr)
        return false;
      out = *found;
      return true;
    }

    // Throws std::out_of_range when the cache is empty.
    K mostRecentKey()
    {
      std::lock_guard<std::mutex> lock(mtx);
      return cache.getMostRecentKey();
    }

    int size()
    {
      std::lock_guard<std::mutex> lock(mtx);
      return cache.size();
    }

    // Returns the cached value, or computes it with compute() once even when
    // several threads ask for the same key. compute() runs without the lock,
    // so other keys are not blocked. If it throws, the caller and every
    // waiter get the exception and the next call computes again.
    template <class F>
    D getOrCompute(const K &key, F compute)
    {
      std::promise<D> promise;
      std::shared_future<D> waitOn;
      {
        std::lock_guard<std::mutex> lock(mtx);
        D *found = cache.getValueFromKey(key);
        if (found != nullptr)
          return *found;
        typename std::unordered_map<K, std::shared_future<D> >::iterator it = inFlight.find(key);
        if (it != inFlight.end())
          waitOn = it->second;
        else
          inFlight[key] = promise.get_future().share();
      }
      if (waitOn.valid())
        return waitOn.get(); // rethrows the exception of compute()

      try
      {
        D value = compute();
        {
          std::lock_guard<std::mutex> lock(mtx);
          cache.insertKeyValuePair(key, value);
          inFlight.erase(key);
        }
        promise.set_value(value);
        return value;
      }
      catch (...)
      {
        {
          std::lock_guard<std::mutex> lock(mtx);
          inFlight.erase(key);
        }
        promise.set_exception(std::current_exception());
        throw;
      }
    }
};

#endif // CONCURRENTCACHE_HPP
