// menus_m1.cpp - Member 1
// Console menus for Module 1 (Graph), Module 7 (Charging) and
// Module 8 (Undo). Every input is validated with the readers from
// utils.h, so bad input can never crash the program.
#include "menus_m1.h"
#include "utils.h"
#include <iostream>
using namespace std;

// ---------------------------------------------------------------
// Small private helpers
// ---------------------------------------------------------------

// Prompts for two IDs (e.g., start and end locations). Returns false if empty.
static bool askTwoIds(const string& promptA, const string& promptB,
                      string& a, string& b) {
    a = readId(promptA);
    if (a.empty()) return false;
    b = readId(promptB);
    return !b.empty();
}

// Prompts for a robot ID and looks it up in the robot linked list.
static Robot* askRobot(RobotList& robots, const string& prompt) {
    string id = readId(prompt);
    if (id.empty()) return nullptr;
    Robot* robot = robots.findRobot(id);
    if (robot == nullptr) {
        cout << "Robot " << id << " does not exist.\n";
    }
    return robot;
}

// ===============================================================
// Graph menu (Module 1: Warehouse Layout & Pathways)
// ===============================================================
void runGraphMenu(Graph& g, UndoManager& undo) {
    bool running = true;
    while (running) {
        cout << "\n----- Layout and pathways (Module 1) -----\n"
             << " 1. Load more locations / pathways from files\n"
             << " 2. Display all locations and connections\n"
             << " 3. Add a location\n"
             << " 4. Add a pathway\n"
             << " 5. Remove a pathway (delete it)\n"
             << " 6. Block a pathway (keep it, mark BLOCKED)\n"
             << " 7. Reopen a blocked pathway\n"
             << " 8. Search a location by ID\n"
             << " 9. Are two locations connected? (BFS)\n"
             << "10. Shortest route between two locations (Dijkstra)\n"
             << " 0. Back\n";
        int choice = readIntInRange("Choose: ", 0, 10);

        if (choice == 0) {
            running = false;

        } else if (choice == 1) {
            // Load additional locations and pathways from user-specified CSV files
            string locFile = readText("Locations file name: ");
            string pathFile = readText("Pathways file name: ");
            if (!locFile.empty() && !pathFile.empty()) {
                g.loadLocations(locFile);
                g.loadPathways(pathFile);
            }

        } else if (choice == 2) {
            // Print all graph vertices and their adjacency lists
            g.displayAll();

        } else if (choice == 3) {
            // Add a new vertex (L + digits) with one of the 3 allowed location types
            string id = readId("New location ID (e.g. L18): ");
            if (id.empty()) continue;
            string name = readText("Location name: ");
            cout << " 1. RACK\n 2. PACKING\n 3. CHARGING\n";
            int t = readIntInRange("Location type: ", 1, 3);
            LocationType type = (t == 1) ? LOC_RACK
                              : (t == 2) ? LOC_PACKING : LOC_CHARGING;
            if (g.addLocation(id, name, type)) {
                cout << "Location " << id << " added.\n";
            }

        } else if (choice == 4) {
            // Add an undirected weighted edge between two existing locations
            string a, b;
            if (!askTwoIds("First location ID: ", "Second location ID: ",
                           a, b)) continue;
            int d = readIntInRange("Distance (1 or more): ", 1, 1000000);
            if (g.addPathway(a, b, d)) {
                cout << "Pathway " << a << " - " << b << " (" << d
                     << ") added.\n";
            }

        } else if (choice == 5) {
            // Permanently delete the edge from both adjacency lists (not undoable)
            string a, b;
            if (!askTwoIds("First location ID: ", "Second location ID: ",
                           a, b)) continue;
            if (g.removePathway(a, b)) {
                cout << "Pathway " << a << " - " << b << " removed.\n";
            }

        } else if (choice == 6) {
            // Mark pathway BLOCKED and push onto Module 8 UndoStack
            string a, b;
            if (!askTwoIds("First location ID: ", "Second location ID: ",
                           a, b)) continue;
            if (g.blockPathway(a, b)) {
                undo.recordBlockPath(a, b);     // record in Module 8 undo stack
                cout << "Pathway " << a << " - " << b << " is now "
                     << "BLOCKED.\n";
            }

        } else if (choice == 7) {
            // Change a BLOCKED pathway back to OPEN
            string a, b;
            if (!askTwoIds("First location ID: ", "Second location ID: ",
                           a, b)) continue;
            if (g.reopenPathway(a, b)) {
                cout << "Pathway " << a << " - " << b << " reopened.\n";
            }

        } else if (choice == 8) {
            // Look up a single location and display its connected edges
            string id = readId("Location ID: ");
            if (!id.empty()) g.searchLocation(id);

        } else if (choice == 9) {
            // Run BFS reachability check ignoring BLOCKED pathways
            string a, b;
            if (!askTwoIds("From location ID: ", "To location ID: ",
                           a, b)) continue;
            if (!g.locationExists(a)) {
                cout << "Start location " << a << " does not exist.\n";
            } else if (!g.locationExists(b)) {
                cout << "End location " << b << " does not exist.\n";
            } else if (g.isConnected(a, b)) {
                cout << a << " and " << b << " are connected "
                     << "(using OPEN pathways only).\n";
            } else {
                cout << a << " and " << b << " are NOT connected.\n";
            }

        } else if (choice == 10) {
            // Run Dijkstra's shortest path algorithm and free the returned Route
            string a, b;
            if (!askTwoIds("Start location ID: ", "End location ID: ",
                           a, b)) continue;
            if (!g.locationExists(a)) {
                cout << "Start location " << a << " does not exist.\n";
            } else if (!g.locationExists(b)) {
                cout << "End location " << b << " does not exist.\n";
            } else {
                Route* route = g.shortestRoute(a, b);
                if (route == nullptr) {
                    cout << "No route exists between " << a << " and "
                         << b << ".\n";
                } else {
                    g.displayRoute(route);
                    delete route;               // caller owns and deletes Route*
                }
            }
        }
    }
}

