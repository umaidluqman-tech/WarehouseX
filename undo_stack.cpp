// undo_stack.cpp - Module 8 (Member 1)
// Linked-list UndoStack (LIFO) and UndoManager for quantity updates,
// pathway blocks, and robot maintenance state changes.
#include "undo_stack.h"
#include "utils.h"
#include <iostream>
using namespace std;

// ===============================================================
// UndoStack - singly linked LIFO stack (push / pop at top)
// ===============================================================

UndoStack::UndoStack() : top(nullptr), size(0) {}

// Destructor pops and deletes every remaining record to prevent memory leaks.
UndoStack::~UndoStack() {
    while (pop()) {}    // delete every remaining record
}

// Push a new operation record onto the top of the stack (O(1) time).
void UndoStack::push(OpRecord* rec) {
    if (rec == nullptr) return;
    rec->next = top;    // point new record to current top
    top = rec;          // update top pointer
    size++;
}

// Return the top record without removing it (O(1) time).
OpRecord* UndoStack::peek() const {
    return top;
}

// Remove and delete the top record from the stack (O(1) time). False if empty.
bool UndoStack::pop() {
    if (top == nullptr) return false;
    OpRecord* old = top;    // save top node so we can delete it
    top = top->next;        // move top down to the next record
    delete old;             // free memory
    size--;
    return true;
}

bool UndoStack::isEmpty() const {
    return top == nullptr;
}

int UndoStack::getSize() const {
    return size;
}

// ===============================================================
// UndoManager - recording, inspecting, undoing and discarding
// ===============================================================

// Record a manual inventory quantity update from Module 2 onto the stack.
void UndoManager::recordQtyUpdate(const string& productId,
                                  const string& rackId,
                                  int oldQty, int newQty) {
    OpRecord* rec = new OpRecord;
    rec->type = OP_QTY_UPDATE;
    rec->productId = productId;
    rec->rackId = rackId;
    rec->oldQty = oldQty;
    rec->newQty = newQty;
    rec->oldRobotStatus = RS_AVAILABLE;
    rec->next = nullptr;
    stack.push(rec);
}

// Record a pathway block (OPEN -> BLOCKED) from Module 1 onto the stack.
void UndoManager::recordBlockPath(const string& a, const string& b) {
    OpRecord* rec = new OpRecord;
    rec->type = OP_BLOCK_PATH;
    rec->locA = a;
    rec->locB = b;
    rec->oldQty = 0;
    rec->newQty = 0;
    rec->oldRobotStatus = RS_AVAILABLE;
    rec->next = nullptr;
    stack.push(rec);
}

// Record a robot maintenance status change from Module 4 onto the stack.
void UndoManager::recordRobotMaintenance(const string& robotId,
                                         RobotStatus oldStatus) {
    OpRecord* rec = new OpRecord;
    rec->type = OP_ROBOT_MAINT;
    rec->robotId = robotId;
    rec->oldRobotStatus = oldStatus;
    rec->oldQty = 0;
    rec->newQty = 0;
    rec->next = nullptr;
    stack.push(rec);
}

// Peek at the top record and display the most recent reversible operation.
void UndoManager::displayLast() const {
    OpRecord* rec = stack.peek();
    if (rec == nullptr) {
        cout << "Undo history is empty.\n";
        return;
    }
    cout << "Last recorded operation (" << stack.getSize()
         << " item(s) on stack): ";
    switch (rec->type) {
        case OP_QTY_UPDATE:
            cout << "[Quantity Update] Product " << rec->productId
                 << " on Rack " << rec->rackId
                 << ": " << rec->oldQty << " -> " << rec->newQty << "\n";
            break;
        case OP_BLOCK_PATH:
            cout << "[Block Pathway] " << rec->locA << " - " << rec->locB
                 << " (was OPEN -> BLOCKED)\n";
            break;
        case OP_ROBOT_MAINT:
            cout << "[Robot Maintenance] Robot " << rec->robotId
                 << " (previous status: "
                 << robotStatusToString(rec->oldRobotStatus) << ")\n";
            break;
    }
}

// Undo the top operation if consistency rules allow; otherwise reject and keep on stack.
bool UndoManager::undoLast(ProductTree& tree, Graph& graph,
                           RobotList& robots) {
    OpRecord* rec = stack.peek();
    if (rec == nullptr) {
        cout << "Nothing to undo: the undo stack is empty.\n";
        return false;
    }

    // Case 1: Restore previous rack quantity (rejected if < reserved or rack missing).
    if (rec->type == OP_QTY_UPDATE) {
        string reason;
        if (!tree.setQuantityChecked(rec->productId, rec->rackId,
                                     rec->oldQty, reason)) {
            cout << "Undo rejected: " << reason << "\n";
            return false;   // keep entry on stack, change nothing
        }
        cout << "Undo applied: Product " << rec->productId
             << " on Rack " << rec->rackId
             << " restored to quantity " << rec->oldQty << ".\n";
        stack.pop();
        return true;
    }

    // Case 2: Reopen a blocked pathway back to OPEN.
    if (rec->type == OP_BLOCK_PATH) {
        PathStatus st;
        if (!graph.getPathwayStatus(rec->locA, rec->locB, st) ||
            st != PATH_BLOCKED) {
            cout << "Pathway " << rec->locA << " - " << rec->locB
                 << ": nothing to restore (pathway was removed or is "
                 << "already OPEN).\n";
            stack.pop();
            return false;
        }
        graph.reopenPathway(rec->locA, rec->locB);
        cout << "Undo applied: Pathway " << rec->locA << " - " << rec->locB
             << " reopened to OPEN.\n";
        stack.pop();
        return true;
    }

    // Case 3: Restore robot status (rejected if robot is missing, active, or charging).
    if (rec->type == OP_ROBOT_MAINT) {
        Robot* robot = robots.findRobot(rec->robotId);
        if (robot == nullptr) {
            cout << "Undo rejected: robot " << rec->robotId
                 << " no longer exists.\n";
            return false;
        }
        RobotStatus cur = robot->getStatus();
        if (robot->hasActiveTask() || cur == RS_ASSIGNED) {
            cout << "Undo rejected: robot " << rec->robotId
                 << " currently has an active task.\n";
            return false;
        }
        if (cur == RS_CHARGING) {
            cout << "Undo rejected: robot " << rec->robotId
                 << " is currently Charging.\n";
            return false;
        }
        if (cur == RS_WAIT_CHARGE) {
            cout << "Undo rejected: robot " << rec->robotId
                 << " is currently Waiting for Charging.\n";
            return false;
        }
        robot->setStatus(rec->oldRobotStatus);
        cout << "Undo applied: Robot " << rec->robotId
             << " status restored to "
             << robotStatusToString(rec->oldRobotStatus) << ".\n";
        stack.pop();
        return true;
    }

    return false;
}

// Manually remove the top entry from the stack without undoing it.
bool UndoManager::discardTop() {
    if (stack.isEmpty()) {
        cout << "Undo history is already empty.\n";
        return false;
    }
    stack.pop();
    cout << "Top undo entry discarded.\n";
    return true;
}