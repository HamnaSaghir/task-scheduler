#pragma once
#include <QMainWindow>
#include <QString>
#include "TaskHeap.h"
#include "CompletedLog.h"

class QLabel;
class QLineEdit;
class QComboBox;
class QDateEdit;
class QPushButton;
class QTableWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void addTask();
    void completeTop();
    void updateSelected();
    void searchTask();

private:
    void buildUi();
    void loadData();
    void saveAll();
    void refresh();
    void refreshReport();

    TaskHeap heap;
    CompletedLog log;
    int nextId = 1;
    QString taskFile;
    QString logFile;

    QLabel* topBanner;
    QLineEdit* titleEdit;
    QComboBox* urgencyBox;
    QDateEdit* deadlineEdit;
    QPushButton* addButton;
    QPushButton* completeButton;
    QPushButton* updateButton;
    QLineEdit* searchEdit;
    QPushButton* searchButton;
    QTableWidget* activeTable;
    QTableWidget* doneTable;
    QLabel* reportLabel;
};
