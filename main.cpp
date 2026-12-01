/**
 * Workspace — Computer Engineering Project & Dependency Manager (C++17 Core)
 *
 * Implements all 12 required functionalities:
 *  1. Create, edit, delete, and display project records
 *  2. Register project members and assign roles
 *  3. Create and assign individual tasks
 *  4. Set task deadlines, priorities, and status
 *  5. Monitor project and individual task progress
 *  6. Manage task dependencies and project milestones
 *  7. Search projects and tasks using project ID, title, or assigned member
 *  8. Sort tasks according to priority, deadline, or completion status
 *  9. Display a project activity history
 * 10. Generate individual and group progress reports
 * 11. Represent task dependencies through a directed graph
 * 12. Implement topological sorting (Kahn's algorithm + DFS cycle detection)
 *
 * Build: g++ -std=c++17 -O2 -Wall -Wextra main.cpp -o workspace
 * Run:   ./workspace
 */

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace std;

enum class TaskPriority { Low = 1, Medium = 2, High = 3 };
enum class TaskStatus { Todo = 0, InProgress = 1, InReview = 2, Done = 3 };
enum class ProjectCategory { Academic, Research, Prototype };
enum class ProjectStatus { Planning, Active, Verification, Completed };

string priorityToString(TaskPriority p) {
    switch (p) {
        case TaskPriority::High: return "High";
        case TaskPriority::Medium: return "Medium";
        case TaskPriority::Low: return "Low";
    }
    return "Medium";
}

string statusToString(TaskStatus s) {
    switch (s) {
        case TaskStatus::Todo: return "To Do";
        case TaskStatus::InProgress: return "In Progress";
        case TaskStatus::InReview: return "In Review";
        case TaskStatus::Done: return "Done";
    }
    return "To Do";
}

string categoryToString(ProjectCategory c) {
    switch (c) {
        case ProjectCategory::Academic: return "Academic Project";
        case ProjectCategory::Research: return "Research Activity";
        case ProjectCategory::Prototype: return "Prototype Development";
    }
    return "Prototype Development";
}

string projectStatusToString(ProjectStatus s) {
    switch (s) {
        case ProjectStatus::Planning: return "Planning";
        case ProjectStatus::Active: return "Active";
        case ProjectStatus::Verification: return "Verification";
        case ProjectStatus::Completed: return "Completed";
    }
    return "Active";
}

string toLowerCopy(const string& input) {
    string out = input;
    transform(out.begin(), out.end(), out.begin(),
              [](unsigned char ch) { return static_cast<char>(tolower(ch)); });
    return out;
}

string currentTimestampStr() {
    time_t now = time(nullptr);
    tm localTm{};
#if defined(_WIN32)
    localtime_s(&localTm, &now);
#else
    localtime_r(&now, &localTm);
#endif
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &localTm);
    return string(buf);
}

struct Member {
    string id;
    string name;
    string studentId;
    string email;
    string role;
    string specialization;
    int weeklyCapacityHours = 20;
};

struct Project {
    string id;
    string title;
    ProjectCategory category = ProjectCategory::Prototype;
    string courseCode;
    string advisor;
    string description;
    ProjectStatus status = ProjectStatus::Active;
    string startDate;
    string targetDate;
    vector<string> memberIds;
};

struct Milestone {
    string id;
    string projectId;
    string title;
    string dueDate;
    string deliverable;
    bool completed = false;
};

struct Task {
    string id;
    string projectId;
    string title;
    string description;
    string subsystem;
    string assigneeId;
    string deadline; // YYYY-MM-DD
    TaskPriority priority = TaskPriority::Medium;
    TaskStatus status = TaskStatus::Todo;
    int progress = 0; // 0..100
    int estimatedHours = 8;
    vector<string> prerequisiteIds;
    string milestoneId;
};

struct ActivityEntry {
    string id;
    string timestamp;
    string actorName;
    string category;
    string projectId;
    string action;
    string targetId;
};

struct TopologicalResult {
    bool isValidDag = true;
    vector<Task> orderedTasks;
    vector<vector<Task>> waves;
    vector<string> cyclePath;
    vector<string> criticalPathIds;
    int criticalPathHours = 0;
};

class WorkspaceSystem {
private:
    vector<Member> members_;
    vector<Project> projects_;
    vector<Milestone> milestones_;
    vector<Task> tasks_;
    vector<ActivityEntry> activities_;
    string activeUserName_ = "Alex Johnson";
    const string todayDate_ = "2026-11-16";

    void logActivity(const string& category,
                     const string& action,
                     const string& targetId,
                     const string& projectId = "") {
        ActivityEntry entry;
        entry.id = "ACT-" + to_string(activities_.size() + 1);
        entry.timestamp = currentTimestampStr();
        entry.actorName = activeUserName_;
        entry.category = category;
        entry.projectId = projectId;
        entry.action = action;
        entry.targetId = targetId;
        activities_.insert(activities_.begin(), entry);
    }

    int findProjectIndex(const string& projectId) const {
        for (size_t i = 0; i < projects_.size(); ++i) {
            if (projects_[i].id == projectId) return static_cast<int>(i);
        }
        return -1;
    }

    int findMemberIndex(const string& memberId) const {
        for (size_t i = 0; i < members_.size(); ++i) {
            if (members_[i].id == memberId) return static_cast<int>(i);
        }
        return -1;
    }

    int findTaskIndex(const string& taskId) const {
        for (size_t i = 0; i < tasks_.size(); ++i) {
            if (tasks_[i].id == taskId) return static_cast<int>(i);
        }
        return -1;
    }

    string memberNameById(const string& memberId) const {
        int idx = findMemberIndex(memberId);
        return idx >= 0 ? members_[idx].name : "Unassigned";
    }

