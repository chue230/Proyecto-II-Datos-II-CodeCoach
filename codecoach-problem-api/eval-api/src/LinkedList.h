#pragma once
#include <cstddef>

// -------------------------------------------------------
// Nodo genérico para una lista enlazada simple
// -------------------------------------------------------
template <typename T>
struct ListNode {
    // Dato almacenado en este nodo
    T data;
    // Puntero al siguiente nodo (o nullptr si es el último)
    ListNode* next;

    // Constructor que copia el valor recibido
    ListNode(const T& d) : data(d), next(nullptr) {}
};

// -------------------------------------------------------
// Lista enlazada simple genérica (sólo lo que necesitamos)
// - push_back
// - size
// - acceso por índice (at)
// - limpiar memoria (clear)
// - obtener el primer nodo (head) para recorrerla
// -------------------------------------------------------
template <typename T>
class LinkedList {
public:
    // Constructor: lista vacía
    LinkedList() : head_(nullptr), tail_(nullptr), sz_(0) {}

    // Destructor: libera todos los nodos
    ~LinkedList() {
        clear();
    }

    // Constructor de copia: copia todos los elementos de otra lista
    LinkedList(const LinkedList& other) : head_(nullptr), tail_(nullptr), sz_(0) {
        for (ListNode<T>* n = other.head_; n != nullptr; n = n->next) {
            push_back(n->data);
        }
    }

    // Operador de asignación por copia
    LinkedList& operator=(const LinkedList& other) {
        if (this != &other) {
            clear();
            for (ListNode<T>* n = other.head_; n != nullptr; n = n->next) {
                push_back(n->data);
            }
        }
        return *this;
    }

    // Agrega un elemento al final de la lista
    void push_back(const T& value) {
        ListNode<T>* node = new ListNode<T>(value);
        if (!head_) {
            // Si la lista está vacía, head y tail apuntan al nuevo nodo
            head_ = tail_ = node;
        } else {
            // Si ya hay elementos, lo encadenamos al final
            tail_->next = node;
            tail_ = node;
        }
        ++sz_;
    }

    // Devuelve cuántos elementos hay en la lista
    std::size_t size() const {
        return sz_;
    }

    // Acceso de sólo lectura por índice (sin comprobaciones de rango)
    const T& at(std::size_t index) const {
        ListNode<T>* curr = head_;
        std::size_t i = 0;
        while (curr && i < index) {
            curr = curr->next;
            ++i;
        }
        // Asumimos que index es válido
        return curr->data;
    }

    // Acceso de lectura/escritura por índice (sin comprobaciones de rango)
    T& at(std::size_t index) {
        ListNode<T>* curr = head_;
        std::size_t i = 0;
        while (curr && i < index) {
            curr = curr->next;
            ++i;
        }
        // Asumimos que index es válido
        return curr->data;
    }

    // Borra todos los nodos y deja la lista vacía
    void clear() {
        ListNode<T>* curr = head_;
        while (curr) {
            ListNode<T>* next = curr->next;
            delete curr;
            curr = next;
        }
        head_ = nullptr;
        tail_ = nullptr;
        sz_ = 0;
    }

    // Devuelve el puntero al primer nodo (para poder recorrer la lista)
    ListNode<T>* head() const {
        return head_;
    }

private:
    // Puntero al primer nodo
    ListNode<T>* head_;
    // Puntero al último nodo
    ListNode<T>* tail_;
    // Cantidad de elementos en la lista
    std::size_t sz_;
};
