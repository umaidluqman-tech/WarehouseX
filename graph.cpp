// graph.cpp - Module 1 (Member 1)
// Route (linked list), Graph (adjacency list), file loading,
// pathway management, BFS, Dijkstra and route display.
#include "graph.h"
#include "utils.h"
#include <iostream>
#include <fstream>
#include <climits>
using std::cout;
using std::ifstream;
using std::getline;

// ---------------------------------------------------------------
// Private linked-list queue used only by BFS (no STL allowed).
// ---------------------------------------------------------------
namespace {

struct LocQueueNode {
    Location* loc;
    LocQueueNode* next;
};

class LocQueue {
private:
    LocQueueNode* front;
    LocQueueNode* rear;
public:
    LocQueue() : front(nullptr), rear(nullptr) {}
    ~LocQueue() {                       // free whatever is still queued
        Location* dummy;
        while (dequeue(dummy)) {}
    }
    NO_COPY(LocQueue)

    // Add at the rear.
    void enqueue(Location* loc) {
        LocQueueNode* node = new LocQueueNode;
        node->loc = loc;
        node->next = nullptr;
        if (rear == nullptr) {          // queue was empty
            front = rear = node;
        } else {
            rear->next = node;
            rear = node;
        }
    }

    // Remove from the front. False if the queue is empty.
    bool dequeue(Location*& out) {
        if (front == nullptr) return false;
        LocQueueNode* old = front;
        out = old->loc;
        front = front->next;
        if (front == nullptr) rear = nullptr;   // queue became empty
        delete old;
        return true;
    }
};

// Prints one rejected-line message for the file loaders.
void printRejected(const string& file, int lineNo, const string& reason) {
    cout << "  [" << file << " line " << lineNo << "] REJECTED: "
         << reason << "\n";
}

} // end of anonymous namespace

// ===============================================================
// Route (singly linked list of stops)
// ===============================================================

Route::Route() : head(nullptr), tail(nullptr), stopCount(0),
                 totalDistance(0) {}

// Delete every RouteStop.
Route::~Route() {
    while (head != nullptr) {
        RouteStop* old = head;
        head = head->next;
        delete old;
    }
    tail = nullptr;
}

// Insert a stop at the front (used while walking prev[] backwards).
void Route::pushFront(const string& id) {
    RouteStop* stop = new RouteStop;
    stop->id = id;
    stop->next = head;
    head = stop;
    if (tail == nullptr) tail = stop;   // first stop is also the last
    stopCount++;
}

// Insert a stop at the back.
void Route::pushBack(const string& id) {
    RouteStop* stop = new RouteStop;
    stop->id = id;
    stop->next = nullptr;
    if (tail == nullptr) {
        head = tail = stop;
    } else {
        tail->next = stop;
        tail = stop;
    }
    stopCount++;
}

string Route::startId() const {
    return head == nullptr ? "" : head->id;
}

string Route::endId() const {
    return tail == nullptr ? "" : tail->id;
}

// ===============================================================
// Graph - construction / destruction / private helpers
// ===============================================================

Graph::Graph() : head(nullptr), locationCount(0) {}

Graph::~Graph() {
    clearAll();
}

// Free every Location and every Edge of its adjacency list.
void Graph::clearAll() {
    while (head != nullptr) {
        Location* loc = head;
        head = head->next;
        while (loc->edges != nullptr) {
            Edge* e = loc->edges;
            loc->edges = e->next;
            delete e;
        }
        delete loc;
    }
    locationCount = 0;
}

// Linear search of the location list.
Location* Graph::findLocation(const string& id) const {
    for (Location* p = head; p != nullptr; p = p->next) {
        if (p->id == id) return p;
    }
    return nullptr;
}

// Linear search of one adjacency list.
Edge* Graph::findEdge(Location* loc, const string& toId) const {
    if (loc == nullptr) return nullptr;
    for (Edge* e = loc->edges; e != nullptr; e = e->next) {
        if (e->toId == toId) return e;
    }
    return nullptr;
}

// Insert one directed edge at the front of from's adjacency list.
void Graph::addEdgeOneWay(Location* from, const string& toId, int d,
                          PathStatus st) {
    Edge* e = new Edge;
    e->toId = toId;
    e->distance = d;
    e->status = st;
    e->next = from->edges;
    from->edges = e;
}