    bool isTaskBlocked(const Task& t) const {
        if (t.status == TaskStatus::Done) return false;
        for (const string& preId : t.prerequisiteIds) {
            int idx = findTaskIndex(preId);
            if (idx >= 0 && tasks_[idx].status != TaskStatus::Done) {
                return true;
            }
        }
        return false;
    }

    // DFS check: does adding prerequisiteId -> dependentId create a cycle?
    bool wouldCreateCycle(const vector<Task>& scopedTasks,
                          const string& prerequisiteId,
                          const string& dependentId,
                          vector<string>& cycleOut) const {
        if (prerequisiteId == dependentId) {
            cycleOut = {prerequisiteId, dependentId};
            return true;
        }

        unordered_map<string, vector<string>> downstream;
        for (const auto& t : scopedTasks) {
            downstream[t.id] = {};
        }
        for (const auto& t : scopedTasks) {
            for (const auto& pre : t.prerequisiteIds) {
                if (downstream.count(pre)) {
                    downstream[pre].push_back(t.id);
                }
            }
        }

        unordered_set<string> visited;
        unordered_map<string, string> parent;
        vector<string> stack = {dependentId};

        while (!stack.empty()) {
            string curr = stack.back();
            stack.pop_back();
            if (curr == prerequisiteId) {
                cycleOut.clear();
                cycleOut.push_back(prerequisiteId);
                string cur = curr;
                vector<string> rev;
                while (cur != dependentId) {
                    rev.push_back(cur);
                    cur = parent[cur];
                }
                rev.push_back(dependentId);
                reverse(rev.begin(), rev.end());
                for (const auto& id : rev) cycleOut.push_back(id);
                return true;
            }
            if (visited.count(curr)) continue;
            visited.insert(curr);
            for (const auto& nxt : downstream[curr]) {
                if (!visited.count(nxt)) {
                    parent[nxt] = curr;
                    stack.push_back(nxt);
                }
            }
        }
        return false;
    }

public:
    WorkspaceSystem() {
        seedInitialData();
    }

