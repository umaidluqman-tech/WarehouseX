# WarehouseX — Intelligent Warehouse Robot & Automated Order Fulfillment System

[![Language](https://img.shields.io/badge/Language-C%2B%2B17-00599C?style=flat-square&logo=c%2B%2B)](https://isocpp.org/)
[![IDE](https://img.shields.io/badge/IDE-Visual%20Studio%202022-5C2D91?style=flat-square&logo=visualstudio)](https://visualstudio.microsoft.com/)
[![Course](https://img.shields.io/badge/Course-CL2001%20Data%20Structures-2EA44F?style=flat-square)](#)
[![STL](https://img.shields.io/badge/STL%20Containers-None%20(100%25%20Manual)-critical?style=flat-square)](#data-structures--algorithms)

A console-based, menu-driven C++ warehouse automation system designed for **CL2001 – Data Structures (Fall 2026)**. **WarehouseX** manages warehouse graph topology, AVL-indexed product inventory, multi-rack stock reservations, FCFS order queues, polymorphic autonomous robots, multi-trip picking-plan generation, battery charging stations, and a transactional undo history—implemented **entirely from scratch without STL containers**.

---

## Table of Contents
- [Key Features & Modules](#key-features--modules)
- [Data Structures & Algorithms](#data-structures--algorithms)
- [Project Architecture](#project-architecture)
- [Domain Rules & Formulas](#domain-rules--formulas)
- [Input Data Files](#input-data-files)
- [Getting Started (Build & Run)](#getting-started-build--run)
- [Team & Contributions](#team--contributions)

---

## Key Features & Modules

| Module | Name | Core Capabilities |
| :--- | :--- | :--- |
| **Module 1** | **Warehouse Layout & Pathway Management** | Models the facility as an undirected weighted graph (`RACK`, `PACKING`, `CHARGING` nodes). Supports adding nodes/edges, blocking/reopening/removing pathways, BFS connectivity checks, and deterministic Dijkstra shortest-path routing. |
| **Module 2** | **Product Inventory & Storage Rack Management** | Indexes products in a self-balancing **AVL Tree** where each node links to a list of storage racks (`RK##`) and active order reservations. Enforces deterministic nearest-rack stock allocation and tracks reorder thresholds. |
| **Module 3** | **Customer Order Management** | Maintains a master linked list of orders (`Pending`, `Reserved`, `Assigned`, `Partially Fulfilled`, `Completed`, `Cancelled`) alongside a FIFO queue for pending orders with O(n) mid-queue cancellation. |
| **Module 4** | **Robot Fleet Management** | Uses OOP polymorphism (`Robot` base class with `Picker`, `Carrier`, and `HeavyDuty` subclasses) to enforce weight/capacity eligibility, track battery levels, and manage maintenance states. |
| **Module 5** | **Intelligent Assignment & Picking Plan Generation** | Applies the **Nearest-Reachable-Rack** heuristic to split heavy orders into multi-trip routes, selects the optimal robot (fewest trips → shortest distance → smallest `RobotID`), and performs atomic all-or-nothing stock reservation. |
| **Module 6** | **Order Picking & Delivery Execution** | Executes assigned plans trip-by-trip with strict *validate-first, apply-second* checks, idempotent stop collection flags, live route recalculation on blocked paths, and front-of-queue re-enqueueing on cancellation. |
| **Module 7** | **Robot Battery & Charging Management** | Manages multi-slot charging stations (`C##`) with dedicated per-station FIFO waiting queues, automatic next-in-line promotion upon charge completion, and low-battery (`< 20%`) flagging. |
| **Module 8** | **Operation History & Undo Management** | Uses a custom LIFO stack to record and safely revert administrative actions (manual stock updates, pathway blocks, robot maintenance toggles) with consistency validation. |

---

## Data Structures & Algorithms

All core structures are manually implemented using raw pointers, custom destructors, and `NO_COPY` guards (`delete` copy constructors/assignment operators) to guarantee zero memory leaks:

* **Adjacency-List Graph (`graph.h` / `graph.cpp`)** — Singly linked list of `Location` vertices, each owning a singly linked list of undirected `Edge` records (`OPEN` or `BLOCKED`).
* **Breadth-First Search (BFS)** — Verifies reachability between warehouse zones while ignoring `BLOCKED` pathways.
* **Dijkstra's Shortest-Path Algorithm** — Computes minimum-distance routes across `OPEN` edges with deterministic tie-breaking (fewer location hops → lexicographical location ID).
* **AVL Tree (`product_tree.h` / `product_tree.cpp`)** — Height-balanced Binary Search Tree (`LL`, `RR`, `LR`, `RL` rotations) indexing `ProductNode` records by numeric-aware `ProductID` (`P200 < P1000`).
* **Multi-Level Linked Lists (`rack_list.h`, `order.h`, `robot_list.h`)** — Used for per-product rack holdings, per-rack order reservation ledgers, order item lists, and the polymorphic robot fleet.
* **FIFO Queues (`order_queue.h`, `charging.h`)** — Head/tail pointer queues supporting standard enqueue/dequeue, front-priority re-insertion (`enqueueFront`), and mid-queue removal.
* **LIFO Stack (`undo_stack.h` / `undo_stack.cpp`)** — Linked-list stack storing `OpRecord` snapshots for state rollback.

> **Strict Constraint Compliance:** Zero STL containers (`std::vector`, `std::list`, `std::map`, `std::set`, `std::stack`, `std::queue`, `std::priority_queue`, etc.) or smart pointers are used anywhere in the codebase.

---

## Project Architecture

```text
WarehouseX/
├── main.cpp                  # Entry point, file bootstrapper, and top-level menu loop
├── common.h                  # Shared enums, system constants, and NO_COPY macro
├── utils.h / utils.cpp       # Input validation, string trimming/splitting, ID format & numeric comparison
│
├── graph.h / graph.cpp       # Module 1: Warehouse graph, BFS, and Dijkstra routing
├── rack_registry.h / .cpp    # Maps storage racks (RK##) to RACK-type graph locations
├── menus_m1.h / .cpp         # Console menus for Layout (M1), Charging (M7), and Undo (M8)
│
├── product_tree.h / .cpp     # Module 2: AVL tree for products & nearest-rack stock allocation
├── rack_list.h / .cpp        # Per-product rack linked list & order reservation ledger
├── order.h / order.cpp       # Module 3: Order entity, item list, and status state machine
├── order_queue.h / .cpp      # FCFS pending order queue (front/rear linked list)
├── order_system.h / .cpp     # Master order list & queue coordinator
├── menus_m2.h / .cpp         # Console menus for Inventory (M2) and Orders (M3)
│
├── robot.h / robot.cpp       # Module 4: Polymorphic Robot, Picker, Carrier, HeavyDuty classes
├── robot_list.h / .cpp     # Fleet linked list, eligibility checks, and maintenance controls
├── picking_plan.h / .cpp     # Data models for PickingPlan, Trip, Stop, and Leg
├── plan_builder.h / .cpp     # Module 5: Nearest-reachable-rack heuristic & robot selector
├── plan_registry.h / .cpp    # Lifecycle owner for active picking plans
├── executor.h / .cpp         # Module 6: Trip validation, execution, and route recalculation
├── charging.h / .cpp         # Module 7: Charging stations & per-station FIFO waiting queues
├── undo_stack.h / .cpp       # Module 8: Reversible operation history stack
├── menus_m3.h / .cpp         # Console menus for Fleet (M4) and Planning/Execution (M5 & M6)
│
└── *.txt                     # External startup datasets (locations, pathways, racks, etc.)
```

---

## Domain Rules & Formulas

### Entity Identifier Formats
| Entity | Format | Example |
| :--- | :--- | :--- |
| Location (Graph Node) | `L` + digits | `L01`, `L12` |
| Storage Rack | `RK` + digits | `RK04` |
| Product | `P` + digits | `P01`, `P101` |
| Robot | `RB` + digits | `RB01` |
| Charging Station | `C` + digits | `C01` |
| Order | `O` + digits | `O101` |
| Customer | `CU` + digits | `CU11` |

### Robot Specifications & Battery Formula
| Robot Type | Capacity Limit | Base Drain Rate | Order Eligibility Rule |
| :--- | :--- | :--- | :--- |
| **Picker** | ≤ 15 kg | `0.20` % / unit | Cannot carry any item with unit weight > 5 kg |
| **Carrier** | 15–30 kg | `0.25` % / unit | No item weight restriction |
| **Heavy-Duty** | ≤ 60 kg | `0.35` % / unit | Only for orders > 15 kg total or containing an item > 10 kg |

* **Single-Leg Battery Consumption:**
  `Consumption = distance × rate × (1 + 0.5 × (carriedWeight / maxCapacity))`
* **Safety Reserve:** A plan can only start if `battery ≥ totalEstimatedConsumption + 10.0%`.
* **Charging Threshold:** Robots below `20.0%` battery are flagged `[NEEDS CHARGING]` and recharge to `100.0%` upon slot completion.

---

## Input Data Files

All initial state is loaded dynamically at startup in strict dependency order (no hardcoded records). Malformed lines, duplicate IDs, or rule violations in input files are caught and logged with descriptive diagnostics without crashing:

1. `locations.txt` — `LocationID,TYPE,Name` (`RACK`, `PACKING`, `CHARGING`)
2. `pathways.txt` — `ID1,ID2,distance,STATUS` (`OPEN`, `BLOCKED`)
3. `racks.txt` — `RackID,LocationID`
4. `chargers.txt` — `ChargerID,LocationID,slots`
5. `products.txt` — `ProductID,Name,unitWeightKg,reorderLevel`
6. `inventory.txt` — `ProductID,RackID,totalQuantity`
7. `robots.txt` — `RobotID,TYPE,battery,capacityKg,LocationID`
8. `orders.txt` — `OrderID,CustomerID,ProductID:qty;ProductID:qty`

---

## Getting Started (Build & Run)

### Option 1: Microsoft Visual Studio (Recommended)
1. Clone the repository:
   ```bash
   git clone [https://github.com/umaidluqman-tech/WarehouseX.git](https://github.com/umaidluqman-tech/WarehouseX.git)
   cd WarehouseX
   ```
2. Open Visual Studio and create/open an **Empty C++ Console Project** inside the repository folder.
3. Add all `.h` and `.cpp` files to the project (`Project -> Add Existing Item...`).
4. Ensure all `.txt` data files reside in the working directory (`$(ProjectDir)`).
5. Build and run using **Local Windows Debugger** (`Ctrl + F5`).

### Option 2: Command Line (`g++` / `clang++`)
```bash
g++ -std=c++17 -Wall -Wextra *.cpp -o WarehouseX
./WarehouseX
```

---

## Team & Contributions

**Course:** CL2001 – Data Structures | **Section:** BCS-3B | **Semester:** Fall 2026

| Member | Roll Number | Assigned Modules & Responsibilities |
| :--- | :--- | :--- |
| **Member 1** | `25F-0596` | System Architecture, `main.cpp`, Utilities, Module 1 (Graph, BFS, Dijkstra), Module 7 (Charging Stations & Queues), Module 8 (Undo Stack) |
| **Member 2** | `25F-0764` | Module 2 (AVL Product Tree, Rack Lists & Reservation Ledger), Module 3 (Order Linked List & FCFS Order Queue) |
| **Member 3** | `25F-0526` | Module 4 (Polymorphic Robot Fleet), Module 5 (Picking Plan Builder & Heuristic), Module 6 (Trip Execution & Route Recalculation) |
