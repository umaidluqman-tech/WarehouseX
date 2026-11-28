// plan_builder.cpp - Module 5 (Member 3)
// Builds a picking plan for an order with the documented heuristic
// "nearest reachable rack":
//   1. allocate stock to racks with the Module 2 rule (remaining
//      quantity of every item, reference = the robot's location)
//   2. from the start of a trip go to the nearest rack that still has
//      planned collection (ties: smaller RackID, then smaller ProductID)
//   3. fill the trip until the next unit would exceed the robot's
//      capacity (a pick may be split by WHOLE units across trips); when
//      the trip is full go to the nearest packing station and start the
//      next trip from there
//   4. after the last pickup go to the nearest packing station
//   5. distance and battery are computed leg by leg
// The Robot Selection Rule then chooses the best robot:
//   fewest trips, then smallest total distance, then smallest RobotID.
#include "plan_builder.h"
#include "utils.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cmath>
using namespace std;

// ---------------------------------------------------------------
// Small private helpers (static = only visible inside this file)
// ---------------------------------------------------------------

// Number with one decimal for messages, e.g. 13.5
static string num1(double v) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << v;
    return out.str();
}

// Is at least one pick still waiting to be put into a trip?
static bool hasUnusedPick(const PlannedPick* head) {
    for (const PlannedPick* p = head; p != nullptr; p = p->next) {
        if (!p->used && p->qty > 0) return true;
    }
    return false;
}

// Among the unused picks at ONE rack, the one with the smallest
// ProductID (so the order of the stops at a rack is always the same).
static PlannedPick* nextPickAtRack(PlannedPick* head, const string& rackId) {
    PlannedPick* best = nullptr;
    for (PlannedPick* p = head; p != nullptr; p = p->next) {
        if (p->used || p->qty <= 0 || p->rackId != rackId) continue;
        if (best == nullptr || compareIds(p->productId, best->productId) < 0) {
            best = p;
        }
    }
    return best;
}

// Adds a leg at the END of a trip's leg list (the trip owns the route).
static void appendLeg(Trip* t, Route* route, double carriedKg) {
    Leg* leg = new Leg;
    leg->route = route;
    leg->weightCarried = carriedKg;
    leg->next = nullptr;
    if (t->legs == nullptr) {
        t->legs = leg;
    }
    else {
        Leg* last = t->legs;
        while (last->next != nullptr) last = last->next;
        last->next = leg;
    }
}

// Adds a stop at the END of a trip's stop list.
static void appendStop(Trip* t, Stop* stop) {
    if (t->stops == nullptr) {
        t->stops = stop;
    }
    else {
        Stop* last = t->stops;
        while (last->next != nullptr) last = last->next;
        last->next = stop;
    }
}

// The first item of the order whose product is not in the tree
// ("" if all products exist).
static string missingProduct(const Order* o, const ProductTree& tree) {
    for (const OrderItem* it = o->items; it != nullptr; it = it->next) {
        if (it->remaining() > 0 && tree.searchProduct(it->productId) == nullptr) {
            return it->productId;
        }
    }
    return "";
}

// ===============================================================
// Construction
// ===============================================================

PlanBuilder::PlanBuilder(Graph& g, ProductTree& t, RackRegistry& r)
    : graph(g), tree(t), racks(r) {
}

// ===============================================================
// Step 1: stock allocation
// ===============================================================

// Do all items still to be delivered have enough AVAILABLE stock
// (total minus reserved)? Writes the first problem to 'reason'.
bool PlanBuilder::hasFullStock(const Order* o, string& reason) const {
    for (const OrderItem* it = o->items; it != nullptr; it = it->next) {
        if (it->remaining() <= 0) continue;
        int available = tree.availableStock(it->productId);
        if (available < 0) {
            reason = "product " + it->productId + " does not exist";
            return false;
        }
        if (available < it->remaining()) {
            reason = "stock shortage of " + it->productId + ": need " +
                std::to_string(it->remaining()) + ", only " +
                std::to_string(available) + " available";
            return false;
        }
    }
    return true;
}

