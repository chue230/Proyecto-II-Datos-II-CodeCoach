#pragma once
#include <cstddef> // size_t

// Nodo genérico de lista enlazada simple
template<typename T>
struct ListNode {
    T value;
    ListNode* next;

    explicit ListNode(const T& v)
        : value(v), next(nullptr) {}
};

// Lista enlazada simple genérica
template<typename T>
class LinkedList {
public:
    ListNode<T>* head;
    ListNode<T>* tail;
    std::size_t size_;

    LinkedList()
        : head(nullptr), tail(nullptr), size_(0) {}

    ~LinkedList() {
        clear();
    }

    // Copia profunda
    LinkedList(const LinkedList& other)
        : head(nullptr), tail(nullptr), size_(0) {
        for (ListNode<T>* n = other.head; n != nullptr; n = n->next) {
            push_back(n->value);
        }
    }

    LinkedList& operator=(const LinkedList& other) {
        if (this != &other) {
            clear();
            for (ListNode<T>* n = other.head; n != nullptr; n = n->next) {
                push_back(n->value);
            }
        }
        return *this;
    }

    // Movimiento
    LinkedList(LinkedList&& other) noexcept
        : head(other.head), tail(other.tail), size_(other.size_) {
        other.head = nullptr;
        other.tail = nullptr;
        other.size_ = 0;
    }

    LinkedList& operator=(LinkedList&& other) noexcept {
        if (this != &other) {
            clear();
            head = other.head;
            tail = other.tail;
            size_ = other.size_;
            other.head = nullptr;
            other.tail = nullptr;
            other.size_ = 0;
        }
        return *this;
    }

    bool empty() const { return head == nullptr; }
    std::size_t size() const { return size_; }

    void clear() {
        ListNode<T>* n = head;
        while (n) {
            ListNode<T>* tmp = n->next;
            delete n;
            n = tmp;
        }
        head = nullptr;
        tail = nullptr;
        size_ = 0;
    }

    void push_back(const T& v) {
        ListNode<T>* n = new ListNode<T>(v);
        if (!head) {
            head = tail = n;
        } else {
            tail->next = n;
            tail = n;
        }
        ++size_;
    }
};