    void seedInitialData() {
        members_ = {
            {"M-01", "Alex Johnson", "2023-10482", "a.johnson@cpe.edu",
             "Hardware & PCB Lead", "KiCad, Power Electronics, STM32", 24},
            {"M-02", "Sarah Miller", "2023-10519", "s.miller@cpe.edu",
             "Firmware Engineer", "FreeRTOS, C/C++, SPI/I2C Drivers", 22},
            {"M-03", "Mike Chen", "2023-10640", "m.chen@cpe.edu",
             "FPGA / RTL Designer", "SystemVerilog, Vivado, RISC-V", 24},
            {"M-04", "Emma Davis", "2023-10711", "e.davis@cpe.edu",
             "Robotics & ROS2 Dev", "ROS2 Humble, SLAM, Sensor Fusion", 20},
            {"M-05", "Liam Patel", "2023-10804", "l.patel@cpe.edu",
             "ML / DSP Researcher", "TinyML, CMSIS-NN, Signal Processing", 20},
            {"M-06", "Chloe Brooks", "2023-10912", "c.brooks@cpe.edu",
             "Verification & QA Lead", "Hardware-in-Loop, Pytest, Logic Analyzer", 18}
        };

        projects_ = {
            {"CPE-401", "Autonomous Rover LiDAR & ROS2 Navigation",
             ProjectCategory::Prototype, "CPE 491 Capstone Design",
             "Dr. Elena Rostova",
             "Four-wheel differential drive rover combining STM32 motor controller PCB with ROS2 Nav2 SLAM.",
             ProjectStatus::Active, "2026-09-08", "2026-12-12",
             {"M-01", "M-02", "M-04", "M-06"}},
            {"CPE-418", "RISC-V 5-Stage Pipelined Core on FPGA",
             ProjectCategory::Academic, "CPE 418 Computer Architecture",
             "Prof. Marcus Vance",
             "RV32I 5-stage pipelined processor with forwarding and hazard detection on Artix-7 FPGA.",
             ProjectStatus::Verification, "2026-09-15", "2026-12-04",
             {"M-03", "M-02", "M-06"}},
            {"CPE-490", "Edge AI Acoustic Anomaly Detector",
             ProjectCategory::Research, "CPE 490 Embedded Research Lab",
             "Dr. Priya Nair",
             "Low-power Cortex-M33 acoustic fault classifier using quantized DSCNN models.",
             ProjectStatus::Active, "2026-10-01", "2026-12-18",
             {"M-01", "M-05", "M-06"}}
        };

        milestones_ = {
            {"MS-01", "CPE-401", "Motor Controller PCB Fabrication Freeze",
             "2026-11-12", "Gerber & BOM package submitted to fab house", true},
            {"MS-02", "CPE-401", "Closed-Loop Bench Integration",
             "2026-11-22", "ROS2 cmd_vel drives wheels with encoder feedback", false},
            {"MS-03", "CPE-418", "RV32I Hazard Unit Simulation Sign-Off",
             "2026-11-18", "100% pass on riscv-tests ISA suite in Verilator", false},
            {"MS-04", "CPE-418", "Artix-7 Timing Closure & Bitstream Demo",
             "2026-12-02", "50 MHz timing closure with zero WNS violations", false},
            {"MS-05", "CPE-490", "INT8 Quantized Model Benchmark",
             "2026-11-25", "Inference latency under 18ms on nRF5340 target", false}
        };

        tasks_ = {
            {"T-101", "CPE-401", "Power & H-Bridge Schematic Capture",
             "Finalize 24V-to-5V buck regulator and dual BTN8982 motor driver schematic.",
             "PCB Design", "M-01", "2026-11-10", TaskPriority::High, TaskStatus::Done, 100, 8, {}, "MS-01"},
            {"T-102", "CPE-401", "4-Layer PCB Layout & DRC Sign-Off",
             "Route high-current motor traces and pass manufacturing DRC.",
             "PCB Design", "M-01", "2026-11-14", TaskPriority::High, TaskStatus::Done, 100, 10, {"T-101"}, "MS-01"},
            {"T-103", "CPE-401", "STM32 Quadrature Encoder & PID Firmware",
             "Implement 1kHz timer-interrupt PID velocity loop over CAN-FD.",
             "Firmware", "M-02", "2026-11-18", TaskPriority::High, TaskStatus::InProgress, 68, 12, {"T-102"}, "MS-02"},
            {"T-104", "CPE-401", "LiDAR RPLIDAR A2 ROS2 Driver & TF Tree",
             "Configure URDF transforms and verify 10Hz scan topics.",
             "ROS2 / SLAM", "M-04", "2026-11-17", TaskPriority::Medium, TaskStatus::InReview, 90, 8, {"T-101"}, "MS-02"},
            {"T-105", "CPE-401", "Nav2 Costmap & Dynamic Obstacle Avoidance",
             "Integrate wheel odometry with SLAM Toolbox and DWB local planner.",
             "ROS2 / SLAM", "M-04", "2026-11-22", TaskPriority::High, TaskStatus::Todo, 15, 14, {"T-103", "T-104"}, "MS-02"},
            {"T-106", "CPE-401", "Hardware-in-Loop Corridor Navigation Validation",
             "Execute 20 autonomous waypoint trials and log drift/latency.",
             "QA & HIL", "M-06", "2026-11-28", TaskPriority::Medium, TaskStatus::Todo, 0, 9, {"T-105"}, "MS-02"},

            {"T-201", "CPE-418", "IF/ID Pipeline Registers & ALU Datapath",
             "Author parameterized SystemVerilog modules for IF/ID/EX stages.",
             "FPGA / RTL", "M-03", "2026-11-08", TaskPriority::High, TaskStatus::Done, 100, 10, {}, "MS-03"},
            {"T-202", "CPE-418", "Data Forwarding & Load-Use Hazard Unit",
             "Resolve RAW hazards via EX/MEM and MEM/WB bypass multiplexers.",
             "FPGA / RTL", "M-03", "2026-11-15", TaskPriority::High, TaskStatus::InReview, 92, 11, {"T-201"}, "MS-03"},
            {"T-203", "CPE-418", "Verilator Testbench & riscv-tests ISA Suite",
             "Automate regression runs against all 42 RV32I assembly tests.",
             "Verification", "M-06", "2026-11-18", TaskPriority::High, TaskStatus::InProgress, 55, 8, {"T-202"}, "MS-03"},
            {"T-204", "CPE-418", "UART Bootloader & C Firmware Loader",
             "Build 115200-baud UART memory-mapped peripheral and C startup code.",
             "Firmware", "M-02", "2026-11-24", TaskPriority::Medium, TaskStatus::Todo, 20, 7, {"T-201"}, "MS-04"},
            {"T-205", "CPE-418", "Vivado Synthesis & 50MHz Timing Closure",
             "Add XDC clock constraints for Nexys A7-100T and eliminate negative slack.",
             "FPGA / RTL", "M-03", "2026-12-01", TaskPriority::Low, TaskStatus::Todo, 0, 9, {"T-203", "T-204"}, "MS-04"},

            {"T-301", "CPE-490", "Bearing Acoustic Dataset Curation & Mel-Spectrograms",
             "Normalize 16kHz fan recordings into 40-bin MFCC frames.",
             "TinyML / DSP", "M-05", "2026-11-09", TaskPriority::Medium, TaskStatus::Done, 100, 8, {}, "MS-05"},
            {"T-302", "CPE-490", "Depthwise Separable CNN Training & INT8 Quantization",
             "Train TFLite Micro model under 48KB RAM footprint.",
             "TinyML / DSP", "M-05", "2026-11-16", TaskPriority::High, TaskStatus::InProgress, 75, 12, {"T-301"}, "MS-05"},
            {"T-303", "CPE-490", "I2S MEMS Microphone DMA Breakout Board",
             "Validate zero-copy DMA ring buffer capture on logic analyzer.",
             "Hardware", "M-01", "2026-11-15", TaskPriority::Low, TaskStatus::Done, 100, 6, {}, "MS-05"},
            {"T-304", "CPE-490", "CMSIS-NN On-Device Latency & Power Profiling",
             "Measure mW power draw and latency using Nordic Power Profiler Kit II.",
             "TinyML / DSP", "M-05", "2026-11-25", TaskPriority::Medium, TaskStatus::Todo, 10, 9, {"T-302", "T-303"}, "MS-05"},
            {"T-305", "CPE-490", "IEEE Conference Paper Results & Figures",
             "Compile confusion matrices and energy-per-inference tables.",
             "Research", "M-06", "2026-12-08", TaskPriority::Low, TaskStatus::Todo, 0, 10, {"T-304"}, ""}
        };

        activities_ = {
            {"ACT-1", "2026-11-16 09:15:00", "Emma Davis", "task", "CPE-401",
             "moved \"LiDAR RPLIDAR A2 ROS2 Driver\" to In Review", "T-104"},
            {"ACT-2", "2026-11-16 08:45:00", "Sarah Miller", "task", "CPE-401",
             "updated progress to 68% on \"STM32 Quadrature Encoder & PID\"", "T-103"},
            {"ACT-3", "2026-11-15 19:20:00", "Chloe Brooks", "dependency", "CPE-418",
             "verified prerequisite link T-202 -> T-203", "T-203"},
            {"ACT-4", "2026-11-14 15:10:00", "Alex Johnson", "milestone", "CPE-401",
             "reached milestone \"Motor Controller PCB Fabrication Freeze\"", "MS-01"}
        };
    }