// Allocate every item with the Module 2 rule and build the list of
// picks (one pick = quantity of one product on one rack).
//   allowPartial = false : any shortfall is an error
//   allowPartial = true  : take what can be supplied; error only if
//                          NOTHING can be picked
PlannedPick* PlanBuilder::allocatePicks(const Order* o,
    const string& robotLoc,
    bool allowPartial,
    string& reason) {
    PlannedPick* head = nullptr;
    PlannedPick* tail = nullptr;

    for (const OrderItem* it = o->items; it != nullptr; it = it->next) {
        if (it->remaining() <= 0) continue;         // already delivered
        ProductNode* product = tree.searchProduct(it->productId);
        if (product == nullptr) {
            reason = "product " + it->productId + " does not exist";
            freePicks(head);
            return nullptr;
        }
        int shortfall = 0;
        AllocationNode* alloc = tree.allocateStock(it->productId,
            it->remaining(), robotLoc, graph,
            racks, shortfall);
        if (shortfall > 0 && !allowPartial) {
            reason = "product " + it->productId + " cannot be fully " +
                "supplied: " + std::to_string(shortfall) +
                " unit(s) are missing or on racks that cannot be " +
                "reached";
            freeAllocation(alloc);
            freePicks(head);
            return nullptr;
        }
        for (AllocationNode* a = alloc; a != nullptr; a = a->next) {
            string loc;
            if (!racks.getLocationOfRack(a->rackId, loc)) continue;
            PlannedPick* pick = new PlannedPick;
            pick->productId = it->productId;
            pick->rackId = a->rackId;
            pick->rackLocation = loc;
            pick->qty = a->qty;
            pick->unitWeight = product->unitWeight;
            pick->used = false;
            pick->next = nullptr;
            if (tail == nullptr) head = pick;
            else tail->next = pick;
            tail = pick;
        }
        freeAllocation(alloc);
    }
    if (head == nullptr) {
        reason = "nothing can be picked: no available stock can be reached";
    }
    return head;
}

// Delete the list of picks.
void PlanBuilder::freePicks(PlannedPick* head) {
    while (head != nullptr) {
        PlannedPick* old = head;
        head = head->next;
        delete old;
    }
}

// ===============================================================
// Steps 2 and 3: visiting order and trips
// ===============================================================

// The unused pick whose rack is nearest to 'current' (Dijkstra).
// Ties: smaller RackID, then smaller ProductID.
PlannedPick* PlanBuilder::nextNearestPick(PlannedPick* head,
    const string& current) {
    PlannedPick* best = nullptr;
    int bestDist = 0;
    for (PlannedPick* p = head; p != nullptr; p = p->next) {
        if (p->used || p->qty <= 0) continue;
        int d = graph.shortestDistance(current, p->rackLocation);
        if (d == NO_ROUTE) continue;                // cannot be reached
        bool better = false;
        if (best == nullptr) {
            better = true;
        }
        else if (d != bestDist) {
            better = d < bestDist;
        }
        else {
            int c = compareIds(p->rackId, best->rackId);
            better = (c != 0) ? (c < 0)
                : (compareIds(p->productId, best->productId) < 0);
        }
        if (better) {
            best = p;
            bestDist = d;
        }
    }
    return best;
}

