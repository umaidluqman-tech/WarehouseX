
// executor.cpp - Module 6 (Member 3)
// Runs an assigned picking plan one trip at a time.
// The golden rule is "validate first, then apply": every check is done
// BEFORE any data is changed, so a refused trip leaves all records as
// they were. A stop that was collected can never be collected again
// (its 'collected' flag), so stock is never deducted twice.
// Executed trips and deliveries are NOT put on the undo stack.
#include "executor.h"
#include "utils.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <limits>
using namespace std;

// ---------------------------------------------------------------
// Small private helpers (static = only visible inside this file)
// ---------------------------------------------------------------

// Number with one decimal for messages.
static string num1(double v) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << v;
    return out.str();
}

// Delete a list of legs together with the routes inside them.
static void freeLegs(Leg* head) {
    while (head != nullptr) {
        Leg* next = head->next;
        delete head->route;
        delete head;
        head = next;
    }
}

// Adds a leg at the end of a leg list.
static void appendLegTo(Leg*& head, Leg*& tail, Route* route,
    double carriedKg) {
    Leg* leg = new Leg;
    leg->route = route;
    leg->weightCarried = carriedKg;
    leg->next = nullptr;
    if (tail == nullptr) head = leg;
    else tail->next = leg;
    tail = leg;
}

// Builds NEW legs for a trip between the SAME stops and the SAME
// packing station (start -> rack1 -> rack2 ... -> packing) and
// computes the distance and the battery use leg by leg. The trip itself
// is not touched. False (with a reason) if a rack or the packing
// station cannot be reached any more; nothing is left allocated then.
static bool buildLegsFor(const Trip* t, const Robot* r, Graph& graph,
    ProductTree& tree, Leg*& legsOut,
    int& distanceOut, double& batteryOut,
    string& reason) {
    legsOut = nullptr;
    Leg* tail = nullptr;
    distanceOut = 0;
    batteryOut = 0.0;
    double carried = 0.0;
    string current = t->startLoc;

    const Stop* s = t->stops;
    while (s != nullptr) {
        const string rackId = s->rackId;
        const string rackLoc = s->rackLocation;
        Route* route = graph.shortestRoute(current, rackLoc);
        if (route == nullptr) {
            reason = "rack " + rackId + " (" + rackLoc +
                ") cannot be reached from " + current;
            freeLegs(legsOut);
            legsOut = nullptr;
            return false;
        }
        appendLegTo(legsOut, tail, route, carried);
        distanceOut += route->totalDistance;
        batteryOut += legConsumption(route->totalDistance, r->batteryRate(),
            carried, r->getCapacity());
        while (s != nullptr && s->rackId == rackId) {
            ProductNode* p = tree.searchProduct(s->productId);
            if (p != nullptr) carried += s->qty * p->unitWeight;
            s = s->next;
        }
        current = rackLoc;
    }
    Route* last = graph.shortestRoute(current, t->packingId);
    if (last == nullptr) {
        reason = "packing station " + t->packingId +
            " cannot be reached from " + current;
        freeLegs(legsOut);
        legsOut = nullptr;
        return false;
    }
    appendLegTo(legsOut, tail, last, carried);
    distanceOut += last->totalDistance;
    batteryOut += legConsumption(last->totalDistance, r->batteryRate(),
        carried, r->getCapacity());
    return true;
}

// ===============================================================
// Construction
// ===============================================================

Executor::Executor(Graph& g, ProductTree& t, RackRegistry& r,
    OrderSystem& os, RobotList& rl, PlanRegistry& pr)
    : graph(g), tree(t), racks(r), orders(os), robots(rl), plans(pr) {
}

// ===============================================================
// Validate first, then apply
// ===============================================================