    // 1. Create, edit, delete, and display project records
    void displayProjects() const {
        cout << "\n=== PROJECT RECORDS (" << projects_.size() << ") ===\n";
        for (const auto& p : projects_) {
            int total = 0, done = 0, progressSum = 0;
            for (const auto& t : tasks_) {
                if (t.projectId == p.id) {
                    ++total;
                    progressSum += t.progress;
                    if (t.status == TaskStatus::Done) ++done;
                }
            }
            int avg = total > 0 ? progressSum / total : 0;
            cout << "[" << p.id << "] " << p.title << "\n"
                 << "  Category: " << categoryToString(p.category)
                 << " | Status: " << projectStatusToString(p.status)
                 << " | Course: " << p.courseCode
                 << " | Advisor: " << p.advisor << "\n"
                 << "  Timeline: " << p.startDate << " -> " << p.targetDate
                 << " | Tasks: " << done << "/" << total << " (" << avg << "% avg)\n"
                 << "  Members: ";
            for (size_t i = 0; i < p.memberIds.size(); ++i) {
                cout << memberNameById(p.memberIds[i])
                     << (i + 1 < p.memberIds.size() ? ", " : "");
            }
            cout << "\n  Description: " << p.description << "\n\n";
        }
    }

    bool createProject(const Project& p) {
        if (findProjectIndex(p.id) >= 0) return false;
        projects_.push_back(p);
        logActivity("project", "created project \"" + p.title + "\"", p.id, p.id);
        return true;
    }

    bool editProject(const string& projectId, const string& newTitle,
                     const string& newDesc, ProjectStatus newStatus) {
        int idx = findProjectIndex(projectId);
        if (idx < 0) return false;
        if (!newTitle.empty()) projects_[idx].title = newTitle;
        if (!newDesc.empty()) projects_[idx].description = newDesc;
        projects_[idx].status = newStatus;
        logActivity("project", "updated project \"" + projects_[idx].title + "\"",
                    projectId, projectId);
        return true;
    }

    bool deleteProject(const string& projectId) {
        int idx = findProjectIndex(projectId);
        if (idx < 0) return false;
        string title = projects_[idx].title;
        projects_.erase(projects_.begin() + idx);
        tasks_.erase(remove_if(tasks_.begin(), tasks_.end(),
                               [&](const Task& t) { return t.projectId == projectId; }),
                     tasks_.end());
        milestones_.erase(remove_if(milestones_.begin(), milestones_.end(),
                                    [&](const Milestone& m) { return m.projectId == projectId; }),
                          milestones_.end());
        logActivity("project", "deleted project \"" + title + "\"", projectId);
        return true;
    }

    // 2. Register project members and assign roles
    void displayMembers() const {
        cout << "\n=== REGISTERED TEAM MEMBERS (" << members_.size() << ") ===\n";
        for (const auto& m : members_) {
            int assigned = 0, completed = 0, activeHours = 0;
            for (const auto& t : tasks_) {
                if (t.assigneeId == m.id) {
                    ++assigned;
                    if (t.status == TaskStatus::Done) ++completed;
                    else activeHours += t.estimatedHours;
                }
            }
            cout << "[" << m.id << "] " << m.name << " (" << m.studentId << ")\n"
                 << "  Role: " << m.role << " | Spec: " << m.specialization << "\n"
                 << "  Workload: " << activeHours << "h / " << m.weeklyCapacityHours
                 << "h wk | Tasks: " << completed << "/" << assigned << " done\n";
        }
    }

    bool registerMember(const Member& m) {
        if (findMemberIndex(m.id) >= 0) return false;
        members_.push_back(m);
        logActivity("member", "registered member " + m.name + " as " + m.role, m.id);
        return true;
    }

    bool updateMemberRole(const string& memberId, const string& newRole) {
        int idx = findMemberIndex(memberId);
        if (idx < 0) return false;
        members_[idx].role = newRole;
        logActivity("member", "assigned role \"" + newRole + "\" to " + members_[idx].name, memberId);
        return true;
    }

    // 3 & 4. Create/assign tasks & set deadlines, priorities, status
    bool createTask(const Task& t) {
        if (findTaskIndex(t.id) >= 0 || findProjectIndex(t.projectId) < 0) return false;
        tasks_.push_back(t);
        logActivity("task", "created & assigned \"" + t.title + "\" to " + memberNameById(t.assigneeId),
                    t.id, t.projectId);
        return true;
    }

    bool updateTaskStatusAndPriority(const string& taskId,
                                     TaskStatus status,
                                     TaskPriority priority,
                                     const string& deadline,
                                     int progress) {
        int idx = findTaskIndex(taskId);
        if (idx < 0) return false;
        tasks_[idx].status = status;
        tasks_[idx].priority = priority;
        if (!deadline.empty()) tasks_[idx].deadline = deadline;
        tasks_[idx].progress = (status == TaskStatus::Done)
                                   ? 100
                                   : max(0, min(100, progress));
        logActivity("task",
                    "updated " + taskId + " (" + statusToString(status) + ", " +
                        priorityToString(priority) + ", " + to_string(tasks_[idx].progress) + "%)",
                    taskId, tasks_[idx].projectId);
        return true;
    }

    // 5. Monitor project and individual task progress
    void monitorProgress() const {
        int total = static_cast<int>(tasks_.size());
        int todo = 0, inProg = 0, inRev = 0, done = 0, sumProg = 0;
        for (const auto& t : tasks_) {
            sumProg += t.progress;
            switch (t.status) {
                case TaskStatus::Todo: ++todo; break;
                case TaskStatus::InProgress: ++inProg; break;
                case TaskStatus::InReview: ++inRev; break;
                case TaskStatus::Done: ++done; break;
            }
        }
        int avg = total > 0 ? sumProg / total : 0;
        cout << "\n=== PROGRESS MONITOR ===\n"
             << "Total Tasks: " << total
             << " | To Do: " << todo
             << " | In Progress: " << inProg
             << " | In Review: " << inRev
             << " | Done: " << done
             << " | Average Progress: " << avg << "%\n";

        for (const auto& t : tasks_) {
            cout << "  " << left << setw(7) << t.id
                 << setw(9) << t.projectId
                 << setw(13) << statusToString(t.status)
                 << setw(8) << priorityToString(t.priority)
                 << setw(6) << (to_string(t.progress) + "%")
                 << setw(12) << t.deadline
                 << setw(15) << memberNameById(t.assigneeId)
                 << t.title << (isTaskBlocked(t) ? " [BLOCKED]" : "") << "\n";
        }
    }

