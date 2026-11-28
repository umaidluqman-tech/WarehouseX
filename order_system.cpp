// order_system.cpp - Module 3 (Member 2)
// Owns the main list of ALL orders and the first-come-first-served
// queue of the pending ones. Cancelling an order also gives back its
// reserved stock, its picking plan and its robot, so this file talks
// to the ProductTree, PlanRegistry and RobotList.
#include "order_system.h"
#include "utils.h"
#include <iostream>
#include <fstream>
using std::cout;
using std::ifstream;
using std::getline;

// ---------------------------------------------------------------
// Small private helpers (static = only visible inside this file)
// ---------------------------------------------------------------

// Same message style as the loaders of the other modules.
static void printRejected(const string& file, int lineNo,
    const string& reason) {
    cout << "  [" << file << " line " << lineNo << "] REJECTED: "
        << reason << "\n";
}

// Takes the next piece of 'text' that is separated by ';'.
// 'pos' remembers where to continue. Empty pieces are skipped, so a
// trailing ';' does no harm. False when there is no piece left.
static bool nextPiece(const string& text, size_t& pos, string& piece) {
    while (pos <= text.size()) {
        size_t semi = text.find(';', pos);
        string raw;
        if (semi == string::npos) {
            raw = text.substr(pos);
            pos = text.size() + 1;              // nothing left after this
        }
        else {
            raw = text.substr(pos, semi - pos);
            pos = semi + 1;
        }
        raw = trim(raw);
        if (!raw.empty()) {
            piece = raw;
            return true;
        }
    }
    return false;
}

// Splits "P01:5" into a product id and a quantity.
// Returns "" when it is fine, otherwise the reason.
static string parseItem(const string& piece, string& productId, int& qty) {
    string parts[3];
    int n = splitLine(piece, ':', parts, 3);
    if (n != 2) {
        return "item '" + piece + "' must look like ProductID:quantity";
    }
    productId = toUpperCase(parts[0]);
    if (productId.empty()) {
        return "item '" + piece + "' has no product ID";
    }
    if (!parseInt(parts[1], qty)) {
        return "quantity '" + parts[1] + "' is not a whole number";
    }
    if (qty <= 0) {
        return "quantity must be greater than 0 (item '" + piece + "')";
    }
    return "";
}

// Checks the whole item text of one line BEFORE anything is created,
// so a bad line is skipped as a whole.
// Returns "" when every item is fine, otherwise the first reason.
static string itemsProblem(const string& text, const ProductTree& tree) {
    size_t pos = 0;
    string piece;
    int count = 0;
    while (nextPiece(text, pos, piece)) {
        string productId;
        int qty = 0;
        string reason = parseItem(piece, productId, qty);
        if (!reason.empty()) return reason;
        if (tree.searchProduct(productId) == nullptr) {
            return "product " + productId + " does not exist";
        }
        count++;
    }
    if (count == 0) return "the order has no items";
    return "";
}

// ===============================================================
// Construction / destruction
// ===============================================================

OrderSystem::OrderSystem() : head(nullptr) {}

OrderSystem::~OrderSystem() {
    clearAll();
}

// Delete every order of the main list. The queue only holds pointers
// to these orders and deletes its own nodes by itself.
void OrderSystem::clearAll() {
    while (head != nullptr) {
        Order* old = head;
        head = head->next;
        delete old;
    }
}

// ===============================================================
// Loading and creating orders
// ===============================================================

// orders.txt  ->  OrderID,CustomerID,P01:5;P03:4
// A bad line is skipped as a whole. Good orders are added to the
// main list and enqueued in FILE ORDER.
bool OrderSystem::loadOrders(const string& file, const ProductTree& t) {
    ifstream in(file.c_str());
    if (!in) {
        cout << "Error: cannot open " << file << ".\n";
        return false;
    }
    int lineNo = 0, loaded = 0, rejected = 0;
    string line;
    while (getline(in, line)) {
        lineNo++;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        string parts[MAX_PARTS];
        int n = splitLine(line, ',', parts, MAX_PARTS);
        string reason = "";
        string orderId = toUpperCase(parts[0]);
        string custId = toUpperCase(parts[1]);

        if (n != 3) {
            reason = "expected 3 fields (OrderID,CustomerID,items) but "
                "found " + std::to_string(n);
        }
        else if (!isValidId(orderId, "O")) {
            reason = "invalid order ID '" + parts[0] +
                "' (must be O + digits)";
        }
        else if (!isValidId(custId, "CU")) {
            reason = "invalid customer ID '" + parts[1] +
                "' (must be CU + digits)";
        }
        else if (idExists(orderId)) {
            reason = "duplicate order ID " + orderId;
        }
        else {
            reason = itemsProblem(parts[2], t);
        }

        if (!reason.empty()) {
            printRejected(file, lineNo, reason);
            rejected++;
            continue;
        }

        // Everything is valid: create the order and its items
        Order* order = new Order(orderId, custId);
        bool itemsAdded = true;
        string failedProduct;
        size_t pos = 0;
        string piece;
        while (nextPiece(parts[2], pos, piece)) {
            string productId;
            int qty = 0;
            parseItem(piece, productId, qty);
            if (!order->addItem(productId, qty, t)) {
                itemsAdded = false;
                failedProduct = productId;
                break;
            }
        }
        if (!itemsAdded) {
            delete order;
            reason = "combined quantity for product " + failedProduct +
                " exceeds the supported quantity range";
            printRejected(file, lineNo, reason);
            rejected++;
            continue;
        }
        // append at the END of the main list (keeps file order)
        if (head == nullptr) {
            head = order;
        }
        else {
            Order* last = head;
            while (last->next != nullptr) last = last->next;
            last->next = order;
        }
        queue.enqueue(order);                       // FCFS: file order
        loaded++;
    }
    cout << file << ": " << loaded << " order(s) loaded, "
        << rejected << " line(s) rejected.\n";
    return true;
}

