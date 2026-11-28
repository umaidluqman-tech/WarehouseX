// order_queue.cpp - Module 3 (Member 2)
// First-come-first-served queue of PENDING orders, written as a
// singly linked list with a front pointer and a rear pointer.
// The queue only points at the orders; the orders themselves live in
// the main list of OrderSystem, so this file never deletes an Order.
#include "order_queue.h"
#include <iostream>
using namespace std;

OrderQueue::OrderQueue() : front(nullptr), rear(nullptr), count(0) {}

// Delete the queue nodes only (NOT the orders).
OrderQueue::~OrderQueue() {
    while (front != nullptr) {
        QueueNode* old = front;
        front = front->next;
        delete old;
    }
    rear = nullptr;
    count = 0;
}

// Add an order at the REAR (the newest order waits last).
void OrderQueue::enqueue(Order* o) {
    if (o == nullptr) return;
    QueueNode* node = new QueueNode;
    node->order = o;
    node->next = nullptr;
    if (rear == nullptr) {      // queue was empty
        front = node;
    }
    else {
        rear->next = node;
    }
    rear = node;
    count++;
}

// Add an order at the FRONT (used when an assignment is cancelled,
// so the order is processed first again).
void OrderQueue::enqueueFront(Order* o) {
    if (o == nullptr) return;
    QueueNode* node = new QueueNode;
    node->order = o;
    node->next = front;
    front = node;
    if (rear == nullptr) {      // queue was empty
        rear = node;
    }
    count++;
}

// Remove the front order and return it (nullptr if the queue is
// empty). The Order itself is NOT deleted.
Order* OrderQueue::dequeue() {
    if (front == nullptr) return nullptr;
    QueueNode* old = front;
    Order* o = old->order;
    front = front->next;
    if (front == nullptr) {     // queue became empty
        rear = nullptr;
    }
    delete old;
    count--;
    return o;
}

// Look at the front order without removing it.
Order* OrderQueue::peek() const {
    return (front == nullptr) ? nullptr : front->order;
}

// Remove an order from ANYWHERE in the queue (linear scan, O(n)).
// If the last node is removed, rear moves back to its predecessor.
bool OrderQueue::removeById(const string& orderId) {
    QueueNode* prev = nullptr;
    QueueNode* cur = front;
    while (cur != nullptr && cur->order->id != orderId) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == nullptr) return false;       // not in the queue

    if (prev == nullptr) {
        front = cur->next;                  // removing the first node
    }
    else {
        prev->next = cur->next;
    }
    if (cur == rear) {
        rear = prev;                        // removing the last node
    }
    delete cur;
    count--;
    return true;
}

// Is this order waiting in the queue?
bool OrderQueue::contains(const string& orderId) const {
    for (QueueNode* n = front; n != nullptr; n = n->next) {
        if (n->order->id == orderId) return true;
    }
    return false;
}

int OrderQueue::size() const {
    return count;
}

bool OrderQueue::isEmpty() const {
    return front == nullptr;
}

// Lets Module 5 walk the queue from front to rear WITHOUT removing
// anything (skipped orders keep their place).
QueueNode* OrderQueue::frontNode() const {
    return front;
}

// Print the queue from front to rear. Nothing is removed.
void OrderQueue::display() const {
    if (front == nullptr) {
        cout << "The order queue is empty.\n";
        return;
    }
    int position = 1;
    for (QueueNode* n = front; n != nullptr; n = n->next) {
        const Order* o = n->order;
        cout << "  " << position << ". " << o->id << " ("
            << o->customerId << "): ";
        for (OrderItem* it = o->items; it != nullptr; it = it->next) {
            cout << it->productId << " x" << it->qty;
            if (it->next != nullptr) cout << ", ";
        }
        if (o->items == nullptr) cout << "(no items)";
        if (n == front) cout << "   <- front";
        if (n == rear) cout << "   <- rear";
        cout << "\n";
        position++;
    }
}
