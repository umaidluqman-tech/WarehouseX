// product_tree.cpp - Module 2 (Member 2)
// AVL tree of products. Every node = one unique product and owns a
// linked list of RackEntry (the racks that hold it). Products are
// ordered with compareIds() from utils.cpp, so P9 comes before P10.
// Also contains the rack allocation rule used by Modules 3, 5 and 6.
#include "product_tree.h"
#include "utils.h"
#include <iostream>
#include <fstream>
using std::cout;
using std::ifstream;
using std::getline;

// ---------------------------------------------------------------
// Small private helpers (static = only visible inside this file)
// ---------------------------------------------------------------

// Returns the reason why a product cannot be inserted, or "" if
// everything is fine. 'duplicate' is told by the caller (it needs the
// tree). Used by insertProduct AND by loadProducts so both apply the
// same rules.
static string productProblem(const string& id, const string& name,
    double weight, int reorder,
    bool duplicate) {
    if (!isValidId(id, "P")) {
        return "ID '" + id + "' must be 'P' followed by digits";
    }
    if (name.empty()) {
        return "product name is empty";
    }
    if (weight <= 0.0) {
        return "unit weight must be greater than 0";
    }
    if (reorder < 0) {
        return "reorder level cannot be negative";
    }
    if (duplicate) {
        return "product " + id + " already exists";
    }
    return "";
}

// Same idea for a rack entry (used by addRackEntry and loadInventory).
static string rackEntryProblem(const string& productId,
    const string& rackId,
    bool productExists, bool rackKnown,
    bool duplicate, int qty) {
    if (!productExists) {
        return "product " + productId + " does not exist";
    }
    if (!rackKnown) {
        return "rack " + rackId + " is not in racks.txt";
    }
    if (duplicate) {
        return "product " + productId + " already has rack " + rackId;
    }
    if (qty < 0) {
        return "quantity cannot be negative";
    }
    return "";
}

// Prints one rejected-line message for the loaders (same style as
// Member 1's loaders).
static void printRejected(const string& file, int lineNo,
    const string& reason) {
    cout << "  [" << file << " line " << lineNo << "] REJECTED: "
        << reason << "\n";
}

// Has this rack already been chosen in the allocation list?
static bool isRackUsed(const AllocationNode* head, const string& rackId) {
    for (const AllocationNode* a = head; a != nullptr; a = a->next) {
        if (a->rackId == rackId) return true;
    }
    return false;
}

// Rack tie-break of the allocation rule: is rack A better than rack B?
//   1) smaller distance   2) larger available quantity
//   3) smaller RackID (compareIds)
static bool isBetterRack(int distA, const RackEntry* a,
    int distB, const RackEntry* b) {
    if (distA != distB) return distA < distB;
    if (a->available() != b->available()) {
        return a->available() > b->available();
    }
    return compareIds(a->rackId, b->rackId) < 0;
}

// Used by displayLowStock to know if at least one row was printed.
static int lowStockCount = 0;

// Prints one product (and its totals) for displayAllProducts.
static void printAllRec(const ProductNode* n) {
    if (n == nullptr) return;
    printAllRec(n->left);               // in-order: smaller ids first
    int total = 0;
    int available = 0;
    for (const RackEntry* r = n->racks; r != nullptr; r = r->next) {
        total += r->total;
        available += r->available();
    }
    cout << n->id << "  " << n->name << "  | " << n->unitWeight
        << " kg | reorder level " << n->reorderLevel
        << " | total " << total << " | available " << available << "\n";
    printAllRec(n->right);
}

// ===============================================================
// Construction / destruction
// ===============================================================

ProductTree::ProductTree() : root(nullptr) {}

ProductTree::~ProductTree() {
    destroy(root);
    root = nullptr;
}

// Post-order delete: children first, then the node itself and its
// rack list (so nothing leaks).
void ProductTree::destroy(ProductNode* n) {
    if (n == nullptr) return;
    destroy(n->left);
    destroy(n->right);
    freeRackList(n->racks);
    delete n;
}

// ===============================================================
// AVL helpers
// ===============================================================

// Height of a subtree. An empty subtree has height 0, a leaf has 1.
int ProductTree::heightOf(ProductNode* n) const {
    return (n == nullptr) ? 0 : n->height;
}

// Recompute the height of n from its two children.
void ProductTree::updateHeight(ProductNode* n) {
    int hl = heightOf(n->left);
    int hr = heightOf(n->right);
    n->height = 1 + (hl > hr ? hl : hr);
}