// New empty order. It is Pending but NOT queued yet, because an
// order without items must not be processed.
bool OrderSystem::addOrder(const string& orderId, const string& custId) {
    if (!isValidId(orderId, "O")) {
        cout << "Cannot add order: ID '" << orderId
            << "' must be 'O' followed by digits.\n";
        return false;
    }
    if (!isValidId(custId, "CU")) {
        cout << "Cannot add order: customer ID '" << custId
            << "' must be 'CU' followed by digits.\n";
        return false;
    }
    if (idExists(orderId)) {
        cout << "Cannot add order: order " << orderId
            << " already exists.\n";
        return false;
    }
    Order* order = new Order(orderId, custId);
    if (head == nullptr) {
        head = order;
    }
    else {
        Order* last = head;
        while (last->next != nullptr) last = last->next;
        last->next = order;
    }
    return true;
}

// Add one item to an order (the menu calls this once per product).
bool OrderSystem::addItemToOrder(const string& orderId,
    const string& productId, int qty,
    const ProductTree& t) {
    Order* order = findOrder(orderId);
    if (order == nullptr) {
        cout << "Cannot add item: order " << orderId
            << " does not exist.\n";
        return false;
    }
    return order->addItem(productId, qty, t);       // prints its reason
}

// Search an order by ID (compareIds, like every other ID).
Order* OrderSystem::findOrder(const string& orderId) const {
    for (Order* o = head; o != nullptr; o = o->next) {
        if (compareIds(o->id, orderId) == 0) return o;
    }
    return nullptr;
}

// Is the ID already used by an order?
bool OrderSystem::idExists(const string& orderId) const {
    return findOrder(orderId) != nullptr;
}

// ===============================================================
// The pending queue
// ===============================================================

// Put one Pending order at the REAR of the queue.
bool OrderSystem::enqueuePending(const string& orderId) {
    Order* order = findOrder(orderId);
    if (order == nullptr) {
        cout << "Cannot enqueue: order " << orderId << " does not exist.\n";
        return false;
    }
    if (order->status != ORD_PENDING) {
        cout << "Cannot enqueue: order " << order->id << " is "
            << orderStatusToString(order->status)
            << " (only Pending orders can be queued).\n";
        return false;
    }
    if (queue.contains(order->id)) {
        cout << "Order " << order->id << " is already in the queue.\n";
        return false;
    }
    if (!order->hasRemaining()) {
        cout << "Cannot enqueue: order " << order->id
            << " has no items to deliver.\n";
        return false;
    }
    queue.enqueue(order);
    return true;
}

// Op 5 for the whole list: queue every eligible Pending order.
int OrderSystem::enqueueAllPending() {
    int added = 0;
    for (Order* o = head; o != nullptr; o = o->next) {
        if (o->status == ORD_PENDING && !queue.contains(o->id) &&
            o->hasRemaining()) {
            queue.enqueue(o);
            added++;
        }
    }
    return added;
}

// Show the queue from front to rear. Nothing is removed.
void OrderSystem::displayQueue() const {
    cout << "\n===== Pending orders (front -> rear) =====\n";
    queue.display();
    cout << "Queue size: " << queue.size() << "\n";
}

// Show the front order and the queue size (peek).
void OrderSystem::peekFront() const {
    Order* front = queue.peek();
    if (front == nullptr) {
        cout << "The order queue is empty (size 0).\n";
        return;
    }
    cout << "Front of the queue (oldest pending order):\n";
    front->display();
    cout << "Queue size: " << queue.size() << "\n";
}

// Remove every cancelled order that is still sitting in the queue.
// Returns how many were removed.
int OrderSystem::purgeCancelledFromQueue() {
    int removed = 0;
    while (true) {
        string cancelledId = "";
        for (QueueNode* n = queue.frontNode(); n != nullptr; n = n->next) {
            if (n->order->status == ORD_CANCELLED) {
                cancelledId = n->order->id;
                break;
            }
        }
        if (cancelledId.empty()) break;             // none left
        queue.removeById(cancelledId);
        removed++;
    }
    return removed;
}