// Build ONE trip. The nearest rack is visited first and ALL its unused
// picks are taken (in ProductID order) before moving on, so a rack is
// visited once per trip. Units are added while they fit; a pick may be
// split by whole units. The trip closes as soon as a unit does not fit.
// Then the nearest packing station is chosen and the next trip starts
// there. Returns nullptr and a reason on failure.
Trip* PlanBuilder::buildNextTrip(PlannedPick* picks, Robot* robot,
    const string& startLoc, int tripNo,
    string& endLocOut, string& reason) {
    Trip* trip = new Trip(tripNo);
    trip->startLoc = startLoc;
    double capacityLeft = robot->getCapacity();
    string current = startLoc;          // where the robot is now
    string lastRackLoc = startLoc;      // location of the last pickup
    bool closeTrip = false;

    while (!closeTrip) {
        PlannedPick* nearest = nextNearestPick(picks, current);
        if (nearest == nullptr) {
            if (trip->stops == nullptr && hasUnusedPick(picks)) {
                // nothing at all could be added: the rest is unreachable
                for (PlannedPick* p = picks; p != nullptr; p = p->next) {
                    if (!p->used && p->qty > 0) {
                        reason = "rack " + p->rackId + " (" +
                            p->rackLocation + ") cannot be reached "
                            "from " + current;
                        break;
                    }
                }
                delete trip;
                return nullptr;
            }
            break;                      // all picks are in a trip
        }
        const string rackId = nearest->rackId;
        const string rackLoc = nearest->rackLocation;

        // take everything planned at this rack, product by product
        while (!closeTrip) {
            PlannedPick* q = nextPickAtRack(picks, rackId);
            if (q == nullptr) break;
            int unitsFit = static_cast<int>(
                std::floor((capacityLeft + EPS) / q->unitWeight));
            int take = (unitsFit < q->qty) ? unitsFit : q->qty;
            if (take <= 0) {
                if (trip->stops == nullptr) {
                    // an EMPTY trip cannot take even one unit: stop here
                    // so the planning loop can never run forever
                    reason = "robot " + robot->getId() + " cannot carry "
                        "even one unit of " + q->productId + " (" +
                        num1(q->unitWeight) + " kg, capacity " +
                        num1(robot->getCapacity()) + " kg)";
                    delete trip;
                    return nullptr;
                }
                closeTrip = true;       // trip is full
                break;
            }
            Stop* stop = new Stop;
            stop->rackId = rackId;
            stop->rackLocation = rackLoc;
            stop->productId = q->productId;
            stop->qty = take;
            stop->collected = false;
            stop->next = nullptr;
            appendStop(trip, stop);

            capacityLeft -= take * q->unitWeight;
            trip->totalWeight += take * q->unitWeight;
            lastRackLoc = rackLoc;
            q->qty -= take;
            if (q->qty == 0) {
                q->used = true;
            }
            else {
                closeTrip = true;       // only part of the pick fitted
            }
        }
        if (!closeTrip) current = rackLoc;      // go on to the next rack
    }

    if (trip->stops == nullptr) {
        reason = "no pickup could be planned for trip " +
            std::to_string(tripNo);
        delete trip;
        return nullptr;
    }

    // Step 3b / 4: nearest packing station from the last pickup
    string packingId;
    int packingDist = 0;
    if (!graph.findNearestOfType(lastRackLoc, LOC_PACKING, packingId,
        packingDist)) {
        reason = "no packing station can be reached from " + lastRackLoc;
        delete trip;
        return nullptr;
    }
    trip->packingId = packingId;
    endLocOut = packingId;              // the next trip starts here
    return trip;
}

// ===============================================================
// Step 5: legs, distance, weight and battery
// ===============================================================

