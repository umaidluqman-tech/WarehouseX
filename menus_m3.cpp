// menus_m3.cpp - Member 3
// Console menus for Module 4 (Robot fleet) and Modules 5 and 6
// (Planning and execution). Every input is read with the safe readers
// from utils.h, so bad input can never crash the program. When the
// input ends (EOF) the readers return an empty string / the lowest
// value, so every menu stops cleanly instead of looping forever.
#include "menus_m3.h"
#include "utils.h"
#include <iostream>
using namespace std;

// ---------------------------------------------------------------
// Small private helpers
// ---------------------------------------------------------------

// Asks for a robot ID and looks it up. nullptr if missing / input ended.
static Robot* askRobot(RobotList& robots, const string& prompt) {
    string id = readId(prompt);
    if (id.empty()) return nullptr;
    Robot* robot = robots.findRobot(id);
    if (robot == nullptr) {
        cout << "Robot " << id << " does not exist.\n";
    }
    return robot;
}

// Shows a proposed plan, asks for confirmation, then reserves the stock
// and assigns the robot (Module 5), and finally opens the execute menu
// (Module 6) where the user can execute now or "assign but not execute".
// The plan is deleted here when it is not confirmed.
static void processPlan(Order* order, PickingPlan* plan, PlanBuilder& pb,
    Executor& ex, OrderSystem& os, RobotList& rl,
    PlanRegistry& plans) {
    cout << "\n===== Proposed plan for order " << order->id << " =====\n";
    ex.displayPlan(plan);
    if (!readYesNo("Confirm this plan (reserve the stock and assign the "
        "robot)?")) {
        cout << "Plan discarded. Nothing was reserved.\n";
        delete plan;                        // not registered: we own it
        return;
    }
    if (!pb.confirmAssignment(order, plan, rl, os, plans)) {
        cout << "The plan could not be confirmed. Nothing was changed.\n";
        delete plan;                        // refused: we still own it
        return;
    }
    cout << "Order " << order->id << " is Assigned to robot "
        << plan->robotId << ".\n";
    PickingPlan* active = plan;             // the registry owns it now
    ex.runExecuteMenu(active);
}

// ===============================================================
// Robot menu (Module 4)
// ===============================================================
void runRobotMenu(RobotList& r, Graph& g, UndoManager& undo,
    ChargerManager& cm) {
    bool running = true;
    while (running) {
        cout << "\n----- Robot fleet (Module 4) -----\n"
            << " 1. Load robots from a file\n"
            << " 2. Register a new robot\n"
            << " 3. Search a robot by ID\n"
            << " 4. Display all robots\n"
            << " 5. Display available robots\n"
            << " 6. Update a robot's battery level\n"
            << " 7. Assign a robot to a picking task (manual)\n"
            << " 8. Release a robot after a task\n"
            << " 9. Maintenance: mark unavailable / return a robot\n"
            << "10. Show robots that hold an active assignment\n"
            << " 0. Back\n";
        int choice = readIntInRange("Choose: ", 0, 10);

        if (choice == 0) {
            running = false;

        }
        else if (choice == 1) {
            string file = readText("Robots file name: ");
            if (!file.empty()) r.loadRobots(file, g);

        }
        else if (choice == 2) {
            string id = readId("New robot ID (e.g. RB10): ");
            if (id.empty()) continue;
            cout << " 1. Picker   (capacity up to 15 kg)\n"
                << " 2. Carrier  (capacity 15 to 30 kg)\n"
                << " 3. Heavy-duty (capacity up to 60 kg)\n";
            int t = readIntInRange("Robot type: ", 1, 3);
            RobotType type = (t == 1) ? ROBOT_PICKER
                : (t == 2) ? ROBOT_CARRIER : ROBOT_HEAVY;
            double battery = readDoubleInRange("Battery level (0-100): ",
                0.0, 100.0);
            double cap = readDoubleInRange("Capacity in kg: ", 0.001,
                100000.0);
            string loc = readId("Start location ID (e.g. L01): ");
            if (loc.empty()) continue;
            if (r.registerRobot(id, type, battery, cap, loc, g)) {
                cout << "Robot " << id << " registered.\n";
            }

        }
        else if (choice == 3) {
            Robot* robot = askRobot(r, "Robot ID: ");
            if (robot != nullptr) robot->display();

        }
        else if (choice == 4) {
            r.displayAll();

        }
        else if (choice == 5) {
            r.displayAvailable();

        }
        else if (choice == 6) {
            Robot* robot = askRobot(r, "Robot ID: ");
            if (robot == nullptr) continue;
            if (robot->getStatus() == RS_CHARGING) {
                cout << robot->getId() << " is charging; its battery "
                    << "cannot be updated now. Complete charging first.\n";
                continue;
            }
            double level = readDoubleInRange("New battery level (0-100): ",
                0.0, 100.0);
            if (r.updateBattery(robot->getId(), level)) {
                cout << "Battery of " << robot->getId() << " updated.\n";
                robot->display();
            }

        }
        else if (choice == 7) {
            // Orders are assigned by the planning menu, which also
            // reserves the stock. This option is only for manual tasks
            // (task IDs look like T01), so an order can never be left
            // "Assigned" without its robot.
            Robot* robot = askRobot(r, "Robot ID: ");
            if (robot == nullptr) continue;
            string task = readId("Picking task ID (T + digits, e.g. T01): ");
            if (task.empty()) continue;
            if (!isValidId(task, "T")) {
                cout << "A manual task ID must be T followed by digits. "
                    << "Orders are assigned in the planning menu "
                    << "(Planning and execution).\n";
            }
            else if (r.assignRobot(robot->getId(), task)) {
                cout << robot->getId() << " is now assigned to task "
                    << task << ".\n";
            }

        }
        else if (choice == 8) {
            Robot* robot = askRobot(r, "Robot ID: ");
            if (robot == nullptr) continue;
            if (robot->hasActiveTask() && !isValidId(robot->getTask(), "T")) {
                cout << robot->getId() << " works on order "
                    << robot->getTask() << ". Execute or cancel that "
                    << "order in the planning menu; the robot is released "
                    << "there.\n";
            }
            else if (r.releaseRobot(robot->getId())) {
                cout << robot->getId() << " released and Available again.\n";
            }

        }
        else if (choice == 9) {
            cout << " 1. Mark a robot unavailable (maintenance)\n"
                << " 2. Return a robot from maintenance\n";
            int how = readIntInRange("Choose: ", 1, 2);
            Robot* robot = askRobot(r, "Robot ID: ");
            if (robot == nullptr) continue;
            string id = robot->getId();
            if (how == 1 && robot->getStatus() == RS_WAIT_CHARGE) {
                // a waiting robot must leave the charging queue first
                cm.removeFromQueue(id, r);
            }
            RobotStatus oldStatus = RS_AVAILABLE;
            if (r.setMaintenance(id, how == 1, oldStatus)) {
                undo.recordRobotMaintenance(id, oldStatus);   // Module 8
                cout << id << (how == 1 ? " is now Unavailable."
                    : " is Available again.") << "\n";
            }

        }
        else if (choice == 10) {
            cout << "\n===== Robots with an active assignment =====\n";
            int shown = 0;
            for (Robot* p = r.getHead(); p != nullptr; p = p->next) {
                if (p->hasActiveTask()) {
                    p->display();
                    shown++;
                }
            }
            if (shown == 0) cout << "(no robot has an active assignment)\n";
        }
    }
}

