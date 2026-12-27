#ifndef SIMPLELIST_HPP
#define SIMPLELIST_HPP

#include <iostream>
#include "Node.hpp"

// Doubly linked list that owns its nodes: every node passed to insert is
// deleted by popFront, erase or the destructor.
template <class KeyType, class DataType>
class DLList
{
  private: 
    Node<KeyType, DataType> * head = nullptr;
    Node<KeyType, DataType> * tail = nullptr;
    int size = 0;

    // Unlinks a node of this list without freeing it.
    void unlink(Node<KeyType, DataType> * node)
    {
      if (node -> prev)
        node -> prev -> next = node -> next;
      else
        head = node -> next;
      if (node -> next)
        node -> next -> prev = node -> prev;
      else
        tail = node -> prev;
      node -> prev = nullptr;
      node -> next = nullptr;
      size--;
    }
  public:
    DLList() {}
    DLList(const DLList &) = delete;
    DLList & operator=(const DLList &) = delete;
    ~DLList()
    {
      while (head != nullptr)
        popFront();
    }
    void insert(Node<KeyType, DataType> * newNode)
    {
      newNode -> next = nullptr;
      if(!size)
        head = newNode;
      else
        tail -> next = newNode;
      newNode -> prev = tail;
      tail = newNode;
      size++;
    }
    void popFront()
    {
      if (head == nullptr)
        return;
      erase(head);
    }
    void erase(Node<KeyType, DataType> * erasedNode)
    {
      unlink(erasedNode);
      delete erasedNode;
    }
    // Moves a node of this list to the back without allocating or freeing.
    void moveToBack(Node<KeyType, DataType> * node)
    {
      if (node == tail)
        return;
      unlink(node);
      insert(node);
    }
    int getSize()
    {
      return size;
    }
    Node<KeyType, DataType> * getHead()
    {
      return head;
    }
    Node<KeyType, DataType> * getTail()
    {
      return tail;
    }
    void debugPrint()
    {
      Node<KeyType, DataType> * tempNode = head;
      while(tempNode != nullptr)
      {
        std::cout << tempNode -> data << "\n";
        tempNode = tempNode -> next;
      }
    }
};

#endif // SIMPLELIST_HPP