    // 6. Manage task dependencies & milestones
    bool addDependency(const string& prerequisiteId, const string& dependentId,
                       bool forceForCycleTest = false) {
        int preIdx = findTaskIndex(prerequisiteId);
        int depIdx = findTaskIndex(dependentId);
        if (preIdx < 0 || depIdx < 0) return false;

        auto& prereqs = tasks_[depIdx].prerequisiteIds;
        if (find(prereqs.begin(), prereqs.end(), prerequisiteId) != prereqs.end()) {
            return true;
        }

        vector<Task> scoped;
        for (const auto& t : tasks_) {
            if (t.projectId == tasks_[depIdx].projectId) scoped.push_back(t);
        }

        vector<string> cyclePath;
        if (wouldCreateCycle(scoped, prerequisiteId, dependentId, cyclePath) &&
            !forceForCycleTest) {
            cout << "Cycle blocked! Adding " << prerequisiteId << " -> " << dependentId
                 << " creates a cycle: ";
            for (size_t i = 0; i < cyclePath.size(); ++i) {
                cout << cyclePath[i] << (i + 1 < cyclePath.size() ? " -> " : "\n");
            }
            return false;
        }

        prereqs.push_back(prerequisiteId);
        logActivity("dependency",
                    "linked dependency " + prerequisiteId + " -> " + dependentId,
                    dependentId, tasks_[depIdx].projectId);
        return true;
    }

    bool removeDependency(const string& prerequisiteId, const string& dependentId) {
        int depIdx = findTaskIndex(dependentId);
        if (depIdx < 0) return false;
        auto& prereqs = tasks_[depIdx].prerequisiteIds;
        auto it = remove(prereqs.begin(), prereqs.end(), prerequisiteId);
        if (it == prereqs.end()) return false;
        prereqs.erase(it, prereqs.end());
        logActivity("dependency",
                    "removed dependency " + prerequisiteId + " -> " + dependentId,
                    dependentId, tasks_[depIdx].projectId);
        return true;
    }

    void addMilestone(const Milestone& ms) {
        milestones_.push_back(ms);
        logActivity("milestone", "added milestone \"" + ms.title + "\"", ms.id, ms.projectId);
    }

    bool toggleMilestone(const string& milestoneId) {
        for (auto& ms : milestones_) {
            if (ms.id == milestoneId) {
                ms.completed = !ms.completed;
                logActivity("milestone",
                            string(ms.completed ? "completed" : "reopened") +
                                " milestone \"" + ms.title + "\"",
                            ms.id, ms.projectId);
                return true;
            }
        }
        return false;
    }

    void displayMilestones() const {
        cout << "\n=== PROJECT MILESTONES (" << milestones_.size() << ") ===\n";
        for (const auto& ms : milestones_) {
            cout << "[" << ms.id << "] " << ms.projectId << " | "
                 << (ms.completed ? "[DONE] " : "[OPEN] ")
                 << ms.title << " (Due: " << ms.dueDate << ")\n"
                 << "  Deliverable: " << ms.deliverable << "\n";
        }
    }

    // 7. Search projects and tasks using project ID, title, or assigned member
    void searchRecords(const string& query) const {
        string q = toLowerCopy(query);
        cout << "\n=== SEARCH RESULTS FOR \"" << query << "\" ===\n";
        cout << "-- Matching Projects --\n";
        int projHits = 0;
        for (const auto& p : projects_) {
            string memberNames;
            for (const auto& mId : p.memberIds) {
                memberNames += memberNameById(mId) + " ";
            }
            if (toLowerCopy(p.id).find(q) != string::npos ||
                toLowerCopy(p.title).find(q) != string::npos ||
                toLowerCopy(memberNames).find(q) != string::npos) {
                cout << "  [" << p.id << "] " << p.title << " (" << projectStatusToString(p.status) << ")\n";
                ++projHits;
            }
        }
        if (projHits == 0) cout << "  No matching projects.\n";

        cout << "-- Matching Tasks --\n";
        int taskHits = 0;
        for (const auto& t : tasks_) {
            string assignee = memberNameById(t.assigneeId);
            if (toLowerCopy(t.id).find(q) != string::npos ||
                toLowerCopy(t.projectId).find(q) != string::npos ||
                toLowerCopy(t.title).find(q) != string::npos ||
                toLowerCopy(assignee).find(q) != string::npos) {
                cout << "  [" << t.id << " / " << t.projectId << "] " << t.title
                     << " | Assignee: " << assignee
                     << " | " << statusToString(t.status) << "\n";
                ++taskHits;
            }
        }
        if (taskHits == 0) cout << "  No matching tasks.\n";
    }

    // 8. Sort tasks according to priority, deadline, or completion status
    void displaySortedTasks(const string& sortBy, bool ascending = false) const {
        vector<Task> sorted = tasks_;
        sort(sorted.begin(), sorted.end(), [&](const Task& a, const Task& b) {
            int cmp = 0;
            if (sortBy == "priority") {
                cmp = static_cast<int>(a.priority) - static_cast<int>(b.priority);
            } else if (sortBy == "deadline") {
                cmp = a.deadline.compare(b.deadline);
            } else {
                cmp = static_cast<int>(a.status) - static_cast<int>(b.status);
                if (cmp == 0) cmp = a.progress - b.progress;
            }
            if (cmp == 0) cmp = a.id.compare(b.id);
            return ascending ? (cmp < 0) : (cmp > 0);
        });

        cout << "\n=== TASKS SORTED BY " << sortBy
             << (ascending ? " (ASC)" : " (DESC)") << " ===\n";
        for (const auto& t : sorted) {
            cout << "  " << left << setw(7) << t.id
                 << setw(9) << t.projectId
                 << setw(8) << priorityToString(t.priority)
                 << setw(12) << t.deadline
                 << setw(13) << statusToString(t.status)
                 << setw(6) << (to_string(t.progress) + "%")
                 << t.title << "\n";
        }
    }