// ===============================================================
// Charging menu (Module 7: Battery & Charging Stations)
// ===============================================================
void runChargingMenu(Graph& g, ChargerManager& cm, RobotList& robots) {
    bool running = true;
    while (running) {
        cout << "\n----- Charging (Module 7) -----\n"
             << " 1. Display all charging stations\n"
             << " 2. Robots that need charging (battery below 20%)\n"
             << " 3. Find a reachable charging station for a robot\n"
             << " 4. Check whether a station has a free slot\n"
             << " 5. Add a robot to a station's waiting queue\n"
             << " 6. Start charging an eligible robot\n"
             << " 7. Complete charging\n"
             << " 8. Update a robot's battery level\n"
             << " 9. Remove a robot from the charging queue\n"
             << "10. Return a charged robot to Available\n"
             << " 0. Back\n";
        int choice = readIntInRange("Choose: ", 0, 10);

        if (choice == 0) {
            running = false;

        } else if (choice == 1) {
            cm.displayAll();

        } else if (choice == 2) {
            cm.listRobotsNeedingCharge(robots);

        } else if (choice == 3) {
            // Find nearest reachable station (prioritizing stations with free slots)
            Robot* robot = askRobot(robots, "Robot ID: ");
            if (robot == nullptr) continue;
            ChargingStation* st = nullptr;
            bool freeSlot = false;
            if (cm.findStationForRobot(g, robot, st, freeSlot)) {
                cout << "Best station for " << robot->getId() << ": "
                     << st->id << " at " << st->locationId << " ("
                     << (freeSlot ? "free slot available"
                                  : "no free slot, the queue will be used")
                     << ").\n";
            } else {
                cout << robot->getId() << " cannot reach any charging "
                     << "station (no open route or not enough battery).\n"
                     << "Suggestion: set the robot Unavailable and handle "
                     << "it manually.\n";
            }

        } else if (choice == 4) {
            string stationId = readId("Station ID: ");
            if (stationId.empty()) continue;
            if (cm.isSlotAvailable(stationId)) {
                cout << "Station " << stationId << " has a free slot.\n";
            } else {
                cout << "Station " << stationId << " has no free slot "
                     << "(or does not exist). Use option 1 to check.\n";
            }

        } else if (choice == 5) {
            // Enqueue robot at a station whose slots are currently full
            string stationId = readId("Station ID: ");
            if (stationId.empty()) continue;
            Robot* robot = askRobot(robots, "Robot ID: ");
            if (robot == nullptr) continue;
            if (cm.addToQueue(stationId, robot)) {
                cout << robot->getId() << " added to the queue of "
                     << stationId << ".\n";
            }

        } else if (choice == 6) {
            // Automatically assign free slot or enqueue at nearest reachable station
            Robot* robot = askRobot(robots, "Robot ID: ");
            if (robot == nullptr) continue;
            cm.requestCharging(g, robot);

        } else if (choice == 7) {
            // Set battery to 100%, free slot, and start next queued robot (FIFO)
            string id = readId("Robot ID: ");
            if (!id.empty()) cm.completeCharging(id, robots);

        } else if (choice == 8) {
            // Manually set a robot's battery level (blocked while actively charging)
            Robot* robot = askRobot(robots, "Robot ID: ");
            if (robot == nullptr) continue;
            if (robot->getStatus() == RS_CHARGING) {
                cout << robot->getId() << " is charging; its battery "
                     << "cannot be updated now. Complete charging first.\n";
                continue;
            }
            double level = readDoubleInRange("New battery level (0-100): ",
                                             0.0, 100.0);
            if (robots.updateBattery(robot->getId(), level)) {
                cout << "Battery of " << robot->getId() << " set to "
                     << level << "%.\n";
                robot->display();
            }

        } else if (choice == 9) {
            // Remove a waiting robot from its queue and set status to Available
            string id = readId("Robot ID: ");
            if (!id.empty()) cm.removeFromQueue(id, robots);

        } else if (choice == 10) {
            // Safe helper to return a robot to Available status
            string id = readId("Robot ID: ");
            if (!id.empty()) cm.returnToAvailable(id, robots);
        }
    }
}

// ===============================================================
// Undo menu (Module 8: Operation History Stack)
// ===============================================================
void runUndoMenu(UndoManager& um, ProductTree& t, Graph& g,
                 RobotList& r) {
    bool running = true;
    while (running) {
        cout << "\n----- Undo history (Module 8) -----\n"
             << " 1. Show the last operation\n"
             << " 2. Undo the last operation\n"
             << " 3. Discard the last operation (without undoing)\n"
             << " 0. Back\n";
        int choice = readIntInRange("Choose: ", 0, 3);

        if (choice == 0) {
            running = false;
        } else if (choice == 1) {
            um.displayLast();
        } else if (choice == 2) {
            um.undoLast(t, g, r);               // validates before restoring state
        } else if (choice == 3) {
            um.displayLast();
            if (readYesNo("Discard this entry permanently?")) {
                um.discardTop();
            } else {
                cout << "Nothing was discarded.\n";
            }
        }
    }
}