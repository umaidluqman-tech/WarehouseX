// charging.cpp - Module 7 (Member 1)
// RobotQueue (FIFO linked list), ChargingStation (slot array +
// own queue) and ChargerManager (all charging rules).
#include "charging.h"
#include "utils.h"
#include <iostream>
#include <fstream>
using std::cout;
using std::ifstream;
using std::getline;

// ===============================================================
// RobotQueue - singly linked FIFO queue with front and rear
// ===============================================================

RobotQueue::RobotQueue() : front(nullptr), rear(nullptr), size(0) {}

RobotQueue::~RobotQueue() {
    string dummy;
    while (dequeue(dummy)) {}           // delete every node
}

// Add at the rear.
void RobotQueue::enqueue(const string& robotId) {
    RQNode* node = new RQNode;
    node->robotId = robotId;
    node->next = nullptr;
    if (rear == nullptr) {              // empty queue: node is both ends
        front = rear = node;
    } else {
        rear->next = node;
        rear = node;
    }
    size++;
}

// Remove from the front. False if empty.
bool RobotQueue::dequeue(string& robotIdOut) {
    if (front == nullptr) return false;
    RQNode* old = front;
    robotIdOut = old->robotId;
    front = front->next;
    if (front == nullptr) rear = nullptr;   // queue became empty
    delete old;
    size--;
    return true;
}

// Look at the front without removing it.
bool RobotQueue::peek(string& robotIdOut) const {
    if (front == nullptr) return false;
    robotIdOut = front->robotId;
    return true;
}

// Is this robot waiting in this queue?
bool RobotQueue::contains(const string& robotId) const {
    for (RQNode* p = front; p != nullptr; p = p->next) {
        if (p->robotId == robotId) return true;
    }
    return false;
}

// Remove a robot from anywhere in the queue and fix front/rear.
bool RobotQueue::removeById(const string& robotId) {
    RQNode* prev = nullptr;
    RQNode* cur = front;
    while (cur != nullptr && cur->robotId != robotId) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == nullptr) return false;           // not in the queue

    if (prev == nullptr) front = cur->next;     // removing the front
    else prev->next = cur->next;                // removing middle / rear
    if (cur == rear) rear = prev;               // last node removed
    if (front == nullptr) rear = nullptr;       // queue is now empty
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
// ChargingStation
// ===============================================================

// The parameter is called slotCount because 'slots' is the name of
// the member array.
ChargingStation::ChargingStation(const string& stationId,
                                 const string& loc, int slotCount)
    : id(stationId), locationId(loc), totalSlots(slotCount), next(nullptr) {
    if (totalSlots > MAX_SLOTS) totalSlots = MAX_SLOTS;
    if (totalSlots < 0) totalSlots = 0;
    for (int i = 0; i < MAX_SLOTS; i++) {
        slots[i] = "";                  // "" = free slot
    }
}

// Count the free slots.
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

// Put the robot in the first free slot.
bool ChargingStation::occupySlot(const string& robotId) {
    for (int i = 0; i < totalSlots; i++) {
        if (slots[i].empty()) {
            slots[i] = robotId;
            return true;
        }
    }
    return false;
}

// Free the slot that holds this robot.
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

void ChargerManager::clearAll() {
    while (head != nullptr) {
        ChargingStation* old = head;
        head = head->next;
        delete old;
    }
}

ChargingStation* ChargerManager::findStation(const string& id) const {
    for (ChargingStation* p = head; p != nullptr; p = p->next) {
        if (p->id == id) return p;
    }
    return nullptr;
}

// Station that holds this robot in a slot OR keeps it in its queue.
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

// Put the robot on a free slot of 'st' and update the robot.
void ChargerManager::beginCharging(ChargingStation* st, Robot* robot) {
    st->occupySlot(robot->getId());
    robot->setStatus(RS_CHARGING);
    robot->setLocation(st->locationId);
}

// Only Available or Waiting robots below 100% may be charged.
// Prints the reason when the robot is refused.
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

