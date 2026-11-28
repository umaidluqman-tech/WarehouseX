// robot_list.cpp - Module 4 (Member 3)
// The fleet: a linked list of Robot pointers (Picker, Carrier or
// HeavyDuty objects). Robots are looked up by their exact ID string,
// the same way the charging stations store them, so both modules
// always agree on which robot is meant.
#include "robot_list.h"
#include "utils.h"
#include <iostream>
#include <fstream>
using std::cout;
using std::ifstream;
using std::getline;

// ---------------------------------------------------------------
// Small private helpers (static = only visible inside this file)
// ---------------------------------------------------------------

// Same message style as the loaders of the other modules.
static void printRejected(const string& file, int lineNo,
    const string& reason) {
    cout << "  [" << file << " line " << lineNo << "] REJECTED: "
        << reason << "\n";
}

// Creates the right kind of robot for the type (the caller owns it).
static Robot* makeRobot(RobotType type, const string& id,
    const string& loc, double battery, double cap) {
    if (type == ROBOT_PICKER) return new Picker(id, loc, battery, cap);
    if (type == ROBOT_CARRIER) return new Carrier(id, loc, battery, cap);
    return new HeavyDuty(id, loc, battery, cap);
}

// Text of the capacity rule of a type, for the error message.
static string capacityRule(RobotType type) {
    if (type == ROBOT_PICKER) return "up to 15 kg";
    if (type == ROBOT_CARRIER) return "15 to 30 kg";
    return "up to 60 kg";
}

// Checks everything about a new robot EXCEPT the capacity (which needs
// the robot object). Returns "" when fine, otherwise the reason.
// Used by loadRobots AND registerRobot so both apply the same rules.
static string robotProblem(const string& id, double battery,
    const string& loc, bool duplicate,
    const Graph& g) {
    if (!isValidId(id, "RB")) {
        return "invalid robot ID '" + id + "' (must be RB + digits)";
    }
    if (duplicate) {
        return "duplicate robot ID " + id;
    }
    if (battery < 0.0 || battery > 100.0) {
        return "battery must be between 0 and 100";
    }
    if (!g.locationExists(loc)) {
        return "location " + loc + " does not exist";
    }
    return "";
}

// ===============================================================
// Construction / destruction
// ===============================================================

RobotList::RobotList() : head(nullptr), count(0) {}

RobotList::~RobotList() {
    clearAll();
}

// Delete every robot. Robot has a virtual destructor, so deleting a
// Robot* frees the Picker / Carrier / HeavyDuty correctly.
void RobotList::clearAll() {
    while (head != nullptr) {
        Robot* old = head;
        head = head->next;
        delete old;
    }
    count = 0;
}

// ===============================================================
// Loading and registering
// ===============================================================

// Adds a robot at the END of the list (keeps the file order).
// Used by both loadRobots and registerRobot.
static void appendRobot(Robot*& head, Robot* robot) {
    robot->next = nullptr;
    if (head == nullptr) {
        head = robot;
        return;
    }
    Robot* last = head;
    while (last->next != nullptr) last = last->next;
    last->next = robot;
}

// robots.txt  ->  RobotID,TYPE,battery,capacityKg,LocationID
// Op 1. A bad line is skipped and the reason is printed.
bool RobotList::loadRobots(const string& file, const Graph& g) {
    ifstream in(file.c_str());
    if (!in) {
        cout << "Error: cannot open " << file << ".\n";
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
        if (n != 5) {
            printRejected(file, lineNo,
                "expected 5 fields (ID,TYPE,battery,capacity,location) "
                "but found " + std::to_string(n));
            rejected++;
            continue;
        }
        string id = toUpperCase(parts[0]);
        string loc = toUpperCase(parts[4]);
        RobotType type;
        double battery = 0.0;
        double cap = 0.0;

        if (!stringToRobotType(parts[1], type)) {
            printRejected(file, lineNo, "unknown robot type '" + parts[1] +
                "' (use PICKER, CARRIER or HEAVY)");
            rejected++;
            continue;
        }
        if (!parseDouble(parts[2], battery)) {
            printRejected(file, lineNo,
                "battery '" + parts[2] + "' is not a number");
            rejected++;
            continue;
        }
        if (!parseDouble(parts[3], cap)) {
            printRejected(file, lineNo,
                "capacity '" + parts[3] + "' is not a number");
            rejected++;
            continue;
        }
        string problem = robotProblem(id, battery, loc,
            findRobot(id) != nullptr, g);
        if (!problem.empty()) {
            printRejected(file, lineNo, problem);
            rejected++;
            continue;
        }
        // The capacity rule belongs to the type, so build the robot and
        // ask it (this is the polymorphic isCapacityValid()).
        Robot* robot = makeRobot(type, id, loc, battery, cap);
        if (!robot->isCapacityValid()) {
            printRejected(file, lineNo, "capacity " + parts[3] +
                " kg is not allowed for a " + robotTypeToString(type) +
                " (" + capacityRule(type) + ")");
            delete robot;
            rejected++;
            continue;
        }
        appendRobot(head, robot);
        count++;
        loaded++;
    }
    cout << file << ": " << loaded << " robot(s) loaded, "
        << rejected << " line(s) rejected.\n";
    return true;
}