// One leg per distinct rack (start -> rack1 -> rack2 ...) and a last
// leg to the packing station. For every leg:
//   battery += legConsumption(distance, rate, carried, capacity)
// 'carried' is 0 on the first leg and grows after every pickup; the
// last leg carries the whole trip weight. False if a route is missing.
bool PlanBuilder::fillTripLegs(Trip* t, Robot* robot,
    const string& startLoc) {
    double carried = 0.0;
    int distance = 0;
    double battery = 0.0;
    string current = startLoc;

    const Stop* s = t->stops;
    while (s != nullptr) {
        const string rackId = s->rackId;
        const string rackLoc = s->rackLocation;
        Route* route = graph.shortestRoute(current, rackLoc);
        if (route == nullptr) return false;     // t frees the legs it has
        appendLeg(t, route, carried);
        distance += route->totalDistance;
        battery += legConsumption(route->totalDistance, robot->batteryRate(),
            carried, robot->getCapacity());
        // the robot now picks up everything planned at this rack
        while (s != nullptr && s->rackId == rackId) {
            ProductNode* p = tree.searchProduct(s->productId);
            if (p != nullptr) carried += s->qty * p->unitWeight;
            s = s->next;
        }
        current = rackLoc;
    }

    Route* last = graph.shortestRoute(current, t->packingId);
    if (last == nullptr) return false;
    appendLeg(t, last, carried);
    distance += last->totalDistance;
    battery += legConsumption(last->totalDistance, robot->batteryRate(),
        carried, robot->getCapacity());

    t->totalDistance = distance;
    t->totalWeight = carried;
    t->batteryUse = battery;
    return true;
}

// ===============================================================
// Feasibility and comparison
// ===============================================================

// A plan may start only if battery >= total consumption + 10.
bool PlanBuilder::isFeasible(const PickingPlan* p, const Robot* r) const {
    return r->getBattery() + EPS >= p->totalBattery + SAFETY_RESERVE;
}

// Robot Selection Rule: fewest trips, then smallest total distance,
// then smallest RobotID. True if plan a is better than plan b.
bool PlanBuilder::isBetter(const PickingPlan* a,
    const PickingPlan* b) const {
    if (a->tripCount != b->tripCount) return a->tripCount < b->tripCount;
    if (a->totalDistance != b->totalDistance) {
        return a->totalDistance < b->totalDistance;
    }
    return compareIds(a->robotId, b->robotId) < 0;
}

// ===============================================================
// Building plans
// ===============================================================

// Build the plan of ONE robot (not filtered by battery here).
PickingPlan* PlanBuilder::buildPlanForRobot(const Order* o, Robot* r,
    bool allowPartial,
    string& reason) {
    PlannedPick* picks = allocatePicks(o, r->getLocation(), allowPartial,
        reason);
    if (picks == nullptr) return nullptr;

    PickingPlan* plan = new PickingPlan();
    plan->orderId = o->id;
    plan->robotId = r->getId();
    plan->partial = allowPartial;

    string current = r->getLocation();
    int tripNo = 1;
    while (hasUnusedPick(picks)) {
        string endLoc;
        Trip* trip = buildNextTrip(picks, r, current, tripNo, endLoc, reason);
        if (trip == nullptr) {
            delete plan;
            freePicks(picks);
            return nullptr;
        }
        if (!fillTripLegs(trip, r, current)) {
            reason = "no route exists for trip " + std::to_string(tripNo) +
                " of robot " + r->getId() + " (a pathway may be "
                "blocked)";
            delete trip;
            delete plan;
            freePicks(picks);
            return nullptr;
        }
        plan->addTrip(trip);
        current = endLoc;                   // next trip starts here
        tripNo++;
    }
    plan->recomputeTotals();
    freePicks(picks);
    return plan;
}

