// rack_registry.cpp - Module 1 (Member 1)
// Maps RackID -> LocationID. Loaded from racks.txt (RackID,LocationID).
#include "rack_registry.h"
#include "utils.h"
#include <iostream>
#include <fstream>
using std::cout;
using std::ifstream;
using std::getline;

RackRegistry::RackRegistry() : head(nullptr) {}

RackRegistry::~RackRegistry() {
    clearAll();
}

// Delete every node of the list.
void RackRegistry::clearAll() {
    while (head != nullptr) {
        RackLocNode* old = head;
        head = head->next;
        delete old;
    }
}

// Read racks.txt. Several racks may share one RACK location.
bool RackRegistry::loadRacks(const string& fileName, const Graph& g) {
    ifstream in(fileName.c_str());
    if (!in) {
        cout << "Error: cannot open " << fileName << ".\n";
        return false;
    }
    RackLocNode* tail = nullptr;        // keep file order
    for (RackLocNode* p = head; p != nullptr; p = p->next) tail = p;

    int lineNo = 0, loaded = 0, rejected = 0;
    string line;
    while (getline(in, line)) {
        lineNo++;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        string parts[MAX_PARTS];
        int n = splitLine(line, ',', parts, MAX_PARTS);
        string reason = "";
        string rackId = toUpperCase(parts[0]);
        string locId = toUpperCase(parts[1]);
        LocationType type;

        if (n != 2) {
            reason = "expected 2 fields (RackID,LocationID) but found " +
                     std::to_string(n);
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

// Linear search by rack ID.
bool RackRegistry::rackExists(const string& rackId) const {
    for (RackLocNode* p = head; p != nullptr; p = p->next) {
        if (p->rackId == rackId) return true;
    }
    return false;
}

// Location of a rack. False if the rack is unknown.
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
