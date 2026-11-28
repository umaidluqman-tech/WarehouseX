#include "rack_list.h"

bool rackReserve(RackEntry* r, const string& orderId, int qty) {
    if (r == nullptr || qty <= 0 || qty > r->available()) {
        return false;
    }
    for (ReservationNode* n = r->reservations; n != nullptr; n = n->next) {
        if (n->orderId == orderId) {
            n->qty += qty;
            r->reserved += qty;
            return true;
        }
    }
    ReservationNode* fresh = new ReservationNode;
    fresh->orderId = orderId;
    fresh->qty = qty;
    fresh->next = r->reservations;
    r->reservations = fresh;
    r->reserved += qty;
    return true;
}

int rackReleaseOrder(RackEntry* r, const string& orderId) {
    if (r == nullptr) {
        return 0;
    }
    int released = 0;
    ReservationNode* prev = nullptr;
    ReservationNode* cur = r->reservations;
    while (cur != nullptr) {
        if (cur->orderId == orderId) {
            ReservationNode* dead = cur;
            released += cur->qty;
            if (prev == nullptr) {
                r->reservations = cur->next;
            }
            else {
                prev->next = cur->next;
            }
            cur = cur->next;
            delete dead;
        }
        else {
            prev = cur;
            cur = cur->next;
        }
    }
    r->reserved -= released;
    return released;
}

bool rackCollect(RackEntry* r, const string& orderId, int qty) {
    if (r == nullptr || qty <= 0) {
        return false;
    }
    ReservationNode* prev = nullptr;
    ReservationNode* cur = r->reservations;
    while (cur != nullptr && cur->orderId != orderId) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == nullptr || cur->qty < qty) {
        return false;
    }
    if (r->total < qty || r->reserved < qty) {
        return false;
    }
    r->total -= qty;
    r->reserved -= qty;
    cur->qty -= qty;
    if (cur->qty == 0) {
        if (prev == nullptr) {
            r->reservations = cur->next;
        }
        else {
            prev->next = cur->next;
        }
        delete cur;
    }
    return true;
}

void rackFreeReservations(RackEntry* r) {
    if (r == nullptr) {
        return;
    }
    ReservationNode* cur = r->reservations;
    while (cur != nullptr) {
        ReservationNode* next = cur->next;
        delete cur;
        cur = next;
    }
    r->reservations = nullptr;
    r->reserved = 0;
}

void freeRackList(RackEntry* head) {
    while (head != nullptr) {
        RackEntry* next = head->next;
        rackFreeReservations(head);
        delete head;
        head = next;
    }
}

void freeAllocation(AllocationNode* head) {
    while (head != nullptr) {
        AllocationNode* next = head->next;
        delete head;
        head = next;
    }
}