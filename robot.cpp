// robot.cpp - Module 4 (Member 3)
// The Robot base class and its three types: Picker, Carrier and
// HeavyDuty. Each type answers four questions differently (battery
// rate, valid capacity range, type eligibility rule), so these are
// virtual functions: a Robot* that really points to a Picker calls the
// Picker's version at run time (polymorphism).
#include "robot.h"
#include "utils.h"
#include <iostream>
#include <iomanip>
using namespace std;

// ===============================================================
// Robot (base class)
// ===============================================================

Robot::Robot(const string& robotId, const string& loc,
    double bat, double cap)
    : id(robotId), locationId(loc), battery(0.0), maxCapacity(cap),
    status(RS_AVAILABLE), assignedTask(""), next(nullptr) {
    setBattery(bat);            // keeps the battery inside 0..100
}

// Can the robot carry ONE unit of this weight at all?
// (EPS = small tolerance for decimal numbers, so 10.0 fits 10.0 kg.)
bool Robot::canCarryUnit(double unitWeight) const {
    return unitWeight <= maxCapacity + EPS;
}

// The "needs charging" flag of the PDF: battery below 20 %.
bool Robot::needsCharging() const {
    return battery < LOW_BATTERY;
}

// Does the robot already have an order (so it cannot take another)?
bool Robot::hasActiveTask() const {
    return !assignedTask.empty();
}

// Print one line about the robot. A robot below 20 % battery is
// flagged with [NEEDS CHARGING] in every display.
void Robot::display() const {
    std::ios_base::fmtflags oldFlags = cout.flags();
    std::streamsize oldPrecision = cout.precision();
    cout << "  " << id << " [" << robotTypeToString(getType()) << "] "
        << "Loc: " << locationId
        << " | Bat: " << std::fixed << std::setprecision(1) << battery
        << "% | Cap: " << maxCapacity << " kg"
        << " | Status: " << robotStatusToString(status);
    if (!assignedTask.empty()) {
        cout << " | Task: " << assignedTask;
    }
    if (needsCharging()) {
        cout << " [NEEDS CHARGING]";
    }
    cout << "\n";
    cout.flags(oldFlags);               // put the stream back as it was
    cout.precision(oldPrecision);
}

// ---- getters ----
string Robot::getId() const { return id; }
string Robot::getLocation() const { return locationId; }
double Robot::getBattery() const { return battery; }
double Robot::getCapacity() const { return maxCapacity; }
RobotStatus Robot::getStatus() const { return status; }
string Robot::getTask() const { return assignedTask; }

// ---- setters ----
void Robot::setLocation(const string& loc) { locationId = loc; }

// The battery can never leave 0..100.
void Robot::setBattery(double b) {
    if (b < 0.0) b = 0.0;
    if (b > 100.0) b = 100.0;
    battery = b;
}

void Robot::setStatus(RobotStatus s) { status = s; }
void Robot::setTask(const string& orderId) { assignedTask = orderId; }

// ===============================================================
// Picker: small robot. Capacity up to 15 kg, battery rate 0.20.
// It cannot carry a product whose unit weight is above 5 kg.
// ===============================================================

Picker::Picker(const string& id, const string& loc, double battery,
    double cap)
    : Robot(id, loc, battery, cap) {
}

RobotType Picker::getType() const { return ROBOT_PICKER; }

double Picker::batteryRate() const { return RATE_PICKER; }

// Allowed capacity: more than 0 and at most 15 kg.
bool Picker::isCapacityValid() const {
    return maxCapacity > 0.0 && maxCapacity <= 15.0 + EPS;
}

// The order total does not matter, only the heaviest single unit.
bool Picker::isEligible(double /*totalWeight*/, double heaviestUnit) const {
    return heaviestUnit <= 5.0 + EPS;
}

// ===============================================================
// Carrier: medium robot. Capacity 15 to 30 kg, battery rate 0.25.
// No restriction on what it may carry.
// ===============================================================

Carrier::Carrier(const string& id, const string& loc, double battery,
    double cap)
    : Robot(id, loc, battery, cap) {
}

RobotType Carrier::getType() const { return ROBOT_CARRIER; }

double Carrier::batteryRate() const { return RATE_CARRIER; }

// Allowed capacity: from 15 up to 30 kg (both ends included).
bool Carrier::isCapacityValid() const {
    return maxCapacity >= 15.0 - EPS && maxCapacity <= 30.0 + EPS;
}

bool Carrier::isEligible(double /*totalWeight*/,
    double /*heaviestUnit*/) const {
    return true;
}

// ===============================================================
// HeavyDuty: big robot. Capacity up to 60 kg, battery rate 0.35.
// Only for orders with a total weight above 15 kg OR a product with
// a unit weight above 10 kg.
// ===============================================================

HeavyDuty::HeavyDuty(const string& id, const string& loc, double battery,
    double cap)
    : Robot(id, loc, battery, cap) {
}

RobotType HeavyDuty::getType() const { return ROBOT_HEAVY; }

double HeavyDuty::batteryRate() const { return RATE_HEAVY; }

// Allowed capacity: more than 0 and at most 60 kg.
bool HeavyDuty::isCapacityValid() const {
    return maxCapacity > 0.0 && maxCapacity <= 60.0 + EPS;
}

bool HeavyDuty::isEligible(double totalWeight, double heaviestUnit) const {
    return totalWeight > 15.0 + EPS || heaviestUnit > 10.0 + EPS;
}