// Checks everything about ONE trip and changes NOTHING.
//   0 the order is not Cancelled and the robot works on this order
//   1 every leg's route is still OPEN
//   2 battery >= consumption of the trip + 10 % safety reserve
//   3 the trip weight fits the robot's capacity
//   4 the reserved stock of every uncollected stop is still there
//   5 the robot stands where the trip starts
// The first failed check is written to 'reason'.
bool Executor::validateTrip(const PickingPlan* p, const Trip* t,
    const Robot* r, string& reason) {
    // 0 order and robot
    Order* o = orders.findOrder(p->orderId);
    if (o == nullptr) {
        reason = "order " + p->orderId + " does not exist";
        return false;
    }
    if (o->status == ORD_CANCELLED) {
        reason = "order " + o->id + " is Cancelled";
        return false;
    }
    if (r->getTask() != p->orderId) {
        reason = "robot " + r->getId() + " is not assigned to order " +
            p->orderId;
        return false;
    }
    if (t->done) {
        reason = "trip " + std::to_string(t->tripNo) +
            " was already executed";
        return false;
    }

    // 1 routes
    for (const Leg* leg = t->legs; leg != nullptr; leg = leg->next) {
        if (leg->route == nullptr || !graph.isRouteOpen(leg->route)) {
            string from = (leg->route != nullptr) ? leg->route->startId() : "?";
            string to = (leg->route != nullptr) ? leg->route->endId() : "?";
            reason = "a pathway on the planned route " + from + " -> " +
                to + " is blocked or missing (use Recalculate Route)";
            return false;
        }
    }

    // 2 battery
    if (r->getBattery() + EPS < t->batteryUse + SAFETY_RESERVE) {
        reason = "battery too low: " + num1(r->getBattery()) + "% but the "
            "trip needs " + num1(t->batteryUse) + "% plus the " +
            num1(SAFETY_RESERVE) + "% safety reserve (charge " +
            r->getId() + " first)";
        return false;
    }

    // 3 capacity
    if (t->totalWeight > r->getCapacity() + EPS) {
        reason = "the trip weighs " + num1(t->totalWeight) + " kg but " +
            r->getId() + " carries at most " +
            num1(r->getCapacity()) + " kg";
        return false;
    }

    // 4 stock and reservation records. Validate the total amount needed
    // from each product/rack pair before collecting any stop. This also
    // handles a malformed plan that repeats the same pair in one trip.
    for (const Stop* s = t->stops; s != nullptr; s = s->next) {
        if (s->collected) continue;
        if (s->qty <= 0) {
            reason = "the plan has a non-positive collection quantity";
            return false;
        }
        ProductNode* product = tree.searchProduct(s->productId);
        if (product == nullptr) {
            reason = "product " + s->productId + " no longer exists";
            return false;
        }
        RackEntry* rack = product->racks;
        while (rack != nullptr && rack->rackId != s->rackId) {
            rack = rack->next;
        }
        if (rack == nullptr) {
            reason = "product " + s->productId + " no longer has rack " +
                s->rackId;
            return false;
        }

        long long required = 0;
        for (const Stop* other = t->stops; other != nullptr;
            other = other->next) {
            if (!other->collected && other->productId == s->productId &&
                other->rackId == s->rackId) {
                if (other->qty <= 0) {
                    reason = "the plan has a non-positive collection "
                        "quantity";
                    return false;
                }
                required += other->qty;
                if (required > std::numeric_limits<int>::max()) {
                    reason = "the plan requests too many units of " +
                        s->productId + " from rack " + s->rackId;
                    return false;
                }
            }
        }

        if (rack->total < 0 || rack->reserved < 0 ||
            rack->reserved > rack->total) {
            reason = "inventory quantities are inconsistent for " +
                s->productId + " on rack " + s->rackId;
            return false;
        }
        long long reservationTotal = 0;
        ReservationNode* orderReservation = nullptr;
        for (ReservationNode* record = rack->reservations;
            record != nullptr; record = record->next) {
            if (record->qty < 0) {
                reason = "a reservation record has a negative quantity on " +
                    s->rackId;
                return false;
            }
            reservationTotal += record->qty;
            if (reservationTotal > std::numeric_limits<int>::max()) {
                reason = "reservation records exceed the supported quantity "
                    "range on rack " + s->rackId;
                return false;
            }
            if (record->orderId == p->orderId) {
                if (orderReservation != nullptr) {
                    reason = "duplicate reservation records for order " +
                        p->orderId + " on rack " + s->rackId;
                    return false;
                }
                orderReservation = record;
            }
        }
        if (reservationTotal != rack->reserved) {
            reason = "reservation records do not match the reserved total "
                "for " + s->productId + " on rack " + s->rackId;
            return false;
        }
        if (rack->total < required || rack->reserved < required ||
            orderReservation == nullptr ||
            orderReservation->qty < required) {
            int reserved = (orderReservation == nullptr)
                ? 0 : orderReservation->qty;
            reason = "the reserved stock is gone: " + s->productId +
                " on rack " + s->rackId + " needs " +
                std::to_string(required) + " but only " +
                std::to_string(reserved) + " is reserved";
            return false;
        }
        OrderItem* item = o->findItem(s->productId);
        if (item == nullptr || item->remaining() < required) {
            reason = "the plan exceeds the remaining quantity of " +
                s->productId + " in order " + p->orderId;
            return false;
        }
    }

    // 5 position
    if (r->getLocation() != t->startLoc) {
        reason = "robot " + r->getId() + " is at " + r->getLocation() +
            " but the trip starts at " + t->startLoc;
        return false;
    }
    return true;
}

