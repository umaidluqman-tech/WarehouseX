// charging.cpp - Module 7 (Member 1)
// RobotQueue (FIFO linked list), ChargingStation (slot array +
// own queue) and ChargerManager (all charging rules).
#include "charging.h"
#include "utils.h"
#include <iostream>
#include <fstream>
using namespace std;

// ===============================================================
// RobotQueue - singly linked FIFO queue with front and rear
// ===============================================================

RobotQueue::RobotQueue() : front(nullptr), rear(nullptr), size(0) {}

// Destructor frees any remaining nodes to avoid memory leaks.
RobotQueue::~RobotQueue() {
    string dummy;
    while (dequeue(dummy)) {}           // delete every node
}

// Add a robot ID at the rear of the queue (O(1) time).
void RobotQueue::enqueue(const string& robotId) {
    RQNode* node = new RQNode;
    node->robotId = robotId;
    node->next = nullptr;
    if (rear == nullptr) {              // empty queue: node is both front and rear
        front = rear = node;
    }
    else {
        rear->next = node;              // attach after current rear
        rear = node;                    // update rear pointer
    }
    size++;
}

// Remove and return the front robot ID (O(1) time). False if empty.
bool RobotQueue::dequeue(string& robotIdOut) {
    if (front == nullptr) return false;
    RQNode* old = front;                // save front node to delete it
    robotIdOut = old->robotId;
    front = front->next;                // advance front pointer
    if (front == nullptr) rear = nullptr;   // queue became empty
    delete old;
    size--;
    return true;
}

// Look at the front robot ID without removing it (O(1) time).
bool RobotQueue::peek(string& robotIdOut) const {
    if (front == nullptr) return false;
    robotIdOut = front->robotId;
    return true;
}

// Linear scan to check if a robot is already waiting in this queue (O(n)).
bool RobotQueue::contains(const string& robotId) const {
    for (RQNode* p = front; p != nullptr; p = p->next) {
        if (p->robotId == robotId) return true;
    }
    return false;
}

// Remove a robot from front, middle, or rear of the queue and fix pointers (O(n)).
bool RobotQueue::removeById(const string& robotId) {
    RQNode* prev = nullptr;
    RQNode* cur = front;
    while (cur != nullptr && cur->robotId != robotId) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == nullptr) return false;           // not in the queue

    if (prev == nullptr) front = cur->next;     // removing the front node
    else prev->next = cur->next;                // bypassing middle / rear node
    if (cur == rear) rear = prev;               // update rear if last node removed
    if (front == nullptr) rear = nullptr;       // queue is now completely empty
    delete cur;
    size--;
    return true;
}

int RobotQueue::getSize() const { return size; }

bool RobotQueue::isEmpty() const { return front == nullptr; }

// Prints "Front -> RB01 -> RB03 -> NULL".
void RobotQueue::display() const {
    cout << "Front -> ";
    for (RQNode* p = front; p != nullptr; p = p->next) {
        cout << p->robotId << " -> ";
    }
    cout << "NULL\n";
}

// ===============================================================
// ChargingStation (fixed-size slot array + personal FIFO queue)
// ===============================================================

// Initialize station slots as empty strings ("") = free slot.
ChargingStation::ChargingStation(const string& stationId,
    const string& loc, int slotCount)
    : id(stationId), locationId(loc), totalSlots(slotCount), next(nullptr) {
    if (totalSlots > MAX_SLOTS) totalSlots = MAX_SLOTS;
    if (totalSlots < 0) totalSlots = 0;
    for (int i = 0; i < MAX_SLOTS; i++) {
        slots[i] = "";                  // "" = free slot
    }
}

// Count how many slots in the station are currently empty.
int ChargingStation::freeSlotCount() const {
    int count = 0;
    for (int i = 0; i < totalSlots; i++) {
        if (slots[i].empty()) count++;
    }
    return count;
}

bool ChargingStation::hasFreeSlot() const {
    return freeSlotCount() > 0;
}

// Place a robot ID into the first available slot.
bool ChargingStation::occupySlot(const string& robotId) {
    for (int i = 0; i < totalSlots; i++) {
        if (slots[i].empty()) {
            slots[i] = robotId;
            return true;
        }
    }
    return false;
}

// Clear the slot currently occupied by this robot.
bool ChargingStation::freeSlotOf(const string& robotId) {
    for (int i = 0; i < totalSlots; i++) {
        if (slots[i] == robotId) {
            slots[i] = "";
            return true;
        }
    }
    return false;
}

// ===============================================================
// ChargerManager - private helpers
// ===============================================================

ChargerManager::ChargerManager() : head(nullptr) {}

ChargerManager::~ChargerManager() {
    clearAll();
}