// Robot Selection Rule. Looks at every robot that is Available,
// allowed to carry the order and able to carry its heaviest unit,
// builds a plan for it, drops the plans the battery cannot do, and
// keeps the best. If no robot works, 'reason' says why.
PickingPlan* PlanBuilder::selectBestPlan(const Order* o, RobotList& robots,
    bool allowPartial,
    string& reason) {
    double totalWeight = o->remainingWeight(tree);
    double heaviest = o->heaviestRemainingUnit(tree);

    PickingPlan* best = nullptr;
    int availableCount = 0, eligibleCount = 0, canCarryCount = 0;
    string buildFailure = "";           // why no plan could be built
    string batteryRobot = "";           // best robot that lacks battery
    PickingPlan* bestTooWeak = nullptr; // its plan (kept for the message)
    double bestTooWeakBattery = 0.0;

    for (Robot* r = robots.getHead(); r != nullptr; r = r->next) {
        if (r->getStatus() != RS_AVAILABLE) continue;
        availableCount++;
        if (!r->isEligible(totalWeight, heaviest)) continue;
        eligibleCount++;
        if (!r->canCarryUnit(heaviest)) continue;
        canCarryCount++;

        string why;
        PickingPlan* plan = buildPlanForRobot(o, r, allowPartial, why);
        if (plan == nullptr) {
            if (buildFailure.empty()) buildFailure = why;
            continue;
        }
        if (!isFeasible(plan, r)) {
            // remember the best robot that only lacks battery
            if (bestTooWeak == nullptr || isBetter(plan, bestTooWeak)) {
                delete bestTooWeak;
                bestTooWeak = plan;
                batteryRobot = r->getId();
                bestTooWeakBattery = r->getBattery();
            }
            else {
                delete plan;
            }
            continue;
        }
        if (best == nullptr || isBetter(plan, best)) {
            delete best;
            best = plan;
        }
        else {
            delete plan;
        }
    }

    if (best != nullptr) {
        delete bestTooWeak;
        reason = "";
        return best;
    }

    // no robot can do it: explain the most specific reason
    if (availableCount == 0) {
        reason = "no robot is available (every robot is assigned, "
            "charging, waiting for charging or unavailable)";
    }
    else if (eligibleCount == 0) {
        reason = "no available robot is allowed to carry this order "
            "(total " + num1(totalWeight) + " kg, heaviest unit " +
            num1(heaviest) + " kg)";
    }
    else if (canCarryCount == 0) {
        reason = "no eligible robot can carry the heaviest single unit (" +
            num1(heaviest) + " kg): capacity too small";
    }
    else if (bestTooWeak != nullptr) {
        reason = "not enough battery: robot " + batteryRobot + " has " +
            num1(bestTooWeakBattery) + "% but its plan needs " +
            num1(bestTooWeak->totalBattery) + "% plus the " +
            num1(SAFETY_RESERVE) + "% safety reserve. Suggest "
            "charging " + batteryRobot;
    }
    else {
        reason = buildFailure.empty()
            ? "no plan could be built for this order" : buildFailure;
    }
    delete bestTooWeak;
    return nullptr;
}

// ===============================================================
// Walking the order queue (Op 1)
// ===============================================================

// Walk the queue FRONT to REAR without removing anything.
//   - empty order / missing product : print why, skip
//   - stock shortage                : print why, remember the FIRST such
//                                     order in shortageOrderOut, skip
//   - stock fine                    : selectBestPlan. Success -> return
//     the order and its plan. Failure (robot, battery, eligibility,
//     capacity, route) -> print why, set reasonOut and STOP, so that
//     later orders cannot overtake (strict first come, first served:
//     only a SHORTAGE lets later orders pass).
Order* PlanBuilder::findNextProcessableOrder(OrderSystem& os,
    RobotList& robots,
    PickingPlan*& planOut,
    Order*& shortageOrderOut,
    string& reasonOut) {
    planOut = nullptr;
    shortageOrderOut = nullptr;
    reasonOut = "";

    if (os.getQueue().isEmpty()) {
        reasonOut = "the order queue is empty";
        cout << "The order queue is empty.\n";
        return nullptr;
    }

    for (QueueNode* n = os.getQueue().frontNode(); n != nullptr;
        n = n->next) {
        Order* o = n->order;
        if (!o->hasRemaining()) {
            cout << "Order " << o->id << " skipped: nothing left to "
                << "deliver.\n";
            continue;
        }
        string missing = missingProduct(o, tree);
        if (!missing.empty()) {
            cout << "Order " << o->id << " skipped: product " << missing
                << " does not exist.\n";
            continue;
        }
        string why;
        if (!hasFullStock(o, why)) {
            cout << "Order " << o->id << " skipped: " << why
                << " (it keeps its place in the queue).\n";
            if (shortageOrderOut == nullptr) shortageOrderOut = o;
            continue;
        }
        PickingPlan* plan = selectBestPlan(o, robots, false, why);
        if (plan != nullptr) {
            planOut = plan;
            return o;
        }
        // strict FCFS: stop here, later orders must not overtake
        cout << "Order " << o->id << " cannot be planned: " << why << ".\n";
        reasonOut = why;
        return nullptr;
    }
    return nullptr;
}

