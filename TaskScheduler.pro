QT += core gui widgets
CONFIG += c++17

TARGET = TaskScheduler
TEMPLATE = app

SOURCES += main.cpp \
           MainWindow.cpp

HEADERS += MainWindow.h \
           Task.h \
           TaskHeap.h \
           CompletedLog.h \
           FileStorage.h