// Delete all ChargingStation nodes in the linked list.
void ChargerManager::clearAll() {
    while (head != nullptr) {
        ChargingStation* old = head;
        head = head->next;
        delete old;
    }
}

// Linear search for a station by its ID (e.g., "C01").
ChargingStation* ChargerManager::findStation(const string& id) const {
    for (ChargingStation* p = head; p != nullptr; p = p->next) {
        if (p->id == id) return p;
    }
    return nullptr;
}

// Find which station currently holds this robot in a slot OR in its waiting queue.
ChargingStation* ChargerManager::findStationOfRobot(
    const string& robotId) const {
    for (ChargingStation* p = head; p != nullptr; p = p->next) {
        for (int i = 0; i < p->totalSlots; i++) {
            if (p->slots[i] == robotId) return p;
        }
        if (p->waiting.contains(robotId)) return p;
    }
    return nullptr;
}

// Assign a free slot to the robot, set status to RS_CHARGING, and move it there.
void ChargerManager::beginCharging(ChargingStation* st, Robot* robot) {
    st->occupySlot(robot->getId());
    robot->setStatus(RS_CHARGING);
    robot->setLocation(st->locationId);
}

// Check if a robot is allowed to charge (must be Available or Waiting, and < 100%).
bool ChargerManager::isEligibleForCharging(const Robot* robot) const {
    if (robot == nullptr) return false;
    const string& id = robot->getId();
    RobotStatus status = robot->getStatus();

    if (status == RS_ASSIGNED || robot->hasActiveTask()) {
        cout << id << " has an active task and cannot be charged.\n";
        return false;
    }
    if (status == RS_CHARGING) {
        cout << id << " is already charging.\n";
        return false;
    }
    if (status == RS_UNAVAILABLE) {
        cout << id << " is Unavailable (maintenance) and cannot be "
            << "charged.\n";
        return false;
    }
    if (robot->getBattery() >= 100.0 - EPS) {
        cout << id << " already has a full battery (100%).\n";
        return false;
    }
    return true;                        // Available or Waiting, below 100%
}

// Helper for station selection tie-breaking:
// Picks shorter Dijkstra distance; ties break by smaller station ID (e.g., C01 < C02).
static bool isCloserStation(const ChargingStation* candidate, int candDist,
    const ChargingStation* best, int bestDist) {
    if (best == nullptr) return true;
    if (candDist != bestDist) return candDist < bestDist;
    return compareIds(candidate->id, best->id) < 0;
}

// ===============================================================
// ChargerManager - loading
// ===============================================================

// Load charging stations from chargers.txt -> Format: ID,LocationID,slots
bool ChargerManager::loadChargers(const string& file, const Graph& g) {
    ifstream in(file.c_str());
    if (!in) {
        cout << "Error: cannot open " << file << ".\n";
        return false;
    }
    ChargingStation* tail = nullptr;
    for (ChargingStation* p = head; p != nullptr; p = p->next) tail = p;

    int lineNo = 0, loaded = 0, rejected = 0;
    string line;
    while (getline(in, line)) {
        lineNo++;
        line = trim(line);              // remove whitespace and '\r'
        if (line.empty() || line[0] == '#') continue;

        string parts[MAX_PARTS];
        int n = splitLine(line, ',', parts, MAX_PARTS);
        string id = toUpperCase(parts[0]);
        string locId = toUpperCase(parts[1]);
        int slotCount = 0;
        LocationType type;
        string reason = "";

        if (n != 3) {
            reason = "expected 3 fields (ID,LocationID,slots) but found " +
                to_string(n);
        }
        else if (!isValidId(id, "C")) {
            reason = "invalid station ID '" + parts[0] +
                "' (must be C + digits)";
        }
        else if (findStation(id) != nullptr) {
            reason = "duplicate station ID " + id;
        }
        else if (!g.locationExists(locId)) {
            reason = "location " + locId + " does not exist";
        }
        else if (!g.getLocationType(locId, type) || type != LOC_CHARGING) {
            reason = "location " + locId + " is not of type CHARGING";
        }
        else if (!parseInt(parts[2], slotCount)) {
            reason = "slot count '" + parts[2] + "' is not a whole number";
        }
        else if (slotCount < 1 || slotCount > MAX_SLOTS) {
            reason = "slot count must be between 1 and " +
                to_string(MAX_SLOTS) + " (found " +
                to_string(slotCount) + ")";
        }
        else {
            // Only ONE charging station is allowed per CHARGING location
            for (ChargingStation* p = head; p != nullptr; p = p->next) {
                if (p->locationId == locId) {
                    reason = "location " + locId + " already has station " +
                        p->id;
                    break;
                }
            }
        }

        if (!reason.empty()) {
            cout << "  [" << file << " line " << lineNo << "] REJECTED: "
                << reason << "\n";
            rejected++;
            continue;
        }
        // Append new station at the tail to keep file order
        ChargingStation* st = new ChargingStation(id, locId, slotCount);
        if (tail == nullptr) head = st;
        else tail->next = st;
        tail = st;
        loaded++;
    }
    cout << file << ": " << loaded << " charging station(s) loaded, "
        << rejected << " line(s) rejected.\n";
    return true;
}