// ===============================================================
// Planning and execution menu (Modules 5 and 6)
// ===============================================================
void runPlanningMenu(PlanBuilder& pb, Executor& ex, OrderSystem& os,
    RobotList& rl, PlanRegistry& plans) {
    bool running = true;
    while (running) {
        cout << "\n----- Planning and execution (Modules 5 and 6) -----\n"
            << " 1. Find the next order, show its plan and assign it\n"
            << " 2. Plan an order with a stock shortage (reserve only "
            << "what is available)\n"
            << " 3. Execute an assigned plan\n"
            << " 4. List the assigned plans\n"
            << " 0. Back\n";
        int choice = readIntInRange("Choose: ", 0, 4);

        if (choice == 0) {
            running = false;

        }
        else if (choice == 1) {
            PickingPlan* plan = nullptr;
            Order* shortage = nullptr;
            string reason;
            Order* order = pb.findNextProcessableOrder(os, rl, plan,
                shortage, reason);
            if (order != nullptr) {
                if (shortage != nullptr) {
                    cout << "Note: order " << shortage->id << " was "
                        << "skipped because of a stock shortage. Use "
                        << "option 2 to plan it with the available "
                        << "quantity.\n";
                }
                processPlan(order, plan, pb, ex, os, rl, plans);
            }
            else if (shortage != nullptr && reason.empty()) {
                // only shortages stopped the search: offer a partial plan
                cout << "Order " << shortage->id << " has a stock shortage "
                    << "and no other order can be processed.\n";
                if (readYesNo("Reserve only the available quantity for "
                    "order " + shortage->id + "?")) {
                    string why;
                    PickingPlan* partialPlan = pb.planPartial(shortage, rl,
                        why);
                    if (partialPlan == nullptr) {
                        cout << "Order " << shortage->id << " cannot be "
                            << "planned: " << why << ".\n";
                    }
                    else {
                        if (partialPlan->partial && !why.empty()) {
                            cout << "Partial-plan shortage: " << why
                                << ".\n";
                        }
                        processPlan(shortage, partialPlan, pb, ex, os, rl,
                            plans);
                    }
                }
                else {
                    cout << "Nothing was planned.\n";
                }
            }
            else {
                cout << "No order could be planned now.\n";
            }

        }
        else if (choice == 2) {
            string orderId = readId("Order ID: ");
            if (orderId.empty()) continue;
            Order* order = os.findOrder(orderId);
            if (order == nullptr) {
                cout << "Order " << orderId << " does not exist.\n";
            }
            else if (order->status != ORD_PENDING) {
                cout << "Order " << order->id << " is "
                    << orderStatusToString(order->status)
                    << "; only a Pending order can be planned.\n";
            }
            else {
                string why;
                PickingPlan* plan = pb.planPartial(order, rl, why);
                if (plan == nullptr) {
                    cout << "Order " << order->id << " cannot be planned: "
                        << why << ".\n";
                }
                else {
                    if (plan->partial) {
                        cout << "Only the available quantity is planned "
                            << "for order " << order->id << ".\n";
                        if (!why.empty()) {
                            cout << "Partial-plan shortage: " << why
                                << ".\n";
                        }
                    }
                    processPlan(order, plan, pb, ex, os, rl, plans);
                }
            }

        }
        else if (choice == 3) {
            if (plans.size() == 0) {
                cout << "No plan is waiting. Use option 1 to plan an "
                    << "order.\n";
                continue;
            }
            plans.displayAll();
            string orderId = readId("Order ID of the plan to execute: ");
            if (orderId.empty()) continue;
            Order* order = os.findOrder(orderId);
            PickingPlan* plan = (order == nullptr) ? nullptr
                : plans.findByOrder(order->id);
            if (plan == nullptr) {
                cout << "Order " << orderId << " has no assigned plan.\n";
            }
            else {
                ex.runExecuteMenu(plan);    // registry keeps ownership
            }

        }
        else if (choice == 4) {
            plans.displayAll();
        }
    }
}
