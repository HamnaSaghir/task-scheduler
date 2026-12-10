#include <iostream>
#include "TaskHeap.h"
using namespace std;

void printTask(const Task& t) {
    cout << "[ID " << t.id << "] " << t.title
         << " | urgency " << t.urgency
         << " | deadline " << t.deadline << endl;
}

int main() {
    TaskHeap h;
    h.insert({1, "Write report",     3, 20261210, nowStamp()});
    h.insert({2, "Study for DSA",     1, 20261205, nowStamp()});
    h.insert({3, "Buy groceries",     5, 20261201, nowStamp()});
    h.insert({4, "Submit project",    1, 20261203, nowStamp()});
    h.insert({5, "Call a friend",     4, 20261220, nowStamp()});

    Task t;
    cout << "Most urgent now:\n";
    h.peekMin(t); printTask(t);            // expect ID 4 (urgency 1, earlier deadline)

    cout << "\nSearch ID 3:\n";
    if (h.find(3, t)) printTask(t);

    cout << "\nMake ID 3 urgency 1, deadline 20261202:\n";
    h.updatePriority(3, 1, 20261202);
    h.peekMin(t); printTask(t);            // expect ID 3 now on top

    cout << "\nCompleting all tasks in order:\n";
    while (h.extractMin(t)) printTask(t);

    return 0;
}