    // 9. Display project activity history
    void displayActivityHistory() const {
        cout << "\n=== PROJECT ACTIVITY HISTORY ===\n";
        for (const auto& act : activities_) {
            cout << "[" << act.timestamp << "] "
                 << act.actorName << " " << act.action
                 << " (" << act.targetId
                 << (act.projectId.empty() ? "" : ", " + act.projectId) << ")\n";
        }
    }

    // 11. Represent task dependencies through a directed graph (Adjacency List)
    void displayDirectedGraph(const string& projectIdFilter = "all") const {
        cout << "\n=== DIRECTED DEPENDENCY GRAPH (" << projectIdFilter << ") ===\n";
        unordered_map<string, vector<string>> adj;
        vector<Task> scoped;
        for (const auto& t : tasks_) {
            if (projectIdFilter == "all" || t.projectId == projectIdFilter) {
                scoped.push_back(t);
                adj[t.id] = {};
            }
        }
        for (const auto& t : scoped) {
            for (const auto& preId : t.prerequisiteIds) {
                if (adj.count(preId)) {
                    adj[preId].push_back(t.id);
                }
            }
        }

        for (const auto& t : scoped) {
            cout << "  (" << t.id << ") " << t.title << " [" << statusToString(t.status) << "]\n"
                 << "     ---> ";
            const auto& outs = adj[t.id];
            if (outs.empty()) {
                cout << "(terminal node)\n";
            } else {
                for (size_t i = 0; i < outs.size(); ++i) {
                    cout << outs[i] << (i + 1 < outs.size() ? ", " : "\n");
                }
            }
        }
    }

    // 12. Implement topological sorting (Kahn's Algorithm + Critical Path + Cycle Detection)
    TopologicalResult computeTopologicalSort(const string& projectIdFilter = "all") const {
        TopologicalResult result;
        vector<Task> scoped;
        unordered_map<string, Task> taskMap;
        unordered_map<string, int> indegree;
        unordered_map<string, vector<string>> dependents;

        for (const auto& t : tasks_) {
            if (projectIdFilter == "all" || t.projectId == projectIdFilter) {
                scoped.push_back(t);
                taskMap[t.id] = t;
                indegree[t.id] = 0;
                dependents[t.id] = {};
            }
        }

        for (const auto& t : scoped) {
            unordered_set<string> seen;
            for (const auto& pre : t.prerequisiteIds) {
                if (taskMap.count(pre) && !seen.count(pre)) {
                    seen.insert(pre);
                    indegree[t.id]++;
                    dependents[pre].push_back(t.id);
                }
            }
        }

        auto cmpReady = [](const Task& a, const Task& b) {
            if (a.priority != b.priority) {
                return static_cast<int>(a.priority) > static_cast<int>(b.priority);
            }
            if (a.deadline != b.deadline) return a.deadline < b.deadline;
            return a.id < b.id;
        };

        vector<Task> currentWave;
        for (const auto& t : scoped) {
            if (indegree[t.id] == 0) currentWave.push_back(t);
        }
        sort(currentWave.begin(), currentWave.end(), cmpReady);

        unordered_set<string> visited;
        while (!currentWave.empty()) {
            result.waves.push_back(currentWave);
            vector<Task> nextWave;
            for (const auto& u : currentWave) {
                result.orderedTasks.push_back(u);
                visited.insert(u.id);
                for (const auto& vId : dependents[u.id]) {
                    indegree[vId]--;
                    if (indegree[vId] == 0) {
                        nextWave.push_back(taskMap[vId]);
                    }
                }
            }
            sort(nextWave.begin(), nextWave.end(), cmpReady);
            currentWave = move(nextWave);
        }

        result.isValidDag = (result.orderedTasks.size() == scoped.size());
        if (!result.isValidDag) {
            for (const auto& t : scoped) {
                if (!visited.count(t.id)) result.cyclePath.push_back(t.id);
            }
            return result;
        }

        // Longest (Critical) Path calculation over topological order
        unordered_map<string, int> distHours;
        unordered_map<string, string> prevNode;
        for (const auto& t : result.orderedTasks) {
            distHours[t.id] = max(1, t.estimatedHours);
            prevNode[t.id] = "";
        }
        for (const auto& u : result.orderedTasks) {
            for (const auto& vId : dependents[u.id]) {
                int candidate = distHours[u.id] + max(1, taskMap[vId].estimatedHours);
                if (candidate > distHours[vId]) {
                    distHours[vId] = candidate;
                    prevNode[vId] = u.id;
                }
            }
        }
        string maxEnd;
        for (const auto& t : result.orderedTasks) {
            if (distHours[t.id] > result.criticalPathHours) {
                result.criticalPathHours = distHours[t.id];
                maxEnd = t.id;
            }
        }
        for (string cur = maxEnd; !cur.empty(); cur = prevNode[cur]) {
            result.criticalPathIds.push_back(cur);
        }
        reverse(result.criticalPathIds.begin(), result.criticalPathIds.end());
        return result;
    }