// Op 2: register a new robot (same rules as the file loader).
bool RobotList::registerRobot(const string& id, RobotType type,
    double battery, double cap,
    const string& loc, const Graph& g) {
    if (type != ROBOT_PICKER && type != ROBOT_CARRIER &&
        type != ROBOT_HEAVY) {
        cout << "Cannot register robot: invalid robot type.\n";
        return false;
    }
    string problem = robotProblem(id, battery, loc,
        findRobot(id) != nullptr, g);
    if (!problem.empty()) {
        cout << "Cannot register robot: " << problem << ".\n";
        return false;
    }
    Robot* robot = makeRobot(type, id, loc, battery, cap);
    if (!robot->isCapacityValid()) {
        cout << "Cannot register robot: capacity " << cap
            << " kg is not allowed for a " << robotTypeToString(type)
            << " (" << capacityRule(type) << ").\n";
        delete robot;
        return false;
    }
    appendRobot(head, robot);
    count++;
    return true;
}

// ===============================================================
// Searching and showing
// ===============================================================

// Op 3: find a robot by its exact ID (nullptr if missing).
Robot* RobotList::findRobot(const string& id) const {
    for (Robot* r = head; r != nullptr; r = r->next) {
        if (r->getId() == id) return r;
    }
    return nullptr;
}

// Op 4: show every robot with its status.
void RobotList::displayAll() const {
    cout << "\n===== All robots (" << count << ") =====\n";
    if (head == nullptr) {
        cout << "(no robots)\n";
        return;
    }
    for (Robot* r = head; r != nullptr; r = r->next) r->display();
}

// Op 5: show only the robots whose status is Available.
void RobotList::displayAvailable() const {
    cout << "\n===== Available robots =====\n";
    int shown = 0;
    for (Robot* r = head; r != nullptr; r = r->next) {
        if (r->getStatus() == RS_AVAILABLE) {
            r->display();
            shown++;
        }
    }
    if (shown == 0) cout << "(no robot is available)\n";
}

// ===============================================================
// Changing a robot
// ===============================================================

// Op 6: set the battery level (0 to 100).
bool RobotList::updateBattery(const string& id, double level) {
    Robot* robot = findRobot(id);
    if (robot == nullptr) {
        cout << "Cannot update battery: robot " << id
            << " does not exist.\n";
        return false;
    }
    if (level < 0.0 || level > 100.0) {
        cout << "Cannot update battery: the level must be between 0 and "
            << "100.\n";
        return false;
    }
    robot->setBattery(level);
    return true;
}

// Op 7 + 10: give the robot an order. A robot may hold only ONE
// active assignment, and only an Available robot can be assigned.
bool RobotList::assignRobot(const string& id, const string& orderId) {
    Robot* robot = findRobot(id);
    if (robot == nullptr) {
        cout << "Cannot assign: robot " << id << " does not exist.\n";
        return false;
    }
    if (orderId.empty()) {
        cout << "Cannot assign: the order ID is empty.\n";
        return false;
    }
    if (robot->hasActiveTask()) {
        cout << "Cannot assign: robot " << id << " already has task "
            << robot->getTask() << ".\n";
        return false;
    }
    if (robot->getStatus() != RS_AVAILABLE) {
        cout << "Cannot assign: robot " << id << " is "
            << robotStatusToString(robot->getStatus())
            << " (it must be Available).\n";
        return false;
    }
    robot->setStatus(RS_ASSIGNED);
    robot->setTask(orderId);
    return true;
}

// Op 8: release a robot after its task. Only an Assigned robot can be
// released. If the battery is now below 20 % the robot is flagged.
bool RobotList::releaseRobot(const string& id) {
    Robot* robot = findRobot(id);
    if (robot == nullptr) {
        cout << "Cannot release: robot " << id << " does not exist.\n";
        return false;
    }
    if (robot->getStatus() != RS_ASSIGNED) {
        cout << "Cannot release: robot " << id << " is "
            << robotStatusToString(robot->getStatus())
            << " (only an Assigned robot can be released).\n";
        return false;
    }
    robot->setTask("");
    robot->setStatus(RS_AVAILABLE);
    if (robot->needsCharging()) {
        cout << id << " needs charging (battery "
            << robot->getBattery() << "%).\n";
    }
    return true;
}

// Op 9: maintenance on / off.
//   on  = true : Available   -> Unavailable
//   on  = false: Unavailable -> Available
// Refused when the robot has an active task, is Charging, or is
// Waiting for Charging (the menu must remove it from the queue first).
// The status BEFORE the change is returned for Module 8 (undo).
bool RobotList::setMaintenance(const string& id, bool on,
    RobotStatus& oldStatusOut) {
    Robot* robot = findRobot(id);
    if (robot == nullptr) {
        cout << "Cannot change maintenance: robot " << id
            << " does not exist.\n";
        return false;
    }
    RobotStatus current = robot->getStatus();
    if (robot->hasActiveTask() || current == RS_ASSIGNED) {
        cout << "Cannot change maintenance: robot " << id
            << " has an active task.\n";
        return false;
    }
    if (current == RS_CHARGING) {
        cout << "Cannot change maintenance: robot " << id
            << " is charging.\n";
        return false;
    }
    if (current == RS_WAIT_CHARGE) {
        cout << "Cannot change maintenance: robot " << id
            << " is waiting for charging (remove it from the queue "
            << "first).\n";
        return false;
    }
    if (on && current == RS_UNAVAILABLE) {
        cout << "Robot " << id << " is already unavailable.\n";
        return false;
    }
    if (!on && current != RS_UNAVAILABLE) {
        cout << "Robot " << id << " is not in maintenance.\n";
        return false;
    }
    oldStatusOut = current;
    robot->setStatus(on ? RS_UNAVAILABLE : RS_AVAILABLE);
    return true;
}