// Balance factor = height(left) - height(right).
// AVL rule: it must stay in -1, 0, +1 for every node.
int ProductTree::balanceFactor(ProductNode* n) const {
    if (n == nullptr) return 0;
    return heightOf(n->left) - heightOf(n->right);
}

// LL case. y's left child x moves up and y becomes x's right child.
//   before: y has left child x and right child C;
//           x has left child A and right child B
//   after : x is the root with left child A and right child y;
//           B (x's old right subtree) becomes y's left child
ProductNode* ProductTree::rotateRight(ProductNode* y) {
    ProductNode* x = y->left;
    ProductNode* b = x->right;
    x->right = y;
    y->left = b;
    updateHeight(y);        // y is lower now, so update it first
    updateHeight(x);
    return x;               // x is the new root of this subtree
}

// RR case (mirror image of rotateRight).
ProductNode* ProductTree::rotateLeft(ProductNode* x) {
    ProductNode* y = x->right;
    ProductNode* b = y->left;
    y->left = x;
    x->right = b;
    updateHeight(x);
    updateHeight(y);
    return y;
}

// Fix the balance of n if needed and return the new subtree root.
//   bf > +1 : left side too tall   LL -> rotateRight
//                                  LR -> rotateLeft(left) then rotateRight
//   bf < -1 : right side too tall  RR -> rotateLeft
//                                  RL -> rotateRight(right) then rotateLeft
ProductNode* ProductTree::rebalance(ProductNode* n) {
    updateHeight(n);
    int bf = balanceFactor(n);

    if (bf > 1) {
        if (balanceFactor(n->left) < 0) {       // LR case
            n->left = rotateLeft(n->left);
        }
        return rotateRight(n);                  // LL case (or after LR)
    }
    if (bf < -1) {
        if (balanceFactor(n->right) > 0) {      // RL case
            n->right = rotateRight(n->right);
        }
        return rotateLeft(n);                   // RR case (or after RL)
    }
    return n;                                   // already balanced
}

// Recursive insert (normal BST insert, then rebalance on the way
// back up). 'inserted' becomes false when the id already exists.
ProductNode* ProductTree::insertNode(ProductNode* n, ProductNode* fresh,
    bool& inserted) {
    if (n == nullptr) {
        inserted = true;
        return fresh;                           // found the empty place
    }
    int c = compareIds(fresh->id, n->id);
    if (c < 0) {
        n->left = insertNode(n->left, fresh, inserted);
    }
    else if (c > 0) {
        n->right = insertNode(n->right, fresh, inserted);
    }
    else {
        inserted = false;                       // duplicate id
        return n;
    }
    return rebalance(n);
}

// Smallest node of a subtree = go left as far as possible.
ProductNode* ProductTree::minNode(ProductNode* n) const {
    while (n != nullptr && n->left != nullptr) {
        n = n->left;
    }
    return n;
}

// Recursive delete. 3 cases for the node to remove:
//   leaf / one child : replace it by its child
//   two children     : copy the data of the smallest node of the
//                      right subtree (the successor) into this node,
//                      then delete the successor
// The removed product's rack list is freed. The tree is rebalanced
// on the way back up.
ProductNode* ProductTree::deleteNode(ProductNode* n, const string& id) {
    if (n == nullptr) return nullptr;           // id not found

    int c = compareIds(id, n->id);
    if (c < 0) {
        n->left = deleteNode(n->left, id);
    }
    else if (c > 0) {
        n->right = deleteNode(n->right, id);
    }
    else {
        if (n->left == nullptr || n->right == nullptr) {
            // 0 or 1 child
            ProductNode* child = (n->left != nullptr) ? n->left : n->right;
            freeRackList(n->racks);
            delete n;
            return child;                       // parent will rebalance
        }
        // 2 children: take over the successor's data and rack list
        ProductNode* succ = minNode(n->right);
        string succId = succ->id;               // copy: succ gets deleted
        freeRackList(n->racks);                 // old product's racks
        n->id = succ->id;
        n->name = succ->name;
        n->unitWeight = succ->unitWeight;
        n->reorderLevel = succ->reorderLevel;
        n->racks = succ->racks;                 // ownership moves to n
        succ->racks = nullptr;                  // so deleting succ is safe
        n->right = deleteNode(n->right, succId);
    }
    return rebalance(n);
}

