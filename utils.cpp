// utils.cpp - Shared string helpers, ID validation, deterministic ID
// comparison, enum conversions, safe console readers, and battery formula.
#include "utils.h"
#include <iostream>
using namespace std;

// Helper to check if a character is an ASCII digit ('0'-'9').
static bool isDigitChar(char c) {
    return c >= '0' && c <= '9';
}

// ===============================================================
// String helpers & parsing
// ===============================================================

// Remove leading and trailing whitespace characters (' ', '\t', '\r', '\n').
string trim(const string& s) {
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

// Convert every lowercase letter ('a'-'z') to uppercase ('A'-'Z') using ASCII shift.
string toUpperCase(const string& s) {
    string res = s;
    for (size_t i = 0; i < res.size(); i++) {
        if (res[i] >= 'a' && res[i] <= 'z') {
            res[i] = res[i] - 'a' + 'A';
        }
    }
    return res;
}

// Split a CSV line by 'sep' into parts[] up to maxParts pieces, trimming each field.
int splitLine(const string& line, char sep, string parts[], int maxParts) {
    if (maxParts <= 0) return 0;
    int count = 0;
    size_t start = 0;
    while (count < maxParts) {
        size_t pos = line.find(sep, start);
        if (pos == string::npos) {
            parts[count++] = trim(line.substr(start));
            break;
        }
        parts[count++] = trim(line.substr(start, pos - start));
        start = pos + 1;
        // Handle trailing separator at the very end of the line
        if (start == line.size() && count < maxParts) {
            parts[count++] = "";
            break;
        }
    }
    return count;
}

// Return true if s is non-empty and every character is a digit ('0'-'9').
bool isPositiveInteger(const string& s) {
    if (s.empty()) return false;
    for (size_t i = 0; i < s.size(); i++) {
        if (!isDigitChar(s[i])) return false;
    }
    return true;
}

// Return true if id starts with exact 'prefix' (e.g., "L", "RK") followed by 1+ digits.
bool isValidId(const string& id, const string& prefix) {
    if (prefix.empty() || id.size() <= prefix.size()) return false;
    if (id.compare(0, prefix.size(), prefix) != 0) return false;
    return isPositiveInteger(id.substr(prefix.size()));
}

// Parse an integer strictly without throwing or accepting trailing text (e.g., "12abc" fails).
bool parseInt(const string& s, int& out) {
    string t = trim(s);
    if (t.empty()) return false;
    size_t idx = 0;
    if (t[0] == '+' || t[0] == '-') {
        if (t.size() == 1) return false;
        idx = 1;
    }
    for (size_t i = idx; i < t.size(); i++) {
        if (!isDigitChar(t[i])) return false;
    }
    try {
        out = stoi(t);
        return true;
    } catch (...) {
        return false;
    }
}

// Parse a floating-point number strictly, rejecting trailing characters.
bool parseDouble(const string& s, double& out) {
    string t = trim(s);
    if (t.empty()) return false;
    bool hasDigit = false;
    bool hasDot = false;
    size_t idx = 0;
    if (t[0] == '+' || t[0] == '-') {
        if (t.size() == 1) return false;
        idx = 1;
    }
    for (size_t i = idx; i < t.size(); i++) {
        if (isDigitChar(t[i])) {
            hasDigit = true;
        } else if (t[i] == '.' && !hasDot) {
            hasDot = true;
        } else {
            return false;
        }
    }
    if (!hasDigit) return false;
    try {
        out = stod(t);
        return true;
    } catch (...) {
        return false;
    }
}

// ===============================================================
// Deterministic ID comparison (so L9 < L10 instead of alphabetical "L10" < "L9")
// ===============================================================

int compareIds(const string& a, const string& b) {
    size_t i = 0;
    while (i < a.size() && !isDigitChar(a[i])) {
        i++;
    }
    size_t j = 0;
    while (j < b.size() && !isDigitChar(b[j])) {
        j++;
    }

    // Compare alphabetical prefix first (e.g., "L" vs "RK")
    string prefixA = a.substr(0, i);
    string prefixB = b.substr(0, j);
    if (prefixA != prefixB) {
        return (prefixA < prefixB) ? -1 : 1;
    }

    string numA = a.substr(i);
    string numB = b.substr(j);
    if (numA.empty() && numB.empty()) return 0;
    if (numA.empty()) return -1;
    if (numB.empty()) return 1;

    // Strip leading zeros while keeping at least one digit for "0"
    size_t nzA = numA.find_first_not_of('0');
    numA = (nzA == string::npos) ? "0" : numA.substr(nzA);
    size_t nzB = numB.find_first_not_of('0');
    numB = (nzB == string::npos) ? "0" : numB.substr(nzB);

    // Shorter digit count means smaller number (e.g., 9 has 1 digit < 10 with 2 digits)
    if (numA.size() != numB.size()) {
        return (numA.size() < numB.size()) ? -1 : 1;
    }
    if (numA != numB) {
        return (numA < numB) ? -1 : 1;
    }
    return 0;
}

// ===============================================================
// Enum <-> string conversions
// ===============================================================

string locationTypeToString(LocationType t) {
    switch (t) {
        case LOC_RACK:     return "RACK";
        case LOC_PACKING:  return "PACKING";
        case LOC_CHARGING: return "CHARGING";
    }
    return "UNKNOWN";
}

bool stringToLocationType(const string& s, LocationType& out) {
    string up = toUpperCase(trim(s));
    if (up == "RACK")     { out = LOC_RACK;     return true; }
    if (up == "PACKING")  { out = LOC_PACKING;  return true; }
    if (up == "CHARGING") { out = LOC_CHARGING; return true; }
    return false;
}

string orderStatusToString(OrderStatus s) {
    switch (s) {
        case ORD_PENDING:   return "Pending";
        case ORD_RESERVED:  return "Reserved";
        case ORD_ASSIGNED:  return "Assigned";
        case ORD_PARTIAL:   return "Partially Fulfilled";
        case ORD_COMPLETED: return "Completed";
        case ORD_CANCELLED: return "Cancelled";
    }
    return "Unknown";
}

string robotStatusToString(RobotStatus s) {
    switch (s) {
        case RS_AVAILABLE:   return "Available";
        case RS_ASSIGNED:    return "Assigned";
        case RS_WAIT_CHARGE: return "Waiting for Charging";
        case RS_CHARGING:    return "Charging";
        case RS_UNAVAILABLE: return "Unavailable";
    }
    return "Unknown";
}

string robotTypeToString(RobotType t) {
    switch (t) {
        case ROBOT_PICKER:  return "Picker";
        case ROBOT_CARRIER: return "Carrier";
        case ROBOT_HEAVY:   return "HeavyDuty";
    }
    return "Unknown";
}

bool stringToRobotType(const string& s, RobotType& out) {
    string up = toUpperCase(trim(s));
    if (up == "PICKER")                     { out = ROBOT_PICKER;  return true; }
    if (up == "CARRIER")                    { out = ROBOT_CARRIER; return true; }
    if (up == "HEAVY" || up == "HEAVYDUTY") { out = ROBOT_HEAVY;   return true; }
    return false;
}

// ===============================================================
// Safe console input (reads full lines via getline so bad input never crashes cin)
// ===============================================================

int readIntInRange(const string& prompt, int lo, int hi) {
    string line;
    int val = lo;
    while (true) {
        cout << prompt;
        if (!getline(cin, line)) {
            cout << "\nEnd of input reached.\n";
            return lo;
        }
        if (parseInt(line, val) && val >= lo && val <= hi) {
            return val;
        }
        cout << "Invalid input. Please enter a whole number between "
             << lo << " and " << hi << ".\n";
    }
}

double readDoubleInRange(const string& prompt, double lo, double hi) {
    string line;
    double val = lo;
    while (true) {
        cout << prompt;
        if (!getline(cin, line)) {
            cout << "\nEnd of input reached.\n";
            return lo;
        }
        if (parseDouble(line, val) && val >= lo - EPS && val <= hi + EPS) {
            if (val < lo) val = lo;
            if (val > hi) val = hi;
            return val;
        }
        cout << "Invalid input. Please enter a number between "
             << lo << " and " << hi << ".\n";
    }
}

string readId(const string& prompt) {
    string line;
    while (true) {
        cout << prompt;
        if (!getline(cin, line)) {
            cout << "\nEnd of input reached.\n";
            return "";
        }
        string cleaned = toUpperCase(trim(line));
        if (!cleaned.empty()) return cleaned;
        cout << "Input cannot be empty.\n";
    }
}

string readText(const string& prompt) {
    string line;
    while (true) {
        cout << prompt;
        if (!getline(cin, line)) {
            cout << "\nEnd of input reached.\n";
            return "";
        }
        string cleaned = trim(line);
        if (!cleaned.empty()) return cleaned;
        cout << "Input cannot be empty.\n";
    }
}

bool readYesNo(const string& prompt) {
    string line;
    while (true) {
        cout << prompt << " (y/n): ";
        if (!getline(cin, line)) {
            cout << "\nEnd of input reached.\n";
            return false;
        }
        string ans = toUpperCase(trim(line));
        if (ans == "Y" || ans == "YES") return true;
        if (ans == "N" || ans == "NO")  return false;
        cout << "Please enter 'y' or 'n'.\n";
    }
}

// ===============================================================
// Standard battery consumption formula:
// consumption = distance * rate * (1 + 0.5 * carriedWeight / maxCapacity)
// ===============================================================

double legConsumption(int distance, double rate,
                      double carriedKg, double maxCapacityKg) {
    double loadFactor = 1.0;
    if (maxCapacityKg > EPS && carriedKg > 0.0) {
        loadFactor += 0.5 * (carriedKg / maxCapacityKg);
    }
    return static_cast<double>(distance) * rate * loadFactor;
}