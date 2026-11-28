// plan_registry.cpp - Modules 5 and 6 (Member 3)
// Owns every assigned picking plan (one plan per order), as a linked
// list. The registry lives in main(), so a plan survives while the user
// moves between menus and is freed exactly once at the end.
//   add            : the confirmed plan is handed over (registry owns it)
//   removeByOrder  : used when the execution is finished, when an
//                    assignment is cancelled and when an order is cancelled
#include "plan_registry.h"
#include <iostream>
using namespace std;

PlanRegistry::PlanRegistry() : head(nullptr), count(0) {}

// Delete every plan and every list node.
PlanRegistry::~PlanRegistry() {
    while (head != nullptr) {
        PlanNode* old = head;
        head = head->next;
        delete old->plan;
        delete old;
    }
    count = 0;
}

// Take ownership of a plan. Refused (and NOT deleted) when the plan is
// null, has no order ID, or the order already has a plan.
bool PlanRegistry::add(PickingPlan* p) {
    if (p == nullptr) {
        return false;
    }
    if (p->orderId.empty()) {
        cout << "Cannot register a plan without an order ID.\n";
        return false;
    }
    if (findByOrder(p->orderId) != nullptr) {
        cout << "Order " << p->orderId << " already has a picking plan.\n";
        return false;
    }
    PlanNode* node = new PlanNode;
    node->plan = p;
    node->next = nullptr;
    // append at the END so the list keeps the order of assignment
    if (head == nullptr) {
        head = node;
    }
    else {
        PlanNode* last = head;
        while (last->next != nullptr) last = last->next;
        last->next = node;
    }
    count++;
    return true;
}

// The plan of one order (nullptr if the order has none).
PickingPlan* PlanRegistry::findByOrder(const string& orderId) const {
    for (PlanNode* n = head; n != nullptr; n = n->next) {
        if (n->plan->orderId == orderId) return n->plan;
    }
    return nullptr;
}

// Unlink AND delete the plan of one order (false if there is none).
bool PlanRegistry::removeByOrder(const string& orderId) {
    PlanNode* prev = nullptr;
    PlanNode* cur = head;
    while (cur != nullptr && cur->plan->orderId != orderId) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == nullptr) return false;
    if (prev == nullptr) {
        head = cur->next;               // removing the first node
    }
    else {
        prev->next = cur->next;
    }
    delete cur->plan;
    delete cur;
    count--;
    return true;
}

int PlanRegistry::size() const {
    return count;
}

// Lets other code walk the list from the first node.
PlanNode* PlanRegistry::firstNode() const {
    return head;
}

// One line per plan: order, robot and how many trips are executed.
void PlanRegistry::displayAll() const {
    cout << "\n===== Assigned picking plans (" << count << ") =====\n";
    if (head == nullptr) {
        cout << "(no plan is waiting)\n";
        return;
    }
    for (PlanNode* n = head; n != nullptr; n = n->next) {
        const PickingPlan* p = n->plan;
        int done = 0;
        for (const Trip* t = p->trips; t != nullptr; t = t->next) {
            if (t->done) done++;
        }
        cout << "  Order " << p->orderId << " | Robot " << p->robotId
            << " | trips done " << done << "/" << p->tripCount;
        if (p->partial) cout << " | partial plan";
        cout << "\n";
    }
}