// Applies ONE trip that has already passed validateTrip.
//   for every stop that is not collected yet: take the units from the
//   rack (total and reserved both go down), mark the stop collected and
//   add the units to the delivered quantity of the order item;
//   the robot loses the battery of the trip and ends at the packing
//   station; the trip is marked done.
bool Executor::applyTrip(PickingPlan* p, Trip* t, Robot* r, Order* o) {
    for (Stop* s = t->stops; s != nullptr; s = s->next) {
        if (s->collected) continue;             // never collect twice
        if (!tree.collectStock(s->productId, s->rackId, s->qty,
            p->orderId)) {
            return false;                       // validated before any changes
        }
        s->collected = true;
        OrderItem* item = o->findItem(s->productId);
        item->delivered += s->qty;               // checked during preflight
    }
    r->setBattery(r->getBattery() - t->batteryUse);
    r->setLocation(t->packingId);
    t->done = true;
    return true;
}

// After a trip:
//   every item delivered completely -> order Completed
//   otherwise                      -> order Partially Fulfilled
// After the LAST trip the robot is released, the order forgets its
// robot and the plan is removed from the registry (it is deleted, so the
// caller's pointer becomes nullptr). A partial plan ends as Partially
// Fulfilled; the order menu's "re-queue" continues it later.
void Executor::finishTripStatus(PickingPlan*& p, Order* o) {
    bool lastTrip = p->allTripsDone();
    if (o->isFullyDelivered()) {
        orders.setStatus(o->id, ORD_COMPLETED);
    }
    else if (o->status == ORD_ASSIGNED) {
        orders.setStatus(o->id, ORD_PARTIAL);   // some, but not all
    }
    if (lastTrip) {
        string robotId = p->robotId;
        string orderId = p->orderId;
        robots.releaseRobot(robotId);
        o->assignedRobotId = "";
        plans.removeByOrder(orderId);           // deletes the plan
        p = nullptr;
    }
}

// ===============================================================
// Menu operations
// ===============================================================

// Op 1: show the robot and the plan.
void Executor::displayPlan(const PickingPlan* p) const {
    if (p == nullptr) {
        cout << "There is no plan to show.\n";
        return;
    }
    const Robot* r = robots.findRobot(p->robotId);
    if (r != nullptr) r->display();
    p->display();
}

// Menu 1: execute the NEXT undone trip (validate -> apply).
// p becomes nullptr when the last trip has finished.
bool Executor::executeTrip(PickingPlan*& p) {
    if (p == nullptr) {
        cout << "There is no plan to execute.\n";
        return false;
    }
    Trip* t = p->nextUndoneTrip();
    if (t == nullptr) {
        cout << "Every trip of this plan has already been executed.\n";
        return false;
    }
    Robot* r = robots.findRobot(p->robotId);
    Order* o = orders.findOrder(p->orderId);
    if (r == nullptr || o == nullptr) {
        cout << "Trip " << t->tripNo << " cannot be executed: the robot or "
            << "the order no longer exists.\n";
        return false;
    }
    string reason;
    if (!validateTrip(p, t, r, reason)) {
        cout << "Trip " << t->tripNo << " cannot be executed: " << reason
            << ".\n   Nothing was changed.\n";
        return false;
    }

    // remember what to report (the plan may be deleted below)
    int tripNo = t->tripNo;
    string packingId = t->packingId;
    double weight = t->totalWeight;
    double used = t->batteryUse;
    int distance = t->totalDistance;
    string orderId = o->id;
    string robotId = r->getId();

    if (!applyTrip(p, t, r, o)) {
        cout << "Trip " << t->tripNo << " encountered an unexpected "
            << "collection failure after preflight. The trip was not "
            << "marked complete; inspect the inventory before retrying.\n";
        return false;
    }

    cout << "Trip " << tripNo << " executed: " << weight << " kg delivered "
        << "to packing station " << packingId << " (" << distance
        << " units, " << num1(used) << "% battery).\n"
        << "Robot " << robotId << " is now at " << packingId
        << " with " << num1(r->getBattery()) << "% battery.\n";
    finishTripStatus(p, o);
    cout << "Order " << orderId << " is now "
        << orderStatusToString(o->status) << ".\n";
    if (p == nullptr) {
        cout << "Robot " << robotId << " has been released.\n";
    }
    return true;
}