// Binary search by compareIds.
ProductNode* ProductTree::searchNode(ProductNode* n, const string& id) const {
    while (n != nullptr) {
        int c = compareIds(id, n->id);
        if (c == 0) return n;
        n = (c < 0) ? n->left : n->right;
    }
    return nullptr;
}

// ===============================================================
// Helpers working on the rack lists
// ===============================================================

// Sum of the total quantities of a rack list.
int ProductTree::sumTotal(RackEntry* r) const {
    int sum = 0;
    for (; r != nullptr; r = r->next) sum += r->total;
    return sum;
}

// Sum of the available quantities (total - reserved).
int ProductTree::sumAvailable(RackEntry* r) const {
    int sum = 0;
    for (; r != nullptr; r = r->next) sum += r->available();
    return sum;
}

// Does any rack of this list hold a reservation?
bool ProductTree::anyReservation(RackEntry* r) const {
    for (; r != nullptr; r = r->next) {
        if (r->reserved > 0) return true;
    }
    return false;
}

// Find the entry of one rack inside a product's list.
RackEntry* ProductTree::findRack(ProductNode* p, const string& rackId) const {
    if (p == nullptr) return nullptr;
    for (RackEntry* r = p->racks; r != nullptr; r = r->next) {
        if (r->rackId == rackId) return r;
    }
    return nullptr;
}

// In-order walk: print products whose available stock is below the
// reorder level.
void ProductTree::lowStockRec(ProductNode* n) const {
    if (n == nullptr) return;
    lowStockRec(n->left);
    int available = sumAvailable(n->racks);
    if (available < n->reorderLevel) {
        cout << n->id << "  " << n->name << "  | available " << available
            << " < reorder level " << n->reorderLevel << "\n";
        lowStockCount++;
    }
    lowStockRec(n->right);
}

// Print the tree sideways: right subtree on top, root at the left.
void ProductTree::printTreeRec(ProductNode* n, int depth) const {
    if (n == nullptr) return;
    printTreeRec(n->right, depth + 1);
    for (int i = 0; i < depth; i++) cout << "      ";
    cout << n->id << " (h=" << n->height << ")\n";
    printTreeRec(n->left, depth + 1);
}

// Release the reservations of one order on EVERY rack of every
// product (whole tree walk). Adds the released units to the total.
void ProductTree::releaseOrderRec(ProductNode* n, const string& orderId,
    int& releasedTotal) {
    if (n == nullptr) return;
    releaseOrderRec(n->left, orderId, releasedTotal);
    for (RackEntry* r = n->racks; r != nullptr; r = r->next) {
        releasedTotal += rackReleaseOrder(r, orderId);
    }
    releaseOrderRec(n->right, orderId, releasedTotal);
}

// ===============================================================
// Loading from files
// ===============================================================

// products.txt  ->  ID,Name,unitWeightKg,reorderLevel
bool ProductTree::loadProducts(const string& file) {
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
        if (line.empty() || line[0] == '#') continue;   // blank / comment

        string parts[MAX_PARTS];
        int n = splitLine(line, ',', parts, MAX_PARTS);
        if (n != 4) {
            printRejected(file, lineNo,
                "expected 4 fields (ID,Name,weight,reorder) but found " +
                std::to_string(n) + ": " + line);
            rejected++;
            continue;
        }
        string id = toUpperCase(parts[0]);
        double weight = 0.0;
        int reorder = 0;
        if (!parseDouble(parts[2], weight)) {
            printRejected(file, lineNo,
                "unit weight '" + parts[2] + "' is not a number");
            rejected++;
            continue;
        }
        if (!parseInt(parts[3], reorder)) {
            printRejected(file, lineNo,
                "reorder level '" + parts[3] + "' is not a whole number");
            rejected++;
            continue;
        }
        string problem = productProblem(id, parts[1], weight, reorder,
            searchNode(root, id) != nullptr);
        if (!problem.empty()) {
            printRejected(file, lineNo, problem);
            rejected++;
            continue;
        }
        insertProduct(id, parts[1], weight, reorder);   // cannot fail now
        loaded++;
    }
    cout << file << ": " << loaded << " product(s) loaded, "
        << rejected << " line(s) rejected.\n";
    return true;
}

