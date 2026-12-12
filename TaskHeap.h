#pragma once
#include <vector>
#include <unordered_map>
#include <utility>
#include "Task.h"

class TaskHeap {
private:
    std::vector<Task> heap;
    std::unordered_map<int, int> pos;   // task id -> index in heap

    void swapNodes(int i, int j) {
        std::swap(heap[i], heap[j]);
        pos[heap[i].id] = i;
        pos[heap[j].id] = j;
    }

    void heapifyUp(int i) {
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (higherPriority(heap[i], heap[parent])) {
                swapNodes(i, parent);
                i = parent;
            } else break;
        }
    }

    void heapifyDown(int i) {
        int n = heap.size();
        while (true) {
            int left = 2 * i + 1;
            int right = 2 * i + 2;
            int best = i;
            if (left < n && higherPriority(heap[left], heap[best])) best = left;
            if (right < n && higherPriority(heap[right], heap[best])) best = right;
            if (best == i) break;
            swapNodes(i, best);
            i = best;
        }
    }

public:
    // O(log n)
    bool insert(const Task& t) {
        if (pos.count(t.id)) return false;
        heap.push_back(t);
        pos[t.id] = heap.size() - 1;
        heapifyUp(heap.size() - 1);
        return true;
    }

    // O(1)
    bool peekMin(Task& out) const {
        if (heap.empty()) return false;
        out = heap[0];
        return true;
    }

    // O(log n)
    bool extractMin(Task& out) {
        if (heap.empty()) return false;
        out = heap[0];
        int last = heap.size() - 1;
        swapNodes(0, last);
        pos.erase(heap[last].id);
        heap.pop_back();
        if (!heap.empty()) heapifyDown(0);
        return true;
    }

    // O(1) average
    bool find(int id, Task& out) const {
        auto it = pos.find(id);
        if (it == pos.end()) return false;
        out = heap[it->second];
        return true;
    }

    // O(log n)
    bool updatePriority(int id, int newUrgency, int newDeadline) {
        auto it = pos.find(id);
        if (it == pos.end()) return false;
        int i = it->second;
        heap[i].urgency = newUrgency;
        heap[i].deadline = newDeadline;
        heapifyUp(i);
        heapifyDown(pos[id]);
        return true;
    }

    // O(log n): delete any task by id
    bool remove(int id) {
        auto it = pos.find(id);
        if (it == pos.end()) return false;
        int i = it->second;
        int last = heap.size() - 1;
        swapNodes(i, last);
        pos.erase(id);
        heap.pop_back();
        if (i < (int)heap.size()) {
            int movedId = heap[i].id;
            heapifyUp(i);
            heapifyDown(pos[movedId]);
        }
        return true;
    }

    int size() const { return heap.size(); }
    bool empty() const { return heap.empty(); }

    std::vector<Task> getAllTasks() const { return heap; }
};