// Menu 2: re-run Dijkstra between the SAME stops for EVERY undone trip
// and replace the legs and the trip totals. The stops and the packing
// stations of the plan are kept. If a rack or a packing station can no
// longer be reached the plan is left unchanged and the user is told to
// use Cancel Assignment so the order can be planned again.
bool Executor::recalculateRoute(PickingPlan* p) {
    if (p == nullptr) {
        cout << "There is no plan to recalculate.\n";
        return false;
    }
    Robot* r = robots.findRobot(p->robotId);
    if (r == nullptr) {
        cout << "Cannot recalculate: robot " << p->robotId
            << " no longer exists.\n";
        return false;
    }
    if (p->nextUndoneTrip() == nullptr) {
        cout << "Every trip is already executed; nothing to recalculate.\n";
        return false;
    }

    // pass 1: check that EVERY undone trip can still be routed
    for (Trip* t = p->trips; t != nullptr; t = t->next) {
        if (t->done) continue;
        Leg* legs = nullptr;
        int distance = 0;
        double battery = 0.0;
        string reason;
        if (!buildLegsFor(t, r, graph, tree, legs, distance, battery,
            reason)) {
            cout << "Trip " << t->tripNo << " cannot be routed any more: "
                << reason << ".\n"
                << "The plan was NOT changed. Use \"Cancel Assignment\" "
                << "so the order can be planned again.\n";
            return false;
        }
        freeLegs(legs);                         // only a check
    }

    // pass 2: replace the legs and the totals of every undone trip
    for (Trip* t = p->trips; t != nullptr; t = t->next) {
        if (t->done) continue;
        Leg* legs = nullptr;
        int distance = 0;
        double battery = 0.0;
        string reason;
        buildLegsFor(t, r, graph, tree, legs, distance, battery, reason);
        cout << "Trip " << t->tripNo << ": distance " << t->totalDistance
            << " -> " << distance << " units, battery "
            << num1(t->batteryUse) << "% -> " << num1(battery) << "%.\n";
        freeLegs(t->legs);
        t->legs = legs;
        t->totalDistance = distance;
        t->batteryUse = battery;
    }
    p->recomputeTotals();
    cout << "Routes recalculated.\n";
    return true;
}

// Menu 3: cancel the assignment.
//   the reservations that were NOT collected are released, the robot is
//   freed, the order becomes Pending and goes to the FRONT of the queue,
//   items that were already delivered stay delivered, and the plan is
//   deleted. The next plan for this order uses remaining() only.
bool Executor::cancelAssignment(PickingPlan*& p) {
    if (p == nullptr) {
        cout << "There is no plan to cancel.\n";
        return false;
    }
    string orderId = p->orderId;
    string robotId = p->robotId;
    Order* o = orders.findOrder(orderId);
    if (o == nullptr) {
        cout << "Cannot cancel the assignment: order " << orderId
            << " does not exist.\n";
        return false;
    }
    int released = tree.releaseOrderReservations(orderId);
    robots.releaseRobot(robotId);
    o->assignedRobotId = "";
    orders.setStatus(orderId, ORD_PENDING);     // Assigned/Partial -> Pending
    if (!orders.getQueue().contains(orderId)) {
        orders.getQueue().enqueueFront(o);      // first in line again
    }
    plans.removeByOrder(orderId);               // deletes the plan
    p = nullptr;
    cout << "Assignment of order " << orderId << " cancelled: " << released
        << " reserved unit(s) released, robot " << robotId << " freed, "
        << "the order is back at the FRONT of the queue (delivered items "
        << "stay delivered).\n";
    return true;
}

// The execute menu: prints the box of the PDF example and offers the
// four options. Option 0 is the same as option 4 (it also keeps the
// menu from looping when the input ends).
void Executor::runExecuteMenu(PickingPlan*& p) {
    bool running = true;
    while (running && p != nullptr) {
        cout << "\n=====================================\n"
            << " EXECUTE PICKING TASK\n"
            << "=====================================\n";
        displayPlan(p);
        cout << "\n 1. Execute Trip\n"
            << " 2. Recalculate Route\n"
            << " 3. Cancel Assignment\n"
            << " 4. Assign but not execute now\n"
            << " 0. Back (same as 4)\n";
        int choice = readIntInRange("Choose: ", 0, 4);

        if (choice == 1) {
            executeTrip(p);                     // p may become nullptr
        }
        else if (choice == 2) {
            if (!recalculateRoute(p)) {
                if (readYesNo("Cancel the assignment now?")) {
                    cancelAssignment(p);
                }
            }
        }
        else if (choice == 3) {
            if (readYesNo("Cancel the assignment of order " + p->orderId +
                "?")) {
                cancelAssignment(p);
            }
        }
        else {
            running = false;                    // option 4 or 0
        }
    }
    if (p != nullptr) {
        cout << "The plan stays assigned. Execute it later from the "
            << "planning menu.\n";
    }
}