// ===============================================================
// ChargerManager - the 10 operations
// ===============================================================

// Op 1: Display all stations, their slot assignments, and their FIFO queues.
void ChargerManager::displayAll() const {
    cout << "\n===== Charging stations =====\n";
    if (head == nullptr) {
        cout << "(no charging stations loaded)\n";
        return;
    }
    for (ChargingStation* st = head; st != nullptr; st = st->next) {
        cout << "Station " << st->id << " at " << st->locationId
            << " | total slots: " << st->totalSlots
            << " | free slots: " << st->freeSlotCount() << "\n";
        for (int i = 0; i < st->totalSlots; i++) {
            cout << "   Slot " << (i + 1) << ": "
                << (st->slots[i].empty() ? "(free)" : st->slots[i]) << "\n";
        }
        cout << "   Queue: ";
        st->waiting.display();
    }
}

// Op 2: List all eligible robots whose battery is below 20% (LOW_BATTERY).
void ChargerManager::listRobotsNeedingCharge(const RobotList& robots) const {
    cout << "\n===== Robots needing charging (battery below "
        << LOW_BATTERY << "%) =====\n";
    int count = 0;
    for (Robot* r = robots.getHead(); r != nullptr; r = r->next) {
        bool statusOk = (r->getStatus() == RS_AVAILABLE ||
            r->getStatus() == RS_WAIT_CHARGE);
        if (r->needsCharging() && statusOk) {
            r->display();
            count++;
        }
    }
    if (count == 0) cout << "No robot needs charging right now.\n";
}

// Op 3: Find the nearest reachable station using Dijkstra's algorithm.
// Priority: 1) nearest station WITH a free slot, 2) nearest station overall (to queue).
// Tie-break: smaller station ID. Verifies robot has enough battery to travel there.
bool ChargerManager::findStationForRobot(Graph& g, const Robot* robot,
    ChargingStation*& stationOut,
    bool& freeSlotOut) {
    if (robot == nullptr) return false;
    ChargingStation* bestFree = nullptr;
    int bestFreeDist = 0;
    ChargingStation* bestAny = nullptr;
    int bestAnyDist = 0;

    for (ChargingStation* st = head; st != nullptr; st = st->next) {
        int d = g.shortestDistance(robot->getLocation(), st->locationId);
        if (d == NO_ROUTE) continue;                    // unreachable location
        double need = legConsumption(d, robot->batteryRate(), 0.0,
            robot->getCapacity());
        if (robot->getBattery() + EPS < need) continue; // not enough battery to reach

        if (isCloserStation(st, d, bestAny, bestAnyDist)) {
            bestAny = st;
            bestAnyDist = d;
        }
        if (st->hasFreeSlot() && isCloserStation(st, d, bestFree, bestFreeDist)) {
            bestFree = st;
            bestFreeDist = d;
        }
    }

    if (bestFree != nullptr) {
        stationOut = bestFree;
        freeSlotOut = true;
        return true;
    }
    if (bestAny != nullptr) {
        stationOut = bestAny;
        freeSlotOut = false;
        return true;
    }
    return false;                       // no station can be reached
}

// Op 4: Check whether a given station has at least one free slot.
bool ChargerManager::isSlotAvailable(const string& stationId) const {
    ChargingStation* st = findStation(stationId);
    return st != nullptr && st->hasFreeSlot();
}

// Op 5: Manually add a robot to a full station's waiting queue.
bool ChargerManager::addToQueue(const string& stationId, Robot* robot) {
    if (robot == nullptr) return false;
    ChargingStation* st = findStation(stationId);
    if (st == nullptr) {
        cout << "Charging station " << stationId << " does not exist.\n";
        return false;
    }
    if (!isEligibleForCharging(robot)) return false;

    ChargingStation* current = findStationOfRobot(robot->getId());
    if (current != nullptr) {
        cout << robot->getId() << " is already queued or charging at "
            << current->id << ".\n";
        return false;
    }
    if (st->hasFreeSlot()) {
        cout << "Station " << st->id << " has a free slot. Use "
            << "\"Start charging\" instead of joining the queue.\n";
        return false;
    }
    st->waiting.enqueue(robot->getId());
    robot->setStatus(RS_WAIT_CHARGE);
    return true;
}

