// rack_registry.cpp - Module 1 (Member 1)
// Singly linked list mapping RackID (RK##) -> LocationID (L##).
// Loaded from racks.txt (format: RackID,LocationID).
#include "rack_registry.h"
#include "utils.h"
#include <iostream>
#include <fstream>
using namespace std;

RackRegistry::RackRegistry() : head(nullptr) {}

RackRegistry::~RackRegistry() {
    clearAll();
}

// Walk the linked list and delete every RackLocNode to prevent memory leaks.
void RackRegistry::clearAll() {
    while (head != nullptr) {
        RackLocNode* old = head;
        head = head->next;
        delete old;
    }
}

// Load rack-to-location mappings from racks.txt.
// Validates ID format (RK + digits), uniqueness, and that the target location is type RACK.
bool RackRegistry::loadRacks(const string& fileName, const Graph& g) {
    ifstream in(fileName.c_str());
    if (!in) {
        cout << "Error: cannot open " << fileName << ".\n";
        return false;
    }
    RackLocNode* tail = nullptr;        // keep tail pointer to preserve file order
    for (RackLocNode* p = head; p != nullptr; p = p->next) tail = p;

    int lineNo = 0, loaded = 0, rejected = 0;
    string line;
    while (getline(in, line)) {
        lineNo++;
        line = trim(line);              // strip whitespace and '\r'
        if (line.empty() || line[0] == '#') continue;

        string parts[MAX_PARTS];
        int n = splitLine(line, ',', parts, MAX_PARTS);
        string reason = "";
        string rackId = toUpperCase(parts[0]);
        string locId = toUpperCase(parts[1]);
        LocationType type;

        if (n != 2) {
            reason = "expected 2 fields (RackID,LocationID) but found " +
                     to_string(n);
        } else if (!isValidId(rackId, "RK")) {
            reason = "invalid rack ID '" + parts[0] + "' (must be RK + digits)";
        } else if (rackExists(rackId)) {
            reason = "duplicate rack ID " + rackId;
        } else if (!g.locationExists(locId)) {
            reason = "location " + locId + " does not exist";
        } else if (!g.getLocationType(locId, type) || type != LOC_RACK) {
            reason = "location " + locId + " is not of type RACK";
        }

        if (!reason.empty()) {
            cout << "  [" << fileName << " line " << lineNo
                 << "] REJECTED: " << reason << "\n";
            rejected++;
            continue;
        }
        // Append valid mapping node to the end of the linked list
        RackLocNode* node = new RackLocNode;
        node->rackId = rackId;
        node->locationId = locId;
        node->next = nullptr;
        if (tail == nullptr) head = node;
        else tail->next = node;
        tail = node;
        loaded++;
    }
    cout << fileName << ": " << loaded << " rack(s) loaded, "
         << rejected << " line(s) rejected.\n";
    return true;
}

// Linear search to check if a rack ID is registered (O(R)).
bool RackRegistry::rackExists(const string& rackId) const {
    for (RackLocNode* p = head; p != nullptr; p = p->next) {
        if (p->rackId == rackId) return true;
    }
    return false;
}

// Look up the warehouse location ID (L##) where a rack is installed (O(R)).
bool RackRegistry::getLocationOfRack(const string& rackId,
                                     string& locationOut) const {
    for (RackLocNode* p = head; p != nullptr; p = p->next) {
        if (p->rackId == rackId) {
            locationOut = p->locationId;
            return true;
        }
    }
    return false;
}