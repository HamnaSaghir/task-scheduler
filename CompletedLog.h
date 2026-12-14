#pragma once
#include <vector>
#include "Task.h"

struct CompletedEntry {
    Task task;
    long long completedAt;
};

// Stack (LIFO) made from a singly linked list. Newest entry is on top.
class CompletedLog {
private:
    struct Node {
        CompletedEntry data;
        Node* next;
    };
    Node* top = nullptr;
    int count = 0;

public:
    CompletedLog() = default;
    CompletedLog(const CompletedLog&) = delete;
    CompletedLog& operator=(const CompletedLog&) = delete;

    ~CompletedLog() {
        while (top) {
            Node* temp = top;
            top = top->next;
            delete temp;
        }
    }

    void logCompleted(const Task& t) {
        pushEntry(CompletedEntry{t, nowStamp()});
    }

    void pushEntry(const CompletedEntry& e) {
        top = new Node{e, top};
        count++;
    }

    bool peek(CompletedEntry& out) const {
        if (!top) return false;
        out = top->data;
        return true;
    }

    int size() const { return count; }
    bool empty() const { return count == 0; }

    // newest first
    std::vector<CompletedEntry> getAll() const {
        std::vector<CompletedEntry> result;
        for (Node* cur = top; cur; cur = cur->next) result.push_back(cur->data);
        return result;
    }

    // remove every entry (used by the Reset records button)
    void clear() {
        while (top) {
            Node* temp = top;
            top = top->next;
            delete temp;
        }
        count = 0;
    }
};
