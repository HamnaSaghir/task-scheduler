#pragma once
#include <QMainWindow>
#include <QString>
#include <QPointer>
#include <QVariantAnimation>
#include "TaskHeap.h"
#include "CompletedLog.h"

class QLabel;
class QLineEdit;
class QComboBox;
class QDateEdit;
class QPushButton;
class QTableWidget;
class QProgressBar;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void addTask();
    void completeTop();
    void updateSelected();
    void deleteSelected();
    void resetRecords();
    void searchTask();

private:
    void buildUi();
    void loadData();
    void saveAll();
    void refresh();
    void refreshReport();
    void flashRow(int id);

    TaskHeap heap;
    CompletedLog log;
    int nextId = 1;
    int flashId = -1;
    QString taskFile;
    QString logFile;

    QPointer<QVariantAnimation> flashAnim;

    QLabel* topBanner;
    QLineEdit* titleEdit;
    QComboBox* urgencyBox;
    QDateEdit* deadlineEdit;
    QPushButton* addButton;
    QPushButton* completeButton;
    QPushButton* updateButton;
    QPushButton* deleteButton;
    QPushButton* resetButton;
    QLineEdit* searchEdit;
    QPushButton* searchButton;
    QTableWidget* activeTable;
    QTableWidget* doneTable;
    QLabel* reportLabel;

    QWidget* cat;
    QProgressBar* gauge;
    QLabel* moodLabel;
    QLabel* infoLabel;
};
