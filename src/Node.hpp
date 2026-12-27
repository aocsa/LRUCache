#ifndef NODE_HPP
#define NODE_HPP

#include <map>

template <class KeyType, class DataType>
struct Node
{
    KeyType key;
    DataType data; 
    Node<KeyType, DataType> * prev = nullptr; 
    Node<KeyType, DataType> * next = nullptr; 
    // Expiry time in milliseconds of the cache clock; 0 means it never expires.
    long long expiresAt = 0;
    // Position in the expiry index of the cache; only valid when expiresAt != 0.
    typename std::multimap<long long, Node<KeyType, DataType>*>::iterator expiryPos;
    Node(KeyType _key, DataType _data)
    {
      key = _key;
      data = _data;
    }
};

#endif // NODE_HPP
