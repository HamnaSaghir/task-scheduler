#pragma once
#include <fstream>
#include <string>
#include <vector>
#include "Task.h"
#include "CompletedLog.h"

// tasks file : id|urgency|deadline|createdAt|title
// log file   : id|urgency|deadline|createdAt|completedAt|title

namespace FileStorage {

inline std::vector<std::string> splitFields(const std::string& line, char delim, int maxParts) {
    std::vector<std::string> parts;
    size_t start = 0;
    while ((int)parts.size() < maxParts - 1) {
        size_t p = line.find(delim, start);
        if (p == std::string::npos) break;
        parts.push_back(line.substr(start, p - start));
        start = p + 1;
    }
    parts.push_back(line.substr(start));
    return parts;
}

inline bool saveTasks(const std::string& filename, const std::vector<Task>& tasks) {
    std::ofstream out(filename);
    if (!out) return false;
    for (const Task& t : tasks) {
        out << t.id << '|' << t.urgency << '|' << t.deadline << '|'
            << t.createdAt << '|' << t.title << '\n';
    }
    return true;
}

inline std::vector<Task> loadTasks(const std::string& filename) {
    std::vector<Task> tasks;
    std::ifstream in(filename);
    if (!in) return tasks;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> p = splitFields(line, '|', 5);
        if (p.size() != 5) continue;
        try {
            Task t;
            t.id        = std::stoi(p[0]);
            t.urgency   = std::stoi(p[1]);
            t.deadline  = std::stoi(p[2]);
            t.createdAt = std::stoll(p[3]);
            t.title     = p[4];
            tasks.push_back(t);
        } catch (...) {
            continue;
        }
    }
    return tasks;
}

inline bool saveLog(const std::string& filename, const std::vector<CompletedEntry>& entries) {
    std::ofstream out(filename);
    if (!out) return false;
    for (const CompletedEntry& e : entries) {
        const Task& t = e.task;
        out << t.id << '|' << t.urgency << '|' << t.deadline << '|'
            << t.createdAt << '|' << e.completedAt << '|' << t.title << '\n';
    }
    return true;
}

inline std::vector<CompletedEntry> loadLog(const std::string& filename) {
    std::vector<CompletedEntry> entries;
    std::ifstream in(filename);
    if (!in) return entries;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> p = splitFields(line, '|', 6);
        if (p.size() != 6) continue;
        try {
            CompletedEntry e;
            e.task.id        = std::stoi(p[0]);
            e.task.urgency   = std::stoi(p[1]);
            e.task.deadline  = std::stoi(p[2]);
            e.task.createdAt = std::stoll(p[3]);
            e.completedAt    = std::stoll(p[4]);
            e.task.title     = p[5];
            entries.push_back(e);
        } catch (...) {
            continue;
        }
    }
    return entries;
}

} // namespace FileStorage
