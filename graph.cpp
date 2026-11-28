// graph.cpp - Module 1 (Member 1)
// Route (linked list), Graph (adjacency list), file loading,
// pathway management, BFS, Dijkstra and route display.
#include "graph.h"
#include "utils.h"
#include <iostream>
#include <fstream>
#include <climits>      // provides INT_MAX (used as infinity in Dijkstra)
using namespace std;

// ---------------------------------------------------------------
// Private linked-list queue used only by BFS (no STL allowed).
// ---------------------------------------------------------------
struct LocQueueNode {
    Location* loc;      // pointer to a warehouse location node
    LocQueueNode* next; // next node in the queue
};

class LocQueue {
private:
    LocQueueNode* front; // oldest item (removed first - FIFO)
    LocQueueNode* rear;  // newest item (added at the back)
public:
    LocQueue() : front(nullptr), rear(nullptr) {}
    ~LocQueue() {                        // free any leftover nodes to avoid memory leaks
        Location* dummy;
        while (dequeue(dummy)) {}
    }
    NO_COPY(LocQueue)                    // prevents shallow-copy / double-delete bugs

        // Add a location at the rear of the queue (O(1) time).
        void enqueue(Location* loc) {
        LocQueueNode* node = new LocQueueNode;
        node->loc = loc;
        node->next = nullptr;
        if (rear == nullptr) {           // queue was empty: both pointers point to new node
            front = rear = node;
        }
        else {
            rear->next = node;           // link old rear to new node
            rear = node;                 // update rear pointer
        }
    }

    // Remove and return the front location (O(1) time). False if empty.
    bool dequeue(Location*& out) {
        if (front == nullptr) return false;
        LocQueueNode* old = front;       // save front node so we can delete it
        out = old->loc;                  // return stored location pointer
        front = front->next;             // move front to the next node
        if (front == nullptr) rear = nullptr; // queue became empty
        delete old;                      // free memory
        return true;
    }
};

// Prints one rejected-line message for the file loaders.
static void printRejected(const string& file, int lineNo, const string& reason) {
    cout << "  [" << file << " line " << lineNo << "] REJECTED: "
        << reason << "\n";
}

// ===============================================================
// Route (singly linked list of stops)
// ===============================================================

Route::Route() : head(nullptr), tail(nullptr), stopCount(0),
totalDistance(0) {}

// Destructor: walk the linked list and delete every RouteStop node.
Route::~Route() {
    while (head != nullptr) {
        RouteStop* old = head;
        head = head->next;
        delete old;
    }
    tail = nullptr;
}

// Insert a stop at the front (O(1)).
// Used when backtracking prev[] pointers from destination back to start.
void Route::pushFront(const string& id) {
    RouteStop* stop = new RouteStop;
    stop->id = id;
    stop->next = head;
    head = stop;
    if (tail == nullptr) tail = stop;   // first stop is also the last
    stopCount++;
}