// The user chose "reserve only the available quantity". Plan the
// order with what can be supplied; plan->partial = true when there
// really is a shortage.
PickingPlan* PlanBuilder::planPartial(Order* o, RobotList& robots,
    string& reason) {
    reason.clear();
    if (o == nullptr || !o->hasRemaining()) {
        reason = "the order has nothing left to deliver";
        return nullptr;
    }
    string missing = missingProduct(o, tree);
    if (!missing.empty()) {
        reason = "product " + missing + " does not exist";
        return nullptr;
    }
    int availableUnits = 0;
    for (const OrderItem* it = o->items; it != nullptr; it = it->next) {
        if (it->remaining() <= 0) continue;
        int a = tree.availableStock(it->productId);
        if (a > 0) availableUnits += a;
    }
    if (availableUnits == 0) {
        reason = "nothing is available: no product of this order has "
            "available stock";
        return nullptr;
    }
    string shortageReason;
    bool shortage = !hasFullStock(o, shortageReason);
    string planReason;
    PickingPlan* plan = selectBestPlan(o, robots, shortage, planReason);
    if (plan == nullptr) {
        reason = planReason.empty() ? shortageReason : planReason;
        return nullptr;
    }
    if (shortage) reason = shortageReason;
    return plan;                        // partial only if there is a shortage
}

// ===============================================================
// Reserving and assigning (Ops 9 and 10)
// ===============================================================

// ALL-OR-NOTHING: reserve every stop of the plan. If one reservation
// fails everything this order reserved is released again.
bool PlanBuilder::reservePlan(const PickingPlan* p) {
    for (const Trip* t = p->trips; t != nullptr; t = t->next) {
        for (const Stop* s = t->stops; s != nullptr; s = s->next) {
            if (s->collected) continue;
            if (!tree.reserveStock(s->productId, s->rackId, s->qty,
                p->orderId)) {
                tree.releaseOrderReservations(p->orderId);
                return false;
            }
        }
    }
    return true;
}

// Confirm a plan: reserve the stock, order Reserved, assign the robot,
// register the plan, order Assigned and out of the queue. If a step
// fails every earlier step is undone, so nothing stays half done.
// On true the plan belongs to the registry (the caller must NOT delete
// it); on false the caller still owns it.
bool PlanBuilder::confirmAssignment(Order* o, PickingPlan* p,
    RobotList& robots, OrderSystem& os,
    PlanRegistry& plans) {
    if (!reservePlan(p)) {
        return false;                           // nothing stays reserved
    }
    if (!os.setStatus(o->id, ORD_RESERVED)) {
        tree.releaseOrderReservations(o->id);
        return false;
    }
    if (!robots.assignRobot(p->robotId, o->id)) {
        tree.releaseOrderReservations(o->id);
        os.setStatus(o->id, ORD_PENDING);       // Reserved -> Pending
        return false;
    }
    if (!plans.add(p)) {
        robots.releaseRobot(p->robotId);
        tree.releaseOrderReservations(o->id);
        os.setStatus(o->id, ORD_PENDING);
        return false;
    }
    os.setStatus(o->id, ORD_ASSIGNED);
    os.getQueue().removeById(o->id);            // it is no longer waiting
    o->assignedRobotId = p->robotId;
    return true;
}