    void printTopologicalSort(const string& projectIdFilter = "all") {
        TopologicalResult res = computeTopologicalSort(projectIdFilter);
        logActivity("analysis",
                    res.isValidDag
                        ? "ran topological sort on " + projectIdFilter + " (" +
                              to_string(res.orderedTasks.size()) + " tasks)"
                        : "detected cycle during topological sort on " + projectIdFilter,
                    projectIdFilter,
                    projectIdFilter == "all" ? "" : projectIdFilter);

        cout << "\n=== TOPOLOGICAL SORT (" << projectIdFilter << ") ===\n";
        if (!res.isValidDag) {
            cout << "ERROR: Cyclic dependency detected! Nodes locked in cycle: ";
            for (size_t i = 0; i < res.cyclePath.size(); ++i) {
                cout << res.cyclePath[i] << (i + 1 < res.cyclePath.size() ? ", " : "\n");
            }
            return;
        }

        cout << "Valid Linear Execution Order:\n  ";
        for (size_t i = 0; i < res.orderedTasks.size(); ++i) {
            cout << "#" << (i + 1) << " " << res.orderedTasks[i].id
                 << (i + 1 < res.orderedTasks.size() ? " -> " : "\n");
        }

        cout << "\nParallel Execution Waves:\n";
        for (size_t w = 0; w < res.waves.size(); ++w) {
            cout << "  Wave " << (w + 1) << ": ";
            for (size_t j = 0; j < res.waves[w].size(); ++j) {
                cout << res.waves[w][j].id << " (" << res.waves[w][j].title << ")"
                     << (j + 1 < res.waves[w].size() ? " | " : "\n");
            }
        }

        cout << "Critical Path (" << res.criticalPathHours << "h): ";
        for (size_t i = 0; i < res.criticalPathIds.size(); ++i) {
            cout << res.criticalPathIds[i]
                 << (i + 1 < res.criticalPathIds.size() ? " -> " : "\n");
        }
    }

    // 10. Generate individual and group progress reports
    void generateIndividualReport(const string& memberId) const {
        int mIdx = findMemberIndex(memberId);
        if (mIdx < 0) {
            cout << "Member not found.\n";
            return;
        }
        const Member& m = members_[mIdx];
        int total = 0, done = 0, overdue = 0, blocked = 0, sumProg = 0;
        int totalHours = 0, doneHours = 0;
        vector<Task> assigned;
        for (const auto& t : tasks_) {
            if (t.assigneeId == m.id) {
                assigned.push_back(t);
                ++total;
                sumProg += t.progress;
                totalHours += t.estimatedHours;
                if (t.status == TaskStatus::Done) {
                    ++done;
                    doneHours += t.estimatedHours;
                } else if (t.deadline < todayDate_) {
                    ++overdue;
                }
                if (isTaskBlocked(t)) ++blocked;
            }
        }
        int rate = total > 0 ? (done * 100) / total : 0;
        int avg = total > 0 ? sumProg / total : 0;

        cout << "\n=== INDIVIDUAL PROGRESS REPORT: " << m.name << " ===\n"
             << "Student ID: " << m.studentId << " | Role: " << m.role << "\n"
             << "Completion Rate: " << rate << "% (" << done << "/" << total << " tasks)\n"
             << "Average Progress: " << avg << "% | Hours: " << doneHours << "h / " << totalHours << "h\n"
             << "Overdue: " << overdue << " | Blocked: " << blocked << "\n";
        for (const auto& t : assigned) {
            cout << "  - " << t.id << " [" << t.projectId << "] " << t.title
                 << " | " << statusToString(t.status) << " (" << t.progress << "%) | Due " << t.deadline << "\n";
        }
    }

    void generateGroupReport() const {
        cout << "\n=== GROUP PROJECT PROGRESS REPORT (" << todayDate_ << ") ===\n";
        for (const auto& p : projects_) {
            int total = 0, done = 0, overdue = 0, blocked = 0, sumProg = 0;
            for (const auto& t : tasks_) {
                if (t.projectId == p.id) {
                    ++total;
                    sumProg += t.progress;
                    if (t.status == TaskStatus::Done) ++done;
                    else if (t.deadline < todayDate_) ++overdue;
                    if (isTaskBlocked(t)) ++blocked;
                }
            }
            int msTotal = 0, msDone = 0;
            for (const auto& ms : milestones_) {
                if (ms.projectId == p.id) {
                    ++msTotal;
                    if (ms.completed) ++msDone;
                }
            }
            TopologicalResult topo = computeTopologicalSort(p.id);
            int avg = total > 0 ? sumProg / total : 0;
            cout << "[" << p.id << "] " << p.title << "\n"
                 << "  Tasks Done: " << done << "/" << total << " | Avg Progress: " << avg << "%\n"
                 << "  Milestones: " << msDone << "/" << msTotal
                 << " | Overdue: " << overdue << " | Blocked: " << blocked << "\n"
                 << "  Execution Order: ";
            if (!topo.isValidDag) {
                cout << "INVALID (Cycle detected)\n";
            } else {
                for (size_t i = 0; i < topo.orderedTasks.size(); ++i) {
                    cout << topo.orderedTasks[i].id
                         << (i + 1 < topo.orderedTasks.size() ? " -> " : "\n");
                }
            }
        }
    }
};

static string readLinePrompt(const string& label) {
    cout << label;
    string line;
    getline(cin, line);
    return line;
}

