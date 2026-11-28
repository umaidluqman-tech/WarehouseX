// picking_plan.cpp - Modules 5 and 6 (Member 3)
// The data holders of a picking plan:
//   PickingPlan  -> a linked list of Trip
//   Trip         -> a linked list of Stop (what to take from which rack)
//                   and a linked list of Leg (the route to drive)
// Plus the display of a plan, shaped like the PDF example output.
// The builder (plan_builder.cpp) fills these objects and the executor
// (executor.cpp) changes them while the trips are executed.
#include "picking_plan.h"
#include <iostream>
#include <iomanip>
#include <sstream>
using namespace std;

// ---------------------------------------------------------------
// Small private helper
// ---------------------------------------------------------------

// Format an estimate without changing cout's persistent formatting.
static string oneDecimal(double value) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

// Prints one route on a line of its own, for example
//    Route: L01 -> L02 -> L06 (11 units)
static void printRoute(const Route* route) {
    if (route == nullptr) {
        cout << "   Route: (none)\n";
        return;
    }
    if (route->stopCount == 1) {                // start and end are the same
        cout << "   Route: already at " << route->startId() << " (0 units)\n";
        return;
    }
    cout << "   Route: ";
    for (const RouteStop* s = route->first(); s != nullptr; s = s->next) {
        cout << s->id;
        if (s->next != nullptr) cout << " -> ";
    }
    cout << " (" << route->totalDistance << " units)\n";
}

// ===============================================================
// Trip
// ===============================================================

Trip::Trip(int no)
    : tripNo(no), startLoc(""), stops(nullptr), legs(nullptr),
    packingId(""), totalDistance(0), totalWeight(0.0),
    batteryUse(0.0), done(false), next(nullptr) {
}

// A trip owns its stops, its legs and the route inside every leg.
Trip::~Trip() {
    while (stops != nullptr) {
        Stop* oldStop = stops;
        stops = stops->next;
        delete oldStop;
    }
    while (legs != nullptr) {
        Leg* oldLeg = legs;
        legs = legs->next;
        delete oldLeg->route;       // the Route was created by the Graph
        delete oldLeg;
    }
}

// ===============================================================
// PickingPlan
// ===============================================================

PickingPlan::PickingPlan()
    : orderId(""), robotId(""), partial(false), trips(nullptr),
    tripCount(0), totalDistance(0), totalBattery(0.0) {
}

// The plan owns all of its trips.
PickingPlan::~PickingPlan() {
    while (trips != nullptr) {
        Trip* oldTrip = trips;
        trips = trips->next;
        delete oldTrip;
    }
}

// Add a trip at the END of the list (the trips run in this order).
void PickingPlan::addTrip(Trip* t) {
    if (t == nullptr) return;
    t->next = nullptr;
    if (trips == nullptr) {
        trips = t;
    }
    else {
        Trip* last = trips;
        while (last->next != nullptr) last = last->next;
        last->next = t;
    }
    tripCount++;
}

// The first trip that has not been executed yet (nullptr if none).
Trip* PickingPlan::nextUndoneTrip() const {
    for (Trip* t = trips; t != nullptr; t = t->next) {
        if (!t->done) return t;
    }
    return nullptr;
}

// True when no trip is left to execute. (The builder never creates a
// plan without trips, so an empty plan does not occur.)
bool PickingPlan::allTripsDone() const {
    return nextUndoneTrip() == nullptr;
}

// Plan totals = sum of the trip totals. Called by the builder after
// the trips are built and by the executor after a route recalculation.
void PickingPlan::recomputeTotals() {
    tripCount = 0;
    totalDistance = 0;
    totalBattery = 0.0;
    for (Trip* t = trips; t != nullptr; t = t->next) {
        tripCount++;
        totalDistance += t->totalDistance;
        totalBattery += t->batteryUse;
    }
}

// Print the plan like the PDF example. A rack that supplies several
// products prints ONE "Visit Rack" line and several "Collect" lines.
// The banner "EXECUTE PICKING TASK" is printed by the executor.
// Battery estimates are displayed to one decimal; the exact value is
// used for all feasibility checks.
void PickingPlan::display() const {
    cout << "Order ID: " << orderId << "\n"
        << "Assigned Robot: " << robotId << "\n";
    if (partial) {
        cout << "Plan type: PARTIAL (only the available quantity is "
            << "planned)\n";
    }

    for (const Trip* t = trips; t != nullptr; t = t->next) {
        cout << "\nTrip " << t->tripNo << ":";
        if (t->done) cout << " [DONE]";
        cout << "\nStart: " << t->startLoc << "\n";

        const Leg* leg = t->legs;               // one leg per rack visit
        const Stop* s = t->stops;
        while (s != nullptr) {
            const string rackId = s->rackId;
            cout << "Visit Rack " << rackId << "\n";
            if (leg != nullptr) {
                printRoute(leg->route);
                leg = leg->next;
            }
            // all stops at the SAME rack are consecutive
            while (s != nullptr && s->rackId == rackId) {
                cout << "Collect " << s->productId << ": " << s->qty
                    << " units";
                if (s->collected) cout << " (collected)";
                cout << "\n";
                s = s->next;
            }
        }
        cout << "Destination: Packing Station " << t->packingId << "\n";
        if (leg != nullptr) {
            printRoute(leg->route);             // last leg: to the packing
        }
        cout << "Total Distance: " << t->totalDistance << " units\n"
            << "Total Weight: " << t->totalWeight << " kg\n"
            << "Estimated Battery Consumption: "
            << oneDecimal(t->batteryUse) << "%\n";
    }

    if (tripCount > 1) {
        cout << "\nWhole plan: " << tripCount << " trips, "
            << totalDistance << " units, estimated battery "
            << oneDecimal(totalBattery) << "%\n";
    }
}
