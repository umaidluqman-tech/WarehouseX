// order.cpp - Module 3 (Member 2)
// One customer order: its status and a linked list of items
// (product + ordered quantity + delivered quantity).
#include "order.h"
#include "utils.h"
#include <iostream>
#include <climits>
using namespace std;

// ===============================================================
// Allowed status changes (the table in order.h)
// ===============================================================

// Is the change "from -> to" allowed?
//   Pending   -> Reserved, Cancelled
//   Reserved  -> Assigned, Pending, Cancelled
//   Assigned  -> Partial, Completed, Pending, Cancelled
//   Partial   -> Completed, Pending        (never Cancelled)
//   Completed / Cancelled are final: nothing is allowed.
bool isStatusTransitionAllowed(OrderStatus from, OrderStatus to) {
    switch (from) {
    case ORD_PENDING:
        return to == ORD_RESERVED || to == ORD_CANCELLED;
    case ORD_RESERVED:
        return to == ORD_ASSIGNED || to == ORD_PENDING ||
            to == ORD_CANCELLED;
    case ORD_ASSIGNED:
        return to == ORD_PARTIAL || to == ORD_COMPLETED ||
            to == ORD_PENDING || to == ORD_CANCELLED;
    case ORD_PARTIAL:
        return to == ORD_COMPLETED || to == ORD_PENDING;
    case ORD_COMPLETED:
    case ORD_CANCELLED:
        return false;
    }
    return false;
}

// ===============================================================
// Order
// ===============================================================

Order::Order(const string& orderId, const string& cust)
    : id(orderId), customerId(cust), status(ORD_PENDING),
    items(nullptr), assignedRobotId(""), next(nullptr) {
}

// Free the whole item list.
Order::~Order() {
    while (items != nullptr) {
        OrderItem* old = items;
        items = items->next;
        delete old;
    }
}

// Find the item of one product (nullptr if the order has none).
// compareIds is used so "P1" and "P01" are the same product, exactly
// like in the product tree.
OrderItem* Order::findItem(const string& productId) const {
    for (OrderItem* it = items; it != nullptr; it = it->next) {
        if (compareIds(it->productId, productId) == 0) return it;
    }
    return nullptr;
}

// Add an item. The product must exist, the quantity must be positive
// and the order must still be Pending. If the product is already in
// the order the quantities are merged (one line per product).
bool Order::addItem(const string& productId, int qty,
    const ProductTree& tree) {
    if (status != ORD_PENDING) {
        cout << "Cannot add item: order " << id << " is "
            << orderStatusToString(status)
            << " (items can only be added to a Pending order).\n";
        return false;
    }
    if (qty <= 0) {
        cout << "Cannot add item: quantity must be greater than 0.\n";
        return false;
    }
    if (tree.searchProduct(productId) == nullptr) {
        cout << "Cannot add item: product " << productId
            << " does not exist.\n";
        return false;
    }

    OrderItem* existing = findItem(productId);
    if (existing != nullptr) {
        if (qty > INT_MAX - existing->qty) {        // avoid int overflow
            cout << "Cannot add item: quantity is too large.\n";
            return false;
        }
        existing->qty += qty;                       // merge
        return true;
    }

    OrderItem* fresh = new OrderItem;
    fresh->productId = productId;
    fresh->qty = qty;
    fresh->delivered = 0;
    fresh->next = nullptr;
    // append at the END so the items keep the order they were added
    if (items == nullptr) {
        items = fresh;
    }
    else {
        OrderItem* last = items;
        while (last->next != nullptr) last = last->next;
        last->next = fresh;
    }
    return true;
}

// Total weight of the whole order: sum of qty * unit weight.
// A product that is missing from the tree counts as weight 0.
double Order::totalWeight(const ProductTree& tree) const {
    double sum = 0.0;
    for (OrderItem* it = items; it != nullptr; it = it->next) {
        ProductNode* p = tree.searchProduct(it->productId);
        if (p != nullptr) sum += it->qty * p->unitWeight;
    }
    return sum;
}

// Weight that a robot still has to carry: sum of remaining * weight.
double Order::remainingWeight(const ProductTree& tree) const {
    double sum = 0.0;
    for (OrderItem* it = items; it != nullptr; it = it->next) {
        ProductNode* p = tree.searchProduct(it->productId);
        if (p != nullptr) sum += it->remaining() * p->unitWeight;
    }
    return sum;
}

// Heaviest single unit among the items that still have to be
// delivered (0 if nothing remains).
double Order::heaviestRemainingUnit(const ProductTree& tree) const {
    double heaviest = 0.0;
    for (OrderItem* it = items; it != nullptr; it = it->next) {
        if (it->remaining() <= 0) continue;
        ProductNode* p = tree.searchProduct(it->productId);
        if (p != nullptr && p->unitWeight > heaviest) {
            heaviest = p->unitWeight;
        }
    }
    return heaviest;
}

// Number of items (lines) in the order.
int Order::itemCount() const {
    int n = 0;
    for (OrderItem* it = items; it != nullptr; it = it->next) n++;
    return n;
}

// At least one item still has units to deliver.
bool Order::hasRemaining() const {
    for (OrderItem* it = items; it != nullptr; it = it->next) {
        if (it->remaining() > 0) return true;
    }
    return false;
}

// Every item is delivered completely. An order with NO items is not
// "fully delivered" (so an empty order can never become Completed).
bool Order::isFullyDelivered() const {
    if (items == nullptr) return false;
    for (OrderItem* it = items; it != nullptr; it = it->next) {
        if (it->delivered != it->qty) return false;
    }
    return true;
}

// At least one unit has already been delivered.
bool Order::hasAnyDelivery() const {
    for (OrderItem* it = items; it != nullptr; it = it->next) {
        if (it->delivered > 0) return true;
    }
    return false;
}

// Print the order and its items.
void Order::display() const {
    cout << "Order " << id << " | Customer " << customerId
        << " | Status: " << orderStatusToString(status)
        << " | Robot: "
        << (assignedRobotId.empty() ? "none" : assignedRobotId) << "\n";
    if (items == nullptr) {
        cout << "   (no items yet)\n";
        return;
    }
    for (OrderItem* it = items; it != nullptr; it = it->next) {
        cout << "   " << it->productId << " x" << it->qty
            << "  (delivered " << it->delivered
            << ", remaining " << it->remaining() << ")\n";
    }
}