// Unlink and delete the edge from -> toId. False if not found.
bool Graph::removeEdgeOneWay(Location* from, const string& toId) {
    Edge* prev = nullptr;
    Edge* cur = from->edges;
    while (cur != nullptr) {
        if (cur->toId == toId) {
            if (prev == nullptr) from->edges = cur->next;   // first node
            else prev->next = cur->next;
            delete cur;
            return true;
        }
        prev = cur;
        cur = cur->next;
    }
    return false;
}

// Change the status of BOTH copies of an undirected pathway.
bool Graph::setStatusBothWays(const string& a, const string& b,
                              PathStatus st) {
    Edge* ab = findEdge(findLocation(a), b);
    Edge* ba = findEdge(findLocation(b), a);
    if (ab == nullptr || ba == nullptr) return false;
    ab->status = st;
    ba->status = st;
    return true;
}

// Prepare the scratch fields before every BFS / Dijkstra run.
void Graph::resetScratch() {
    for (Location* p = head; p != nullptr; p = p->next) {
        p->dist = INT_MAX;
        p->hops = INT_MAX;
        p->done = false;
        p->prev = nullptr;
    }
}

// Dijkstra selection: among unfinished nodes with a known
// distance pick the smallest dist, then fewest hops, then the
// smaller ID (compareIds). This fixed order makes ties deterministic.
Location* Graph::pickClosestUnfinished() {
    Location* best = nullptr;
    for (Location* p = head; p != nullptr; p = p->next) {
        if (p->done || p->dist == INT_MAX) continue;
        if (best == nullptr) {
            best = p;
        } else if (p->dist < best->dist) {
            best = p;
        } else if (p->dist == best->dist) {
            if (p->hops < best->hops) {
                best = p;
            } else if (p->hops == best->hops &&
                       compareIds(p->id, best->id) < 0) {
                best = p;
            }
        }
    }
    return best;
}

// Dijkstra from 'start'. Stops as soon as 'target' is finalized
// (target == nullptr -> compute every reachable location).
// BLOCKED pathways are ignored. A predecessor is only replaced when
// the new route is strictly better (shorter, or equal with fewer
// locations), so on a full tie the predecessor finalized FIRST stays.
void Graph::runDijkstra(Location* start, Location* target) {
    resetScratch();
    start->dist = 0;
    start->hops = 1;

    while (true) {
        Location* u = pickClosestUnfinished();
        if (u == nullptr) break;            // nothing reachable is left
        u->done = true;                     // finalize u
        if (u == target) break;             // target is final: stop early

        for (Edge* e = u->edges; e != nullptr; e = e->next) {
            if (e->status == PATH_BLOCKED) continue;
            Location* v = findLocation(e->toId);
            if (v == nullptr || v->done) continue;
            if (e->distance > INT_MAX - u->dist) continue;  // overflow guard
            int newDist = u->dist + e->distance;
            int newHops = u->hops + 1;
            if (newDist < v->dist ||
                (newDist == v->dist && newHops < v->hops)) {
                v->dist = newDist;
                v->hops = newHops;
                v->prev = u;
            }
        }
    }
}

// ===============================================================
// Loading from files
// ===============================================================

// locations.txt  ->  ID,TYPE,Name
bool Graph::loadLocations(const string& fileName) {
    ifstream in(fileName.c_str());
    if (!in) {
        cout << "Error: cannot open " << fileName << ".\n";
        return false;
    }
    int lineNo = 0, loaded = 0, rejected = 0;
    string line;
    while (getline(in, line)) {
        lineNo++;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;   // blank / comment

        string parts[MAX_PARTS];
        int n = splitLine(line, ',', parts, MAX_PARTS);
        if (n != 3) {
            printRejected(fileName, lineNo,
                "expected 3 fields (ID,TYPE,Name) but found " +
                std::to_string(n) + ": " + line);
            rejected++;
            continue;
        }
        string id = toUpperCase(parts[0]);
        LocationType type;
        if (!isValidId(id, "L")) {
            printRejected(fileName, lineNo,
                "invalid ID '" + parts[0] + "' (must be L + digits)");
            rejected++;
        } else if (!stringToLocationType(parts[1], type)) {
            printRejected(fileName, lineNo,
                "invalid type '" + parts[1] +
                "' (use RACK, PACKING or CHARGING)");
            rejected++;
        } else if (parts[2].empty()) {
            printRejected(fileName, lineNo, "location name is empty");
            rejected++;
        } else if (findLocation(id) != nullptr) {
            printRejected(fileName, lineNo, "duplicate ID " + id);
            rejected++;
        } else {
            addLocation(id, parts[2], type);
            loaded++;
        }
    }
    cout << fileName << ": " << loaded << " location(s) loaded, "
         << rejected << " line(s) rejected.\n";
    return locationCount > 0;
}