// Insert a stop at the back (O(1) using tail pointer).
void Route::pushBack(const string& id) {
    RouteStop* stop = new RouteStop;
    stop->id = id;
    stop->next = nullptr;
    if (tail == nullptr) {
        head = tail = stop;
    }
    else {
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

// Free every Location node and every Edge node in its adjacency list.
void Graph::clearAll() {
    while (head != nullptr) {
        Location* loc = head;
        head = head->next;
        while (loc->edges != nullptr) { // delete all outgoing edges first
            Edge* e = loc->edges;
            loc->edges = e->next;
            delete e;
        }
        delete loc;                     // then delete the location itself
    }
    locationCount = 0;
}

// Linear search of the location linked list by ID (O(V)).
Location* Graph::findLocation(const string& id) const {
    for (Location* p = head; p != nullptr; p = p->next) {
        if (p->id == id) return p;
    }
    return nullptr;
}

// Linear search of one location's adjacency list for a neighbor (O(degree)).
Edge* Graph::findEdge(Location* loc, const string& toId) const {
    if (loc == nullptr) return nullptr;
    for (Edge* e = loc->edges; e != nullptr; e = e->next) {
        if (e->toId == toId) return e;
    }
    return nullptr;
}

// Insert one directed edge at the front of from's adjacency list (O(1)).
void Graph::addEdgeOneWay(Location* from, const string& toId, int d,
    PathStatus st) {
    Edge* e = new Edge;
    e->toId = toId;
    e->distance = d;
    e->status = st;
    e->next = from->edges;              // point new edge to current first edge
    from->edges = e;                    // make new edge the head of the list
}

// Unlink and delete the edge from -> toId. Returns false if not found.
bool Graph::removeEdgeOneWay(Location* from, const string& toId) {
    Edge* prev = nullptr;
    Edge* cur = from->edges;
    while (cur != nullptr) {
        if (cur->toId == toId) {
            if (prev == nullptr) from->edges = cur->next;   // removing first edge
            else prev->next = cur->next;                    // bypass deleted edge
            delete cur;
            return true;
        }
        prev = cur;
        cur = cur->next;
    }
    return false;
}

// Change the status (OPEN / BLOCKED) of BOTH directions of an undirected pathway.
bool Graph::setStatusBothWays(const string& a, const string& b,
    PathStatus st) {
    Edge* ab = findEdge(findLocation(a), b);
    Edge* ba = findEdge(findLocation(b), a);
    if (ab == nullptr || ba == nullptr) return false;
    ab->status = st;
    ba->status = st;
    return true;
}

// Reset temporary traversal fields before every BFS or Dijkstra run.
void Graph::resetScratch() {
    for (Location* p = head; p != nullptr; p = p->next) {
        p->dist = INT_MAX;              // infinity = not reached yet
        p->hops = INT_MAX;              // stop count for tie-breaking
        p->done = false;                // visited / finalized flag
        p->prev = nullptr;              // parent pointer to reconstruct path
    }
}

// Helper for Dijkstra tie-breaking:
// Returns true if 'candidate' is better than 'best'.
// Rule: 1) smaller distance, 2) fewer stops (hops), 3) smaller ID.
static bool isBetterCandidate(const Location* candidate, const Location* best) {
    if (best == nullptr) return true;
    if (candidate->dist != best->dist) return candidate->dist < best->dist;
    if (candidate->hops != best->hops) return candidate->hops < best->hops;
    return compareIds(candidate->id, best->id) < 0;
}

// Pick the unvisited reachable node with the best distance/tie-break (O(V)).
Location* Graph::pickClosestUnfinished() {
    Location* best = nullptr;
    for (Location* p = head; p != nullptr; p = p->next) {
        if (p->done || p->dist == INT_MAX) continue; // skip finalized or unreachable nodes
        if (isBetterCandidate(p, best)) {
            best = p;
        }
    }
    return best;
}

// Dijkstra's Shortest Path Algorithm from 'start' (O(V^2 + E)).
// Stops early once 'target' is finalized (or visits all if target == nullptr).
// Ignores BLOCKED pathways.
void Graph::runDijkstra(Location* start, Location* target) {
    resetScratch();
    start->dist = 0;                    // distance to start is 0
    start->hops = 1;                    // start itself counts as 1 stop

    while (true) {
        Location* u = pickClosestUnfinished();
        if (u == nullptr) break;        // no more reachable locations left
        u->done = true;                 // finalize shortest distance to u
        if (u == target) break;         // target is finalized: stop early

        // Relax all open outgoing pathways from u
        for (Edge* e = u->edges; e != nullptr; e = e->next) {
            if (e->status == PATH_BLOCKED) continue; // skip blocked pathways
            Location* v = findLocation(e->toId);
            if (v == nullptr || v->done) continue;
            if (e->distance > INT_MAX - u->dist) continue; // prevent integer overflow

            int newDist = u->dist + e->distance;
            int newHops = u->hops + 1;
            // Replace path if strictly shorter, or equal distance with fewer stops
            if (newDist < v->dist ||
                (newDist == v->dist && newHops < v->hops)) {
                v->dist = newDist;
                v->hops = newHops;
                v->prev = u;            // remember u so we can trace route back
            }
        }
    }
}

// ===============================================================
// Loading from files
// ===============================================================

// Load locations from locations.txt -> Format: ID,TYPE,Name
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
        line = trim(line);              // strip leading/trailing spaces & '\r'
        if (line.empty() || line[0] == '#') continue; // skip blank or comment lines

        string parts[MAX_PARTS];
        int n = splitLine(line, ',', parts, MAX_PARTS); // split CSV line by comma
        if (n != 3) {
            printRejected(fileName, lineNo,
                "expected 3 fields (ID,TYPE,Name) but found " +
                to_string(n) + ": " + line);
            rejected++;
            continue;
        }
        string id = toUpperCase(parts[0]);
        LocationType type;
        if (!isValidId(id, "L")) {
            printRejected(fileName, lineNo,
                "invalid ID '" + parts[0] + "' (must be L + digits)");
            rejected++;
        }
        else if (!stringToLocationType(parts[1], type)) {
            printRejected(fileName, lineNo,
                "invalid type '" + parts[1] +
                "' (use RACK, PACKING or CHARGING)");
            rejected++;
        }
        else if (parts[2].empty()) {
            printRejected(fileName, lineNo, "location name is empty");
            rejected++;
        }
        else if (findLocation(id) != nullptr) {
            printRejected(fileName, lineNo, "duplicate ID " + id);
            rejected++;
        }
        else {
            addLocation(id, parts[2], type);
            loaded++;
        }
    }
    cout << fileName << ": " << loaded << " location(s) loaded, "
        << rejected << " line(s) rejected.\n";
    return locationCount > 0;
}