// inventory.txt  ->  ProductID,RackID,totalQty   (reserved starts at 0)
bool ProductTree::loadInventory(const string& file,
    const RackRegistry& racks) {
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
        if (n != 3) {
            printRejected(file, lineNo,
                "expected 3 fields (ProductID,RackID,qty) but found " +
                std::to_string(n) + ": " + line);
            rejected++;
            continue;
        }
        string productId = toUpperCase(parts[0]);
        string rackId = toUpperCase(parts[1]);
        int qty = 0;
        if (!parseInt(parts[2], qty)) {
            printRejected(file, lineNo,
                "quantity '" + parts[2] + "' is not a whole number");
            rejected++;
            continue;
        }
        ProductNode* p = searchNode(root, productId);
        string problem = rackEntryProblem(productId, rackId, p != nullptr,
            racks.rackExists(rackId),
            findRack(p, rackId) != nullptr,
            qty);
        if (!problem.empty()) {
            printRejected(file, lineNo, problem);
            rejected++;
            continue;
        }
        addRackEntry(productId, rackId, qty, racks);    // cannot fail now
        loaded++;
    }
    cout << file << ": " << loaded << " inventory line(s) loaded, "
        << rejected << " line(s) rejected.\n";
    return true;
}

// ===============================================================
// Module 2 operations
// ===============================================================

// Op 1: insert a new product.
bool ProductTree::insertProduct(const string& id, const string& name,
    double weight, int reorder) {
    string problem = productProblem(id, name, weight, reorder,
        searchNode(root, id) != nullptr);
    if (!problem.empty()) {
        cout << "Cannot insert product: " << problem << ".\n";
        return false;
    }
    ProductNode* fresh = new ProductNode;
    fresh->id = id;
    fresh->name = name;
    fresh->unitWeight = weight;
    fresh->reorderLevel = reorder;
    fresh->racks = nullptr;
    fresh->left = nullptr;
    fresh->right = nullptr;
    fresh->height = 1;                          // a new node is a leaf

    bool inserted = false;
    root = insertNode(root, fresh, inserted);
    if (!inserted) {                            // should not happen
        delete fresh;
        return false;
    }
    return true;
}

// Ops 2 + 11: delete a product. Refused if any rack holds a
// reservation for it (the stock is promised to an order).
bool ProductTree::deleteProduct(const string& id) {
    ProductNode* p = searchNode(root, id);
    if (p == nullptr) {
        cout << "Cannot delete: product " << id << " does not exist.\n";
        return false;
    }
    if (anyReservation(p->racks)) {
        for (RackEntry* r = p->racks; r != nullptr; r = r->next) {
            if (r->reserved > 0) {
                cout << "Cannot delete product " << id << ": rack "
                    << r->rackId << " holds a reservation ("
                    << r->reserved << " unit(s) reserved).\n";
                break;
            }
        }
        return false;
    }
    root = deleteNode(root, id);
    return true;
}

// Op 3: search by ID.
ProductNode* ProductTree::searchProduct(const string& id) const {
    return searchNode(root, id);
}

// Op 4: add a rack entry to a product (reserved starts at 0).
bool ProductTree::addRackEntry(const string& productId,
    const string& rackId, int qty,
    const RackRegistry& racks) {
    ProductNode* p = searchNode(root, productId);
    string problem = rackEntryProblem(productId, rackId, p != nullptr,
        racks.rackExists(rackId),
        findRack(p, rackId) != nullptr, qty);
    if (!problem.empty()) {
        cout << "Cannot add rack entry: " << problem << ".\n";
        return false;
    }
    if (p == nullptr) {         // cannot happen (checked above), but makes
        return false;           // the null-pointer rule explicit
    }
    RackEntry* entry = new RackEntry;
    entry->rackId = rackId;
    entry->total = qty;
    entry->reserved = 0;
    entry->reservations = nullptr;
    entry->next = nullptr;

    // append at the END so the list keeps the file order
    if (p->racks == nullptr) {
        p->racks = entry;
    }
    else {
        RackEntry* last = p->racks;
        while (last->next != nullptr) last = last->next;
        last->next = entry;
    }
    return true;
}

// Op 5: manual administrative quantity update. The old quantity is
// returned so the menu can record it for Module 8 (undo).
bool ProductTree::updateQuantity(const string& productId,
    const string& rackId, int newTotal,
    int& oldQtyOut) {
    RackEntry* r = findRack(searchNode(root, productId), rackId);
    int oldQty = (r != nullptr) ? r->total : 0;
    string reason;
    if (!setQuantityChecked(productId, rackId, newTotal, reason)) {
        cout << "Cannot update quantity: " << reason << ".\n";
        return false;
    }
    oldQtyOut = oldQty;
    return true;
}

