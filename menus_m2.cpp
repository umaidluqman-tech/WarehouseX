// menus_m2.cpp - Member 2
// Console menus for Module 2 (Inventory / AVL tree) and Module 3
// (Customer orders). Every input is read with the safe readers from
// utils.h, so bad input can never crash the program. If the input
// ends (EOF) the readers return an empty string / the lowest value,
// and every menu then stops cleanly instead of looping forever.
#include "menus_m2.h"
#include "utils.h"
#include <iostream>
using namespace std;

// ---------------------------------------------------------------
// Small private helpers
// ---------------------------------------------------------------

// Asks for two IDs (for example product + rack). False if input ended.
static bool askTwoIds(const string& promptA, const string& promptB,
    string& a, string& b) {
    a = readId(promptA);
    if (a.empty()) return false;
    b = readId(promptB);
    return !b.empty();
}

// Asks for products in a loop (product ID + quantity) and adds each
// one to the order. Returns how many items were added successfully.
// The user stops by answering "n".
static int askItemsForOrder(OrderSystem& os, ProductTree& t,
    const string& orderId) {
    int added = 0;
    bool again = true;
    while (again) {
        string productId = readId("Product ID: ");
        if (productId.empty()) break;               // input ended
        int qty = readIntInRange("Quantity (1 or more): ", 1, 1000000);
        if (os.addItemToOrder(orderId, productId, qty, t)) {
            cout << "Added " << qty << " x " << productId << " to order "
                << orderId << ".\n";
            added++;
        }
        again = readYesNo("Add another product?");
    }
    return added;
}

// ===============================================================
// Inventory menu (Module 2)
// ===============================================================
void runInventoryMenu(ProductTree& t, RackRegistry& reg,
    UndoManager& undo, OrderSystem& os) {
    bool running = true;
    while (running) {
        cout << "\n----- Inventory and racks (Module 2) -----\n"
            << " 1. Insert a new product\n"
            << " 2. Delete a product\n"
            << " 3. Search a product by ID\n"
            << " 4. Add a rack entry to a product\n"
            << " 5. Update the quantity of a product in a rack\n"
            << " 6. Remove a rack entry (must be empty)\n"
            << " 7. Display all racks of a product\n"
            << " 8. Total stock of a product\n"
            << " 9. Available stock of a product\n"
            << "10. Products below their reorder level\n"
            << "11. Display all products\n"
            << "12. Show the AVL tree shape\n"
            << " 0. Back\n";
        int choice = readIntInRange("Choose: ", 0, 12);

        if (choice == 0) {
            running = false;

        }
        else if (choice == 1) {
            string id = readId("New product ID (e.g. P12): ");
            if (id.empty()) continue;
            string name = readText("Product name: ");
            if (name.empty()) continue;
            double weight = readDoubleInRange("Unit weight in kg (more than 0): ",
                0.001, 100000.0);
            int reorder = readIntInRange("Reorder level (0 or more): ",
                0, 1000000);
            if (t.insertProduct(id, name, weight, reorder)) {
                cout << "Product " << id << " added.\n";
            }

        }
        else if (choice == 2) {
            string id = readId("Product ID to delete: ");
            if (id.empty()) continue;
            if (t.searchProduct(id) == nullptr) {
                cout << "Product " << id << " does not exist.\n";
            }
            else if (os.productInUse(id)) {
                // an order that is not finished still needs this product
                cout << "Cannot delete product " << id << ": it is used by "
                    << "an order that is not Completed or Cancelled.\n";
            }
            else if (readYesNo("Delete product " + id + " permanently?")) {
                // deleteProduct also refuses when a rack holds a reservation
                if (t.deleteProduct(id)) {
                    cout << "Product " << id << " deleted.\n";
                }
            }
            else {
                cout << "Nothing was deleted.\n";
            }

        }
        else if (choice == 3) {
            string id = readId("Product ID: ");
            if (id.empty()) continue;
            ProductNode* p = t.searchProduct(id);
            if (p == nullptr) {
                cout << "Product " << id << " does not exist.\n";
            }
            else {
                cout << "Found: " << p->id << " | " << p->name << " | "
                    << p->unitWeight << " kg | reorder level "
                    << p->reorderLevel << "\n";
                t.displayRacks(p->id);
            }

        }
        else if (choice == 4) {
            string productId, rackId;
            if (!askTwoIds("Product ID: ", "Rack ID (e.g. RK04): ",
                productId, rackId)) continue;
            int qty = readIntInRange("Quantity in this rack (0 or more): ",
                0, 1000000);
            if (t.addRackEntry(productId, rackId, qty, reg)) {
                cout << "Rack " << rackId << " added to " << productId
                    << " with " << qty << " unit(s).\n";
            }

        }
        else if (choice == 5) {
            string productId, rackId;
            if (!askTwoIds("Product ID: ", "Rack ID: ",
                productId, rackId)) continue;
            int newTotal = readIntInRange("New total quantity (0 or more): ",
                0, 1000000);
            int oldQty = 0;
            if (t.updateQuantity(productId, rackId, newTotal, oldQty)) {
                if (oldQty == newTotal) {
                    cout << "The quantity was already " << newTotal
                        << "; nothing changed.\n";
                }
                else {
                    // Module 8: remember it so it can be undone
                    undo.recordQtyUpdate(productId, rackId, oldQty, newTotal);
                    cout << "Quantity of " << productId << " on " << rackId
                        << " changed from " << oldQty << " to " << newTotal
                        << ".\n";
                }
            }

        }
        else if (choice == 6) {
            string productId, rackId;
            if (!askTwoIds("Product ID: ", "Rack ID: ",
                productId, rackId)) continue;
            if (t.removeRackEntry(productId, rackId)) {
                cout << "Rack " << rackId << " removed from " << productId
                    << ".\n";
            }

        }
        else if (choice == 7) {
            string id = readId("Product ID: ");
            if (!id.empty()) t.displayRacks(id);

        }
        else if (choice == 8) {
            string id = readId("Product ID: ");
            if (id.empty()) continue;
            int total = t.totalStock(id);
            if (total < 0) {
                cout << "Product " << id << " does not exist.\n";
            }
            else {
                cout << "Total stock of " << id << ": " << total
                    << " unit(s).\n";
            }

        }
        else if (choice == 9) {
            string id = readId("Product ID: ");
            if (id.empty()) continue;
            int available = t.availableStock(id);
            if (available < 0) {
                cout << "Product " << id << " does not exist.\n";
            }
            else {
                cout << "Available stock of " << id << " (total minus "
                    << "reserved): " << available << " unit(s).\n";
            }

        }
        else if (choice == 10) {
            t.displayLowStock();

        }
        else if (choice == 11) {
            t.displayAllProducts();

        }
        else if (choice == 12) {
            t.displayTreeShape();
        }
    }
}