// Load pathways from pathways.txt -> Format: ID1,ID2,distance,STATUS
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
        line = trim(line);              // strip leading/trailing spaces & '\r'
        if (line.empty() || line[0] == '#') continue; // skip blank or comment lines

        string parts[MAX_PARTS];
        int n = splitLine(line, ',', parts, MAX_PARTS);
        if (n != 4) {
            printRejected(fileName, lineNo,
                "expected 4 fields (ID1,ID2,distance,STATUS) but found " +
                to_string(n) + ": " + line);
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
        }
        else if (lb == nullptr) {
            printRejected(fileName, lineNo,
                "location " + b + " does not exist (missing endpoint)");
            rejected++;
        }
        else if (a == b) {
            printRejected(fileName, lineNo,
                "self-connection " + a + "-" + b + " is not allowed");
            rejected++;
        }
        else if (!parseInt(parts[2], d)) {
            printRejected(fileName, lineNo,
                "distance '" + parts[2] + "' is not a whole number");
            rejected++;
        }
        else if (d <= 0) {
            printRejected(fileName, lineNo,
                "distance must be greater than 0 (found " +
                to_string(d) + ")");
            rejected++;
        }
        else if (statusText != "OPEN" && statusText != "BLOCKED") {
            printRejected(fileName, lineNo,
                "invalid status '" + parts[3] + "' (use OPEN or BLOCKED)");
            rejected++;
        }
        else if (findEdge(la, b) != nullptr) {
            printRejected(fileName, lineNo,
                "duplicate pathway " + a + "-" + b);
            rejected++;
        }
        else {
            PathStatus st = (statusText == "OPEN") ? PATH_OPEN : PATH_BLOCKED;
            addEdgeOneWay(la, b, d, st); // undirected pathway: add in both directions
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

// Add a new location at the END of the linked list (keeps file order).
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
    }
    else {
        Location* last = head;
        while (last->next != nullptr) last = last->next;
        last->next = node;
    }
    locationCount++;
    return true;
}

// Add a new OPEN undirected pathway between two existing locations.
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
    addEdgeOneWay(la, b, d, PATH_OPEN); // add edge in both adjacency lists
    addEdgeOneWay(lb, a, d, PATH_OPEN);
    return true;
}

// Permanently delete a pathway from BOTH adjacency lists.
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

// Keep the edge in memory but mark it BLOCKED (used by Module 8 undo).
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

// Change a BLOCKED pathway back to OPEN.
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

// Print every location and all its outgoing connections.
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

// Search for one location by ID and print its details and edges.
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

// Breadth-First Search (BFS) reachability check (O(V + E)).
// Uses our manual LocQueue and ignores BLOCKED pathways.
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

    resetScratch();                 // 'done' acts as the "visited" flag
    LocQueue queue;                 // destructor frees memory automatically
    start->done = true;
    queue.enqueue(start);
    bool found = (start == target);

    Location* u = nullptr;
    while (!found && queue.dequeue(u)) {
        for (Edge* e = u->edges; e != nullptr; e = e->next) {
            if (e->status == PATH_BLOCKED) continue; // ignore blocked pathways
            Location* v = findLocation(e->toId);
            if (v == nullptr || v->done) continue;   // skip already visited nodes
            v->done = true;
            v->prev = u;
            if (v == target) { found = true; break; }
            queue.enqueue(v);
        }
    }
    return found;
}

// Compute the shortest weighted route using Dijkstra (caller deletes Route*).
Route* Graph::shortestRoute(const string& from, const string& to) {
    Location* start = findLocation(from);
    Location* target = findLocation(to);
    if (start == nullptr || target == nullptr) return nullptr;

    runDijkstra(start, target);
    if (target->dist == INT_MAX) return nullptr;     // no open route exists

    Route* route = new Route();
    // Walk prev[] pointers backwards from target to start.
    // pushFront inserts at head so the final list is ordered start -> target.
    for (Location* p = target; p != nullptr; p = p->prev) {
        route->pushFront(p->id);
    }
    route->totalDistance = target->dist;
    return route;
}

// Return only the shortest distance (or NO_ROUTE if unreachable).
int Graph::shortestDistance(const string& from, const string& to) {
    Location* start = findLocation(from);
    Location* target = findLocation(to);
    if (start == nullptr || target == nullptr) return NO_ROUTE;

    runDijkstra(start, target);
    return (target->dist == INT_MAX) ? NO_ROUTE : target->dist;
}

// Run Dijkstra once from 'start', then pick the nearest location of type 't'
// (e.g., nearest PACKING or CHARGING location). Ties break by smaller ID.
bool Graph::findNearestOfType(const string& from, LocationType t,
    string& outId, int& outDist) {
    Location* start = findLocation(from);
    if (start == nullptr) return false;

    runDijkstra(start, nullptr);    // compute distances to all reachable locations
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

// Verify that every consecutive edge along a saved route is still OPEN.
bool Graph::isRouteOpen(const Route* r) const {
    if (r == nullptr || r->first() == nullptr) return false;
    const RouteStop* cur = r->first();
    while (cur->next != nullptr) {
        PathStatus st;
        if (!getPathwayStatus(cur->id, cur->next->id, st)) return false;
        if (st != PATH_OPEN) return false;
        cur = cur->next;
    }
    return true;                    // 1-stop route has no edges to check
}

// Print route as "L01 -> L02 -> L06 -> L08 (total 11)".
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