// The one place that changes a rack's total quantity by hand. Used
// by updateQuantity AND by Module 8 undo. Nothing changes on failure
// and the reason is returned (not printed) so the caller can show it.
bool ProductTree::setQuantityChecked(const string& productId,
    const string& rackId, int newTotal,
    string& reason) {
    ProductNode* p = searchNode(root, productId);
    if (p == nullptr) {
        reason = "product " + productId + " no longer exists";
        return false;
    }
    RackEntry* r = findRack(p, rackId);
    if (r == nullptr) {
        reason = "rack entry " + rackId + " no longer exists for product " +
            productId;
        return false;
    }
    if (newTotal < 0) {
        reason = "quantity " + std::to_string(newTotal) +
            " cannot be negative";
        return false;
    }
    if (newTotal < r->reserved) {
        reason = "quantity " + std::to_string(newTotal) +
            " is below the reserved quantity " +
            std::to_string(r->reserved);
        return false;
    }
    r->total = newTotal;
    return true;
}

// Op 6: remove a rack entry only when it is completely empty.
bool ProductTree::removeRackEntry(const string& productId,
    const string& rackId) {
    ProductNode* p = searchNode(root, productId);
    if (p == nullptr) {
        cout << "Cannot remove rack entry: product " << productId
            << " does not exist.\n";
        return false;
    }
    RackEntry* prev = nullptr;
    RackEntry* cur = p->racks;
    while (cur != nullptr && cur->rackId != rackId) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == nullptr) {
        cout << "Cannot remove rack entry: product " << productId
            << " has no rack " << rackId << ".\n";
        return false;
    }
    if (cur->total != 0 || cur->reserved != 0) {
        cout << "Cannot remove rack entry: rack " << rackId << " still has "
            << cur->total << " unit(s) in stock and " << cur->reserved
            << " reserved (both must be 0).\n";
        return false;
    }
    if (prev == nullptr) p->racks = cur->next;  // removing the first node
    else prev->next = cur->next;
    rackFreeReservations(cur);
    delete cur;
    return true;
}

// Op 7: show all racks of a product.
void ProductTree::displayRacks(const string& productId) const {
    ProductNode* p = searchNode(root, productId);
    if (p == nullptr) {
        cout << "Product " << productId << " does not exist.\n";
        return;
    }
    cout << "\nProduct " << p->id << " (" << p->name << ")\n";
    if (p->racks == nullptr) {
        cout << "  (no racks hold this product)\n";
        return;
    }
    for (RackEntry* r = p->racks; r != nullptr; r = r->next) {
        cout << "  Rack " << r->rackId << ": total " << r->total
            << " | reserved " << r->reserved << " | available "
            << r->available() << "\n";
    }
}

// Op 8: total stock over all racks (-1 if the product is missing).
int ProductTree::totalStock(const string& productId) const {
    ProductNode* p = searchNode(root, productId);
    if (p == nullptr) return -1;
    return sumTotal(p->racks);
}

// Op 9: available stock (total - reserved) over all racks.
int ProductTree::availableStock(const string& productId) const {
    ProductNode* p = searchNode(root, productId);
    if (p == nullptr) return -1;
    return sumAvailable(p->racks);
}

// Op 10: products whose available stock is below the reorder level.
void ProductTree::displayLowStock() const {
    cout << "\n===== Products below their reorder level =====\n";
    lowStockCount = 0;
    lowStockRec(root);
    if (lowStockCount == 0) {
        cout << "No product is below its reorder level.\n";
    }
}

// Print every product (in-order = sorted by ID).
void ProductTree::displayAllProducts() const {
    cout << "\n===== All products =====\n";
    if (root == nullptr) {
        cout << "(no products)\n";
        return;
    }
    printAllRec(root);
}

// Print the tree shape with heights (screenshot proof of balance).
void ProductTree::displayTreeShape() const {
    cout << "\n===== AVL tree shape (right side on top, h = height) =====\n";
    if (root == nullptr) {
        cout << "(tree is empty)\n";
        return;
    }
    printTreeRec(root, 0);
}

// ===============================================================
// API used by Modules 3, 5 and 6
// ===============================================================