// ===============================================================
// Orders menu (Module 3)
// ===============================================================
void runOrderMenu(OrderSystem& os, ProductTree& t, RobotList& robots,
    PlanRegistry& plans) {
    bool running = true;
    while (running) {
        cout << "\n----- Customer orders (Module 3) -----\n"
            << " 1. Load orders from a file\n"
            << " 2. Add a new order\n"
            << " 3. Add products to an existing order\n"
            << " 4. Search an order by ID\n"
            << " 5. Enqueue pending order(s)\n"
            << " 6. Display pending orders (front to rear)\n"
            << " 7. View the front order (peek) and the queue size\n"
            << " 8. Cancel an order\n"
            << " 9. Remove cancelled orders from the queue\n"
            << "10. Show an order's status and the allowed changes\n"
            << "11. Display completed and pending orders\n"
            << "12. Re-queue an unfinished (Partially Fulfilled) order\n"
            << " 0. Back\n";
        int choice = readIntInRange("Choose: ", 0, 12);

        if (choice == 0) {
            running = false;

        }
        else if (choice == 1) {
            string file = readText("Orders file name: ");
            if (!file.empty()) os.loadOrders(file, t);

        }
        else if (choice == 2) {
            string orderId = readId("New order ID (e.g. O301): ");
            if (orderId.empty()) continue;
            string custId = readId("Customer ID (e.g. CU12): ");
            if (custId.empty()) continue;
            if (!os.addOrder(orderId, custId)) continue;    // prints why
            cout << "Order " << orderId << " created. Add its products:\n";
            int added = askItemsForOrder(os, t, orderId);
            if (added > 0) {
                // enqueue at the REAR once it has at least one item
                if (os.enqueuePending(orderId)) {
                    cout << "Order " << orderId << " joined the rear of the "
                        << "queue (queue size "
                        << os.getQueue().size() << ").\n";
                }
            }
            else {
                cout << "Order " << orderId << " has no items, so it was "
                    << "NOT queued. Use option 3 to add products, then "
                    << "option 5 to enqueue it.\n";
            }

        }
        else if (choice == 3) {
            string orderId = readId("Order ID: ");
            if (orderId.empty()) continue;
            Order* order = os.findOrder(orderId);
            if (order == nullptr) {
                cout << "Order " << orderId << " does not exist.\n";
                continue;
            }
            order->display();
            int added = askItemsForOrder(os, t, order->id);
            // offer to queue it if it is ready but still outside the queue
            if (added > 0 && order->status == ORD_PENDING &&
                !os.getQueue().contains(order->id)) {
                if (readYesNo("Order " + order->id +
                    " is not in the queue. Enqueue it now?")) {
                    if (os.enqueuePending(order->id)) {
                        cout << "Order " << order->id << " joined the rear "
                            << "of the queue.\n";
                    }
                }
            }

        }
        else if (choice == 4) {
            string orderId = readId("Order ID: ");
            if (orderId.empty()) continue;
            Order* order = os.findOrder(orderId);
            if (order == nullptr) {
                cout << "Order " << orderId << " does not exist.\n";
            }
            else {
                order->display();
                cout << "   In the pending queue: "
                    << (os.getQueue().contains(order->id) ? "yes" : "no")
                    << "\n";
            }

        }
        else if (choice == 5) {
            cout << " 1. Enqueue one order by ID\n"
                << " 2. Enqueue every eligible Pending order\n";
            int how = readIntInRange("Choose: ", 1, 2);
            if (how == 1) {
                string orderId = readId("Order ID: ");
                if (orderId.empty()) continue;
                if (os.enqueuePending(orderId)) {
                    cout << "Order " << orderId << " joined the rear of the "
                        << "queue (queue size " << os.getQueue().size()
                        << ").\n";
                }
            }
            else {
                int added = os.enqueueAllPending();
                cout << added << " order(s) added to the queue (queue size "
                    << os.getQueue().size() << ").\n";
            }

        }
        else if (choice == 6) {
            os.displayQueue();                      // removes nothing

        }
        else if (choice == 7) {
            os.peekFront();

        }
        else if (choice == 8) {
            string orderId = readId("Order ID to cancel: ");
            if (orderId.empty()) continue;
            Order* order = os.findOrder(orderId);
            if (order == nullptr) {
                cout << "Order " << orderId << " does not exist.\n";
            }
            else if (readYesNo("Cancel order " + order->id + " (currently "
                + orderStatusToString(order->status)
                + ")?")) {
                if (os.cancelOrder(order->id, t, robots, plans)) {
                    cout << "Order " << order->id << " cancelled.\n";
                }
            }
            else {
                cout << "Nothing was cancelled.\n";
            }

        }
        else if (choice == 9) {
            int removed = os.purgeCancelledFromQueue();
            cout << removed << " cancelled order(s) removed from the queue.\n";

        }
        else if (choice == 10) {
            // The status changes by itself when a plan is confirmed or a
            // trip is executed (Modules 5 and 6). A free manual change
            // could leave stock or a robot in an inconsistent state, so
            // this option only SHOWS the status and the allowed changes.
            string orderId = readId("Order ID: ");
            if (orderId.empty()) continue;
            Order* order = os.findOrder(orderId);
            if (order == nullptr) {
                cout << "Order " << orderId << " does not exist.\n";
                continue;
            }
            order->display();
            const OrderStatus all[6] = { ORD_PENDING, ORD_RESERVED,
                                        ORD_ASSIGNED, ORD_PARTIAL,
                                        ORD_COMPLETED, ORD_CANCELLED };
            cout << "   Allowed next status: ";
            bool any = false;
            for (int i = 0; i < 6; i++) {
                if (isStatusTransitionAllowed(order->status, all[i])) {
                    if (any) cout << ", ";
                    cout << orderStatusToString(all[i]);
                    any = true;
                }
            }
            cout << (any ? "" : "none (final status)") << "\n"
                << "   (Status is updated automatically by planning and "
                << "execution.)\n";

        }
        else if (choice == 11) {
            os.displayCompletedAndPending();

        }
        else if (choice == 12) {
            string orderId = readId("Order ID: ");
            if (orderId.empty()) continue;
            if (os.requeueRemainder(orderId)) {
                cout << "Order " << orderId << " is Pending again and joined "
                    << "the rear of the queue.\n";
            }
        }
    }
}