// ===============================================================
// Status changes and cancelling
// ===============================================================

// Change the status, but only if the transition table allows it.
bool OrderSystem::setStatus(const string& orderId, OrderStatus s) {
    Order* order = findOrder(orderId);
    if (order == nullptr) {
        cout << "Cannot change status: order " << orderId
            << " does not exist.\n";
        return false;
    }
    if (!isStatusTransitionAllowed(order->status, s)) {
        cout << "Cannot change order " << order->id << " from "
            << orderStatusToString(order->status) << " to "
            << orderStatusToString(s) << ".\n";
        return false;
    }
    if (s == ORD_COMPLETED && !order->isFullyDelivered()) {
        cout << "Cannot complete order " << order->id
            << ": not all ordered quantities have been delivered.\n";
        return false;
    }
    if (s == ORD_PARTIAL &&
        (!order->hasAnyDelivery() || order->isFullyDelivered())) {
        cout << "Cannot mark order " << order->id
            << " Partially Fulfilled unless some, but not all, items have "
            << "been delivered.\n";
        return false;
    }
    order->status = s;
    return true;
}

// Cancel an order.
//   Pending           -> leave the queue (if queued)
//   Reserved/Assigned -> only if no trip started: give back the
//                        reserved stock, delete the plan, free the robot
//   Partial/Completed/Cancelled -> refused
// Everything is checked BEFORE anything is changed.
bool OrderSystem::cancelOrder(const string& orderId, ProductTree& tree,
    RobotList& robots, PlanRegistry& plans) {
    Order* order = findOrder(orderId);
    if (order == nullptr) {
        cout << "Cannot cancel: order " << orderId << " does not exist.\n";
        return false;
    }

    if (order->status == ORD_PARTIAL || order->status == ORD_COMPLETED ||
        order->status == ORD_CANCELLED) {
        cout << "Cannot cancel order " << order->id << ": it is "
            << orderStatusToString(order->status) << ".\n";
        return false;
    }
    if (order->hasAnyDelivery()) {
        cout << "Cannot cancel order " << order->id
            << ": a delivery has already been made.\n";
        return false;
    }

    // From here on the cancellation is allowed
    queue.removeById(order->id);                    // no effect if not queued
    if (order->status == ORD_RESERVED || order->status == ORD_ASSIGNED) {
        tree.releaseOrderReservations(order->id);   // give the stock back
        plans.removeByOrder(order->id);             // delete its plan
        if (!order->assignedRobotId.empty()) {
            robots.releaseRobot(order->assignedRobotId);   // free the robot
            order->assignedRobotId = "";
        }
    }
    order->status = ORD_CANCELLED;
    return true;
}

// A Partially Fulfilled order that has no robot any more and still has
// items to deliver becomes Pending again and waits at the REAR of the
// queue. What was delivered stays delivered.
bool OrderSystem::requeueRemainder(const string& orderId) {
    Order* order = findOrder(orderId);
    if (order == nullptr) {
        cout << "Cannot requeue: order " << orderId << " does not exist.\n";
        return false;
    }
    if (order->status != ORD_PARTIAL) {
        cout << "Cannot requeue: order " << order->id << " is "
            << orderStatusToString(order->status)
            << " (it must be Partially Fulfilled).\n";
        return false;
    }
    if (!order->assignedRobotId.empty()) {
        cout << "Cannot requeue: order " << order->id
            << " still has robot " << order->assignedRobotId << ".\n";
        return false;
    }
    if (!order->hasRemaining()) {
        cout << "Cannot requeue: order " << order->id
            << " has nothing left to deliver.\n";
        return false;
    }
    order->status = ORD_PENDING;                    // Partial -> Pending
    queue.enqueue(order);                           // joins the REAR
    return true;
}

// ===============================================================
// Reports and checks
// ===============================================================

// Show the Completed orders first, then the Pending ones.
void OrderSystem::displayCompletedAndPending() const {
    cout << "\n===== Completed orders =====\n";
    int completed = 0;
    for (Order* o = head; o != nullptr; o = o->next) {
        if (o->status == ORD_COMPLETED) {
            o->display();
            completed++;
        }
    }
    if (completed == 0) cout << "(none)\n";

    cout << "\n===== Pending orders =====\n";
    int pending = 0;
    for (Order* o = head; o != nullptr; o = o->next) {
        if (o->status == ORD_PENDING) {
            o->display();
            if (queue.contains(o->id)) cout << "   [waiting in the queue]\n";
            else cout << "   [not queued yet]\n";
            pending++;
        }
    }
    if (pending == 0) cout << "(none)\n";
}

// Is this product inside any order that is not Completed or
// Cancelled? (The inventory menu uses it to refuse deleting a product.)
bool OrderSystem::productInUse(const string& productId) const {
    for (Order* o = head; o != nullptr; o = o->next) {
        if (o->status == ORD_COMPLETED || o->status == ORD_CANCELLED) {
            continue;
        }
        if (o->findItem(productId) != nullptr) return true;
    }
    return false;
}