// pathways.txt  ->  ID1,ID2,distance,STATUS
bool Graph::loadPathways(const string& fileName) {
    ifstream in(fileName.c_str());
    if (!in) {
        cout << "Error: cannot open " << fileName << ".\n";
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
        if (n != 4) {
            printRejected(fileName, lineNo,
                "expected 4 fields (ID1,ID2,distance,STATUS) but found " +
                std::to_string(n) + ": " + line);
            rejected++;
            continue;
        }
        string a = toUpperCase(parts[0]);
        string b = toUpperCase(parts[1]);
        string statusText = toUpperCase(parts[3]);
        Location* la = findLocation(a);
        Location* lb = findLocation(b);
        int d = 0;

        if (la == nullptr) {
            printRejected(fileName, lineNo,
                "location " + a + " does not exist (missing endpoint)");
            rejected++;
        } else if (lb == nullptr) {
            printRejected(fileName, lineNo,
                "location " + b + " does not exist (missing endpoint)");
            rejected++;
        } else if (a == b) {
            printRejected(fileName, lineNo,
                "self-connection " + a + "-" + b + " is not allowed");
            rejected++;
        } else if (!parseInt(parts[2], d)) {
            printRejected(fileName, lineNo,
                "distance '" + parts[2] + "' is not a whole number");
            rejected++;
        } else if (d <= 0) {
            printRejected(fileName, lineNo,
                "distance must be greater than 0 (found " +
                std::to_string(d) + ")");
            rejected++;
        } else if (statusText != "OPEN" && statusText != "BLOCKED") {
            printRejected(fileName, lineNo,
                "invalid status '" + parts[3] + "' (use OPEN or BLOCKED)");
            rejected++;
        } else if (findEdge(la, b) != nullptr) {
            printRejected(fileName, lineNo,
                "duplicate pathway " + a + "-" + b);
            rejected++;
        } else {
            PathStatus st = (statusText == "OPEN") ? PATH_OPEN : PATH_BLOCKED;
            addEdgeOneWay(la, b, d, st);        // undirected: stored twice
            addEdgeOneWay(lb, a, d, st);
            loaded++;
        }
    }
    cout << fileName << ": " << loaded << " pathway(s) loaded, "
         << rejected << " line(s) rejected.\n";
    return true;
}

// ===============================================================
// Menu operations (add / remove / block / reopen / show / search)
// ===============================================================

// Add a new location at the END of the list (keeps file order).
bool Graph::addLocation(const string& id, const string& name,
                        LocationType type) {
    if (!isValidId(id, "L")) {
        cout << "Cannot add location: ID '" << id
             << "' must be 'L' followed by digits.\n";
        return false;
    }
    if (name.empty()) {
        cout << "Cannot add location: name is empty.\n";
        return false;
    }
    if (findLocation(id) != nullptr) {
        cout << "Cannot add location: ID " << id << " already exists.\n";
        return false;
    }
    Location* node = new Location;
    node->id = id;
    node->name = name;
    node->type = type;
    node->edges = nullptr;
    node->next = nullptr;
    node->dist = INT_MAX;
    node->hops = INT_MAX;
    node->done = false;
    node->prev = nullptr;
    if (head == nullptr) {
        head = node;
    } else {
        Location* last = head;
        while (last->next != nullptr) last = last->next;
        last->next = node;
    }
    locationCount++;
    return true;
}

