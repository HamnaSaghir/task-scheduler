#pragma once
#include <string>
#include <chrono>

struct Task {
    int id;
    std::string title;
    int urgency;          // 1 = most urgent, 5 = least urgent
    int deadline;         // YYYYMMDD, e.g. 20261215
    long long createdAt;  // microseconds since 1970, used for tie-breaking
};

inline long long nowStamp() {
    using namespace std::chrono;
    return duration_cast<microseconds>(
        system_clock::now().time_since_epoch()).count();
}

// true if a should come before b
inline bool higherPriority(const Task& a, const Task& b) {
    if (a.urgency != b.urgency) return a.urgency < b.urgency;
    if (a.deadline != b.deadline) return a.deadline < b.deadline;
    return a.createdAt < b.createdAt;
}