// Op 6: Start charging at the nearest free station, or join nearest queue if all full.
bool ChargerManager::requestCharging(Graph& g, Robot* robot) {
    if (robot == nullptr) return false;
    if (!isEligibleForCharging(robot)) return false;

    ChargingStation* current = findStationOfRobot(robot->getId());
    if (current != nullptr) {
        cout << robot->getId() << " is already queued or charging at "
            << current->id << ".\n";
        return false;
    }

    ChargingStation* st = nullptr;
    bool freeSlot = false;
    if (!findStationForRobot(g, robot, st, freeSlot)) {
        cout << robot->getId() << " cannot reach any charging station "
            << "(no open route or not enough battery).\n"
            << "Handle it manually: set the robot Unavailable.\n";
        return false;
    }

    if (freeSlot) {
        beginCharging(st, robot);
        cout << robot->getId() << " started charging at " << st->id
            << " (location " << st->locationId << ").\n";
    }
    else {
        st->waiting.enqueue(robot->getId());
        robot->setStatus(RS_WAIT_CHARGE);
        cout << "All reachable slots are busy. " << robot->getId()
            << " joined the queue of " << st->id << " (position "
            << st->waiting.getSize() << ").\n";
    }
    return true;
}

// Op 7: Complete charging -> battery = 100%, free slot, auto-start next FIFO robot.
bool ChargerManager::completeCharging(const string& robotId,
    RobotList& robots) {
    Robot* robot = robots.findRobot(robotId);
    if (robot == nullptr) {
        cout << "Robot " << robotId << " does not exist.\n";
        return false;
    }
    if (robot->getStatus() != RS_CHARGING) {
        cout << robotId << " is not charging "
            << "(status: " << robotStatusToString(robot->getStatus())
            << ").\n";
        return false;
    }
    ChargingStation* st = findStationOfRobot(robotId);
    if (st == nullptr || !st->freeSlotOf(robotId)) {
        cout << "Error: no charging slot holds " << robotId << ".\n";
        return false;
    }

    robot->setBattery(100.0);
    robot->setStatus(RS_AVAILABLE);
    robot->setLocation(st->locationId);
    cout << robotId << " finished charging (battery 100%) and is now "
        << "Available at " << st->locationId << ".\n";

    // Dequeue the front waiting robot (FIFO) and start charging it immediately.
    while (st->hasFreeSlot() && !st->waiting.isEmpty()) {
        string nextId;
        st->waiting.dequeue(nextId);
        Robot* next = robots.findRobot(nextId);
        if (next == nullptr || next->getStatus() != RS_WAIT_CHARGE) {
            cout << "Skipped queue entry " << nextId
                << " (robot missing or no longer waiting).\n";
            continue;
        }
        beginCharging(st, next);
        cout << nextId << " was first in the queue and now starts "
            << "charging at " << st->id << ".\n";
    }
    return true;
}

// Op 9: Remove a waiting robot from its queue and restore status to RS_AVAILABLE.
bool ChargerManager::removeFromQueue(const string& robotId,
    RobotList& robots) {
    Robot* robot = robots.findRobot(robotId);
    if (robot == nullptr) {
        cout << "Robot " << robotId << " does not exist.\n";
        return false;
    }
    for (ChargingStation* st = head; st != nullptr; st = st->next) {
        if (st->waiting.contains(robotId)) {
            st->waiting.removeById(robotId);
            robot->setStatus(RS_AVAILABLE);
            cout << robotId << " removed from the queue of " << st->id
                << " and is now Available.\n";
            return true;
        }
    }
    if (robot->getStatus() == RS_WAIT_CHARGE) {
        robot->setStatus(RS_AVAILABLE);
        cout << robotId << " was marked Waiting but was in no queue; "
            << "set to Available.\n";
        return true;
    }
    cout << robotId << " is not in any charging queue.\n";
    return false;
}

// Op 10: Safely return a robot to RS_AVAILABLE based on its current status.
bool ChargerManager::returnToAvailable(const string& robotId,
    RobotList& robots) {
    Robot* robot = robots.findRobot(robotId);
    if (robot == nullptr) {
        cout << "Robot " << robotId << " does not exist.\n";
        return false;
    }
    switch (robot->getStatus()) {
    case RS_CHARGING:
        return completeCharging(robotId, robots);   // frees the slot first
    case RS_WAIT_CHARGE:
        cout << robotId << " is waiting in a queue. Use \"Remove "
            << "robot from queue\" instead.\n";
        return false;
    case RS_UNAVAILABLE:
        cout << robotId << " is Unavailable. Use the maintenance "
            << "option in the robot menu instead.\n";
        return false;
    case RS_AVAILABLE:
        cout << robotId << " is already Available.\n";
        return false;
    case RS_ASSIGNED:
        cout << robotId << " has an active task. Release it from the "
            << "robot menu first.\n";
        return false;
    }
    return false;
}