// Add an OPEN pathway between two existing locations.
bool Graph::addPathway(const string& a, const string& b, int d) {
    Location* la = findLocation(a);
    Location* lb = findLocation(b);
    if (la == nullptr) {
        cout << "Cannot add pathway: location " << a << " does not exist.\n";
        return false;
    }
    if (lb == nullptr) {
        cout << "Cannot add pathway: location " << b << " does not exist.\n";
        return false;
    }
    if (a == b) {
        cout << "Cannot add pathway: a location cannot connect to itself.\n";
        return false;
    }
    if (d <= 0) {
        cout << "Cannot add pathway: distance must be greater than 0.\n";
        return false;
    }
    if (findEdge(la, b) != nullptr) {
        cout << "Cannot add pathway: " << a << "-" << b
             << " already exists.\n";
        return false;
    }
    addEdgeOneWay(la, b, d, PATH_OPEN);     // stored in both lists
    addEdgeOneWay(lb, a, d, PATH_OPEN);
    return true;
}

// Delete the pathway from BOTH adjacency lists.
bool Graph::removePathway(const string& a, const string& b) {
    Location* la = findLocation(a);
    Location* lb = findLocation(b);
    if (la == nullptr || lb == nullptr) {
        cout << "Cannot remove pathway: location "
             << (la == nullptr ? a : b) << " does not exist.\n";
        return false;
    }
    if (findEdge(la, b) == nullptr) {
        cout << "Cannot remove pathway: " << a << "-" << b
             << " does not exist.\n";
        return false;
    }
    removeEdgeOneWay(la, b);
    removeEdgeOneWay(lb, a);
    return true;
}

// Keep the pathway but mark it BLOCKED. Refuses when it does not
// exist or is already blocked, so a successful call always means
// OPEN -> BLOCKED (Module 8 relies on this).
bool Graph::blockPathway(const string& a, const string& b) {
    PathStatus st;
    if (!getPathwayStatus(a, b, st)) {
        cout << "Cannot block: pathway " << a << "-" << b
             << " does not exist.\n";
        return false;
    }
    if (st == PATH_BLOCKED) {
        cout << "Cannot block: pathway " << a << "-" << b
             << " is already blocked.\n";
        return false;
    }
    return setStatusBothWays(a, b, PATH_BLOCKED);
}

// BLOCKED -> OPEN. Refuses if missing or not blocked.
bool Graph::reopenPathway(const string& a, const string& b) {
    PathStatus st;
    if (!getPathwayStatus(a, b, st)) {
        cout << "Cannot reopen: pathway " << a << "-" << b
             << " does not exist.\n";
        return false;
    }
    if (st == PATH_OPEN) {
        cout << "Cannot reopen: pathway " << a << "-" << b
             << " is not blocked.\n";
        return false;
    }
    return setStatusBothWays(a, b, PATH_OPEN);
}

// Print every location with its connections; BLOCKED ones are marked.
void Graph::displayAll() const {
    cout << "\n===== Warehouse layout (" << locationCount
         << " locations) =====\n";
    if (head == nullptr) {
        cout << "(no locations loaded)\n";
        return;
    }
    for (Location* p = head; p != nullptr; p = p->next) {
        cout << p->id << "  [" << locationTypeToString(p->type) << "]  "
             << p->name << "\n";
        if (p->edges == nullptr) {
            cout << "      (no connections)\n";
            continue;
        }
        cout << "      -> ";
        for (Edge* e = p->edges; e != nullptr; e = e->next) {
            cout << e->toId << "(" << e->distance << ")";
            if (e->status == PATH_BLOCKED) cout << " [BLOCKED]";
            if (e->next != nullptr) cout << ", ";
        }
        cout << "\n";
    }
}

// Print the details of one location.
bool Graph::searchLocation(const string& id) const {
    Location* loc = findLocation(id);
    if (loc == nullptr) {
        cout << "Location " << id << " does not exist.\n";
        return false;
    }
    int connections = 0;
    for (Edge* e = loc->edges; e != nullptr; e = e->next) connections++;
    cout << "Location " << loc->id << "\n"
         << "  Name:        " << loc->name << "\n"
         << "  Type:        " << locationTypeToString(loc->type) << "\n"
         << "  Connections: " << connections << "\n";
    for (Edge* e = loc->edges; e != nullptr; e = e->next) {
        cout << "    " << loc->id << " - " << e->toId << "  distance "
             << e->distance
             << (e->status == PATH_BLOCKED ? "  [BLOCKED]" : "  [OPEN]")
             << "\n";
    }
    return true;
}

// ===============================================================
// Simple queries used by other modules
// ===============================================================