int main() {
    WorkspaceSystem workspace;
    cout << "==============================================================\n"
         << " Workspace — Computer Engineering Project & Dependency Manager\n"
         << "==============================================================\n";

    while (true) {
        cout << "\nMenu:\n"
             << "  1. Display Projects        2. Create Project\n"
             << "  3. Edit Project            4. Delete Project\n"
             << "  5. Display Team Members    6. Register Member\n"
             << "  7. Create & Assign Task    8. Update Task Status/Priority\n"
             << "  9. Monitor Progress       10. Manage Dependencies & Milestones\n"
             << " 11. Search (ID/Title/Mem)  12. Sort Tasks (Priority/Deadline/Status)\n"
             << " 13. Activity History       14. Individual & Group Reports\n"
             << " 15. Directed Graph View    16. Run Topological Sort\n"
             << "  0. Exit\n"
             << "Select option: ";

        string choiceStr;
        if (!getline(cin, choiceStr)) break;
        int choice = -1;
        try {
            choice = stoi(choiceStr);
        } catch (...) {
            cout << "Invalid selection.\n";
            continue;
        }

        if (choice == 0) break;

        switch (choice) {
            case 1:
                workspace.displayProjects();
                break;
            case 2: {
                Project p;
                p.id = readLinePrompt("Project ID (e.g. CPE-420): ");
                p.title = readLinePrompt("Title: ");
                p.courseCode = readLinePrompt("Course/Lab: ");
                p.advisor = readLinePrompt("Advisor: ");
                p.description = readLinePrompt("Description: ");
                p.startDate = "2026-11-16";
                p.targetDate = readLinePrompt("Target Date (YYYY-MM-DD): ");
                if (workspace.createProject(p)) cout << "Project created.\n";
                else cout << "Failed (duplicate ID).\n";
                break;
            }
            case 3: {
                string id = readLinePrompt("Project ID to edit: ");
                string title = readLinePrompt("New Title (blank to keep): ");
                string desc = readLinePrompt("New Description (blank to keep): ");
                if (workspace.editProject(id, title, desc, ProjectStatus::Active))
                    cout << "Project updated.\n";
                else
                    cout << "Project not found.\n";
                break;
            }
            case 4: {
                string id = readLinePrompt("Project ID to delete: ");
                if (workspace.deleteProject(id)) cout << "Project deleted.\n";
                else cout << "Project not found.\n";
                break;
            }
            case 5:
                workspace.displayMembers();
                break;
            case 6: {
                Member m;
                m.id = readLinePrompt("Member ID (e.g. M-07): ");
                m.name = readLinePrompt("Full Name: ");
                m.studentId = readLinePrompt("Student ID: ");
                m.role = readLinePrompt("Role: ");
                m.specialization = readLinePrompt("Specialization: ");
                m.email = m.id + "@cpe.edu";
                if (workspace.registerMember(m)) cout << "Member registered.\n";
                else cout << "Member ID already exists.\n";
                break;
            }
            case 7: {
                Task t;
                t.id = readLinePrompt("Task ID (e.g. T-401): ");
                t.projectId = readLinePrompt("Project ID: ");
                t.title = readLinePrompt("Task Title: ");
                t.subsystem = readLinePrompt("Subsystem: ");
                t.assigneeId = readLinePrompt("Assignee Member ID (e.g. M-01): ");
                t.deadline = readLinePrompt("Deadline (YYYY-MM-DD): ");
                string pr = readLinePrompt("Priority (1=Low, 2=Med, 3=High): ");
                t.priority = (pr == "3") ? TaskPriority::High
                             : (pr == "1") ? TaskPriority::Low
                                           : TaskPriority::Medium;
                if (workspace.createTask(t)) cout << "Task created.\n";
                else cout << "Failed (check Task ID or Project ID).\n";
                break;
            }
            case 8: {
                string id = readLinePrompt("Task ID: ");
                string st = readLinePrompt("Status (0=Todo, 1=InProgress, 2=InReview, 3=Done): ");
                string pr = readLinePrompt("Priority (1=Low, 2=Med, 3=High): ");
                string dl = readLinePrompt("Deadline YYYY-MM-DD (blank to keep): ");
                string pg = readLinePrompt("Progress 0-100: ");
                int stVal = 0, prVal = 2, prog = 0;
                try { if (!st.empty()) stVal = stoi(st); } catch (...) {}
                try { if (!pr.empty()) prVal = stoi(pr); } catch (...) {}
                try { if (!pg.empty()) prog = stoi(pg); } catch (...) {}
                TaskStatus status = static_cast<TaskStatus>(max(0, min(3, stVal)));
                TaskPriority prio = static_cast<TaskPriority>(max(1, min(3, prVal)));
                if (workspace.updateTaskStatusAndPriority(id, status, prio, dl, prog))
                    cout << "Task updated.\n";
                else
                    cout << "Task not found.\n";
                break;
            }
            case 9:
                workspace.monitorProgress();
                break;
            case 10: {
                workspace.displayMilestones();
                string sub = readLinePrompt("Action (a=Add Dep, r=Remove Dep, m=Toggle Milestone): ");
                if (sub == "a") {
                    string pre = readLinePrompt("Prerequisite Task ID: ");
                    string dep = readLinePrompt("Dependent Task ID: ");
                    if (workspace.addDependency(pre, dep)) cout << "Dependency linked.\n";
                } else if (sub == "r") {
                    string pre = readLinePrompt("Prerequisite Task ID: ");
                    string dep = readLinePrompt("Dependent Task ID: ");
                    if (workspace.removeDependency(pre, dep)) cout << "Dependency removed.\n";
                } else if (sub == "m") {
                    string msId = readLinePrompt("Milestone ID (e.g. MS-02): ");
                    if (workspace.toggleMilestone(msId)) cout << "Milestone toggled.\n";
                }
                break;
            }
            case 11: {
                string q = readLinePrompt("Search query (Project ID, title, or member): ");
                workspace.searchRecords(q);
                break;
            }
            case 12: {
                string by = readLinePrompt("Sort by (priority / deadline / status): ");
                workspace.displaySortedTasks(by.empty() ? "priority" : by, false);
                break;
            }
            case 13:
                workspace.displayActivityHistory();
                break;
            case 14: {
                workspace.generateGroupReport();
                string mId = readLinePrompt("Enter Member ID for Individual Report (or blank): ");
                if (!mId.empty()) workspace.generateIndividualReport(mId);
                break;
            }
            case 15: {
                string pid = readLinePrompt("Project ID (or 'all'): ");
                workspace.displayDirectedGraph(pid.empty() ? "all" : pid);
                break;
            }
            case 16: {
                string pid = readLinePrompt("Project ID for Topological Sort (or 'all'): ");
                workspace.printTopologicalSort(pid.empty() ? "all" : pid);
                break;
            }
            default:
                cout << "Unknown option.\n";
        }
    }

    return 0;
}