// ===============================================================
// ChargerManager - loading
// ===============================================================

// chargers.txt  ->  ID,LocationID,slots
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
        line = trim(line);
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
                     std::to_string(n);
        } else if (!isValidId(id, "C")) {
            reason = "invalid station ID '" + parts[0] +
                     "' (must be C + digits)";
        } else if (findStation(id) != nullptr) {
            reason = "duplicate station ID " + id;
        } else if (!g.locationExists(locId)) {
            reason = "location " + locId + " does not exist";
        } else if (!g.getLocationType(locId, type) || type != LOC_CHARGING) {
            reason = "location " + locId + " is not of type CHARGING";
        } else if (!parseInt(parts[2], slotCount)) {
            reason = "slot count '" + parts[2] + "' is not a whole number";
        } else if (slotCount < 1 || slotCount > MAX_SLOTS) {
            reason = "slot count must be between 1 and " +
                     std::to_string(MAX_SLOTS) + " (found " +
                     std::to_string(slotCount) + ")";
        } else {
            // only ONE station is allowed per location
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

// Op 1: all stations with slots, robots and queues.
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

// Op 2: robots below 20% that can be charged (Available / Waiting).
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

// Op 3: choose a station. A station with a free slot always wins
// over a full one; inside each group the nearest wins; a tie goes
// to the smaller station ID. The robot must have enough battery to
// TRAVEL there (empty leg, no safety reserve).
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
        if (d == NO_ROUTE) continue;                    // unreachable
        double need = legConsumption(d, robot->batteryRate(), 0.0,
                                     robot->getCapacity());
        if (robot->getBattery() + EPS < need) continue; // too far for battery

        // best among ALL reachable stations
        if (bestAny == nullptr || d < bestAnyDist ||
            (d == bestAnyDist && compareIds(st->id, bestAny->id) < 0)) {
            bestAny = st;
            bestAnyDist = d;
        }
        // best among stations that have a free slot
        if (st->hasFreeSlot()) {
            if (bestFree == nullptr || d < bestFreeDist ||
                (d == bestFreeDist &&
                 compareIds(st->id, bestFree->id) < 0)) {
                bestFree = st;
                bestFreeDist = d;
            }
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

// Op 4: does this station have a free slot?
bool ChargerManager::isSlotAvailable(const string& stationId) const {
    ChargingStation* st = findStation(stationId);
    return st != nullptr && st->hasFreeSlot();
}

// Op 5: join the queue of a given station.
// A station with a free slot is refused: the robot would wait
// although it could charge at once (and it could never be started
// automatically). Use "Start charging" for that case.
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

// Op 6: the main entry point - start charging or join a queue.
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
    } else {
        st->waiting.enqueue(robot->getId());
        robot->setStatus(RS_WAIT_CHARGE);
        cout << "All reachable slots are busy. " << robot->getId()
             << " joined the queue of " << st->id << " (position "
             << st->waiting.getSize() << ").\n";
    }
    return true;
}

// Op 7: finish charging, free the slot, start the next queued robot.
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

    // Start the first queued robot(s) of THIS station (FIFO).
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

// Op 9: take a waiting robot out of its queue -> Available.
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
        // status says Waiting but no queue holds it: repair the state
        robot->setStatus(RS_AVAILABLE);
        cout << robotId << " was marked Waiting but was in no queue; "
             << "set to Available.\n";
        return true;
    }
    cout << robotId << " is not in any charging queue.\n";
    return false;
}

// Op 10: safe "return to Available".
bool ChargerManager::returnToAvailable(const string& robotId,
                                       RobotList& robots) {
    Robot* robot = robots.findRobot(robotId);
    if (robot == nullptr) {
        cout << "Robot " << robotId << " does not exist.\n";
        return false;
    }
    switch (robot->getStatus()) {
        case RS_CHARGING:
            return completeCharging(robotId, robots);   // frees the slot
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