// Rack allocation rule (PDF Module 2). Changes NO data: it only
// returns a list of (rack, quantity) pairs.
//   repeat while quantity is still missing:
//     candidates = racks with available > 0, not chosen yet and
//                  reachable from refLocation (Dijkstra distance)
//     A) if one rack can supply ALL that is still missing, take it
//        from the nearest such rack
//     B) otherwise take ALL the available stock of the nearest rack
//   ties: smaller distance, then larger available, then smaller RackID
// shortfallOut = units that no rack could supply (0 = fully served).
AllocationNode* ProductTree::allocateStock(const string& productId,
    int qty,
    const string& refLocation,
    Graph& g,
    const RackRegistry& reg,
    int& shortfallOut) {
    shortfallOut = (qty > 0) ? qty : 0;
    ProductNode* p = searchNode(root, productId);
    if (p == nullptr || qty <= 0) return nullptr;

    AllocationNode* head = nullptr;
    AllocationNode* tail = nullptr;
    int remaining = qty;

    while (remaining > 0) {
        RackEntry* bestFull = nullptr;      // can supply everything left
        int bestFullDist = 0;
        RackEntry* bestAny = nullptr;       // any rack with stock
        int bestAnyDist = 0;

        for (RackEntry* r = p->racks; r != nullptr; r = r->next) {
            if (r->available() <= 0) continue;          // nothing to take
            if (isRackUsed(head, r->rackId)) continue;  // never reuse
            string loc;
            if (!reg.getLocationOfRack(r->rackId, loc)) continue;
            int d = g.shortestDistance(refLocation, loc);
            if (d == NO_ROUTE) continue;                // unreachable

            if (bestAny == nullptr ||
                isBetterRack(d, r, bestAnyDist, bestAny)) {
                bestAny = r;
                bestAnyDist = d;
            }
            if (r->available() >= remaining &&
                (bestFull == nullptr ||
                    isBetterRack(d, r, bestFullDist, bestFull))) {
                bestFull = r;
                bestFullDist = d;
            }
        }

        RackEntry* chosen = (bestFull != nullptr) ? bestFull : bestAny;
        if (chosen == nullptr) break;           // no usable rack is left
        int take = (bestFull != nullptr) ? remaining : chosen->available();

        AllocationNode* node = new AllocationNode;
        node->rackId = chosen->rackId;
        node->qty = take;
        node->next = nullptr;
        if (tail == nullptr) head = node;       // keep the order chosen
        else tail->next = node;
        tail = node;
        remaining -= take;
    }
    shortfallOut = remaining;
    return head;
}

// Reserve qty at one rack for an order.
bool ProductTree::reserveStock(const string& productId,
    const string& rackId, int qty,
    const string& orderId) {
    RackEntry* r = findRack(searchNode(root, productId), rackId);
    if (r == nullptr) {
        cout << "Cannot reserve: product " << productId << " has no rack "
            << rackId << ".\n";
        return false;
    }
    if (!rackReserve(r, orderId, qty)) {
        cout << "Cannot reserve " << qty << " unit(s) of " << productId
            << " on " << rackId << ": only " << r->available()
            << " available.\n";
        return false;
    }
    return true;
}

// Release every reservation of an order in the whole tree.
int ProductTree::releaseOrderReservations(const string& orderId) {
    int released = 0;
    releaseOrderRec(root, orderId, released);
    return released;
}

// Module 6: a robot takes qty units (total and reserved go down).
bool ProductTree::collectStock(const string& productId,
    const string& rackId, int qty,
    const string& orderId) {
    RackEntry* r = findRack(searchNode(root, productId), rackId);
    if (r == nullptr) {
        cout << "Cannot collect: product " << productId << " has no rack "
            << rackId << ".\n";
        return false;
    }
    if (!rackCollect(r, orderId, qty)) {
        cout << "Cannot collect " << qty << " unit(s) of " << productId
            << " from " << rackId << " for order " << orderId
            << ": not enough reserved.\n";
        return false;
    }
    return true;
}

// How many units of this rack are reserved by this order (0 if none).
int ProductTree::reservedFor(const string& productId,
    const string& rackId,
    const string& orderId) const {
    RackEntry* r = findRack(searchNode(root, productId), rackId);
    if (r == nullptr) return 0;
    for (ReservationNode* n = r->reservations; n != nullptr; n = n->next) {
        if (n->orderId == orderId) return n->qty;
    }
    return 0;
}