bool Graph::locationExists(const string& id) const {
    return findLocation(id) != nullptr;
}

bool Graph::getLocationType(const string& id, LocationType& out) const {
    Location* loc = findLocation(id);
    if (loc == nullptr) return false;
    out = loc->type;
    return true;
}

bool Graph::getPathwayStatus(const string& a, const string& b,
                             PathStatus& out) const {
    Edge* e = findEdge(findLocation(a), b);
    if (e == nullptr) return false;
    out = e->status;
    return true;
}

// ===============================================================
// Algorithms
// ===============================================================

// BFS reachability. BLOCKED pathways are ignored.
bool Graph::isConnected(const string& from, const string& to) {
    Location* start = findLocation(from);
    Location* target = findLocation(to);
    if (start == nullptr) {
        cout << "Start location " << from << " does not exist.\n";
    }
    if (target == nullptr) {
        cout << "End location " << to << " does not exist.\n";
    }
    if (start == nullptr || target == nullptr) return false;

    resetScratch();                 // 'done' now means "visited"
    LocQueue queue;                 // freed automatically on return
    start->done = true;
    queue.enqueue(start);
    bool found = (start == target);

    Location* u = nullptr;
    while (!found && queue.dequeue(u)) {
        for (Edge* e = u->edges; e != nullptr; e = e->next) {
            if (e->status == PATH_BLOCKED) continue;
            Location* v = findLocation(e->toId);
            if (v == nullptr || v->done) continue;
            v->done = true;
            v->prev = u;
            if (v == target) { found = true; break; }
            queue.enqueue(v);
        }
    }
    return found;
}

// Shortest route as a new Route (caller deletes it).
Route* Graph::shortestRoute(const string& from, const string& to) {
    Location* start = findLocation(from);
    Location* target = findLocation(to);
    if (start == nullptr || target == nullptr) return nullptr;

    runDijkstra(start, target);
    if (target->dist == INT_MAX) return nullptr;        // unreachable

    Route* route = new Route();
    // Walk prev[] from the target back to the start. pushFront keeps
    // the final order start -> end. from == to gives one stop.
    for (Location* p = target; p != nullptr; p = p->prev) {
        route->pushFront(p->id);
    }
    route->totalDistance = target->dist;
    return route;
}

// Only the distance - no Route object is created.
int Graph::shortestDistance(const string& from, const string& to) {
    Location* start = findLocation(from);
    Location* target = findLocation(to);
    if (start == nullptr || target == nullptr) return NO_ROUTE;

    runDijkstra(start, target);
    return (target->dist == INT_MAX) ? NO_ROUTE : target->dist;
}

// Run Dijkstra ONCE to the end, then scan for the nearest location
// of the wanted type (tie -> smaller ID by compareIds).
bool Graph::findNearestOfType(const string& from, LocationType t,
                              string& outId, int& outDist) {
    Location* start = findLocation(from);
    if (start == nullptr) return false;

    runDijkstra(start, nullptr);
    Location* best = nullptr;
    for (Location* p = head; p != nullptr; p = p->next) {
        if (p->type != t || p->dist == INT_MAX) continue;
        if (best == nullptr || p->dist < best->dist ||
            (p->dist == best->dist && compareIds(p->id, best->id) < 0)) {
            best = p;
        }
    }
    if (best == nullptr) return false;
    outId = best->id;
    outDist = best->dist;
    return true;
}

// True if every consecutive pair of the route is an OPEN pathway.
bool Graph::isRouteOpen(const Route* r) const {
    if (r == nullptr || r->first() == nullptr) return false;
    const RouteStop* cur = r->first();
    while (cur->next != nullptr) {
        PathStatus st;
        if (!getPathwayStatus(cur->id, cur->next->id, st)) return false;
        if (st != PATH_OPEN) return false;
        cur = cur->next;
    }
    return true;                    // a 1-stop route has no pairs: open
}

// Print "L01 -> L02 -> L06 -> L08 (total 11)".
void Graph::displayRoute(const Route* r) const {
    if (r == nullptr || r->first() == nullptr) {
        cout << "No route.\n";
        return;
    }
    for (const RouteStop* p = r->first(); p != nullptr; p = p->next) {
        cout << p->id;
        if (p->next != nullptr) cout << " -> ";
    }
    cout << " (total " << r->totalDistance << ")\n";
}
