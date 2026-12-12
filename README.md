# Task and Deadline Scheduler

This is our group project for Data Structures and Algorithms. It is a task and deadline scheduler written in C++ with a small Qt window on top.

## About the project

Most simple to-do programs keep tasks in an array or a linked list. To find the most urgent task they have to look at every task, and to change a deadline they have to search for it first. That takes O(n) time. In this project we use a binary min-heap together with a hash map, so the most urgent task is always ready and any task can be found by its ID straight away.

The heap is written by hand using a std::vector as the array. We do not use the built-in priority queue. The hash map (std::unordered_map) remembers the position of every task inside the heap, so a task can be found in O(1) average time and its urgency or deadline can be changed in O(log n) time.

## How tasks are ordered

Every task has an ID, a title, an urgency from 1 to 5 (1 is the most urgent) and a deadline. The heap compares two tasks in three steps. It looks at urgency first. If the urgency is the same, the earlier deadline wins. If the deadline is also the same, the task that was created first wins. This way the order is always fixed.

## What the program can do

You can add a task, see the most urgent task, complete the most urgent task, search a task by its ID, change the urgency and deadline of a task, and see all active tasks. Finished tasks go into a log that is kept as a stack made from a linked list, so the latest one is always on top. The program can also show a short report with how many tasks were finished at each urgency level and the average time they took.

All data is saved in two text files, tasks.txt and completed.txt, and is loaded again when the program starts.

## Time complexity

Adding a task, removing the top task and updating a task take O(log n). Looking at the most urgent task takes O(1). Searching by ID takes O(1) on average. Adding to the completed log takes O(1).

## Files

Task.h has the task structure and the comparison rule. TaskHeap.h has the min-heap and the hash map. CompletedLog.h has the linked list stack. FileStorage.h saves and loads the files. MainWindow.h and MainWindow.cpp are the Qt window, and main.cpp starts it. TaskScheduler.pro is the Qt project file. test_heap.cpp is a small console test for the heap.

## How to run

Install Qt and Qt Creator. Open TaskScheduler.pro in Qt Creator, choose a Desktop kit and press Run.

To test only the heap without Qt, compile the test file with g++ -std=c++17 test_heap.cpp -o test and run it.

## Team

Hamna and Zoha
