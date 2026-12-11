# Hospital Queue System

A Data Structures project: a Windows desktop application that manages hospital waiting lines with a **priority queue built on a sorted singly linked list**.

## Team

| Student name | Student ID |
|---|---|
| Abrar Ibrahem Abdalrahman | 25030146 |
| Gana Saleh Elawady | 25030075 |
| Magda Hitham Mohamed | 25030395 |
| Habiba Kamal Ahmed | 25030220 |

## Features

- Priority order: **VIP → Elderly → Normal**; patients of the same type are served in arrival order (FIFO).
- Two independent departments: Emergency and OPD.
- Add a patient (sorted insert) and call the next patient (dequeue).
- The queue table is colour-coded by type, with a live "Waiting in ..." counter.
- Input validation for the arrival time; leave it empty to get an automatic time.

## Data structures

| Structure | Where | Purpose |
|---|---|---|
| Singly linked list | `struct Case` (node), `Department::head` | Stores the waiting patients |
| Priority queue | `class Department` | `add_patient` = enqueue (O(n)), `call_patient` = dequeue (O(1)) |
| Arrays | `TYPE_NAMES`, `TYPE_COLORS`, `TYPE_BG` | Fixed lookup tables, accessed by index in O(1) |

## How to run

### Visual Studio (recommended)
1. Create an empty C++ project.
2. Add `1_Source_Code/HospitalQueue.cpp` to the project.
3. **Project → Properties → Linker → System → SubSystem → Windows**.
4. Build and run with **Ctrl + F5**.

The needed libraries (`comctl32`, `msimg32`) are linked automatically by `#pragma comment` lines in the code.

### MinGW / Code::Blocks
```
g++ HospitalQueue.cpp -o HospitalQueue.exe -mwindows -lcomctl32 -lmsimg32
```

### Using the program
1. Choose the department and the patient type.
2. Type the arrival time, or leave it empty for an automatic time.
3. **Add Patient** (or press Enter) adds the patient in priority order.
4. **Call Next Patient** calls and removes the first patient.

## Folder contents

```
1_Source_Code/      HospitalQueue.cpp
2_Project_Report/   Project_Report.pdf, screenshots/
3_Presentation/     the presentation (PowerPoint)
README.md           this file
GitHub_Link.txt     link to the public repository
```
