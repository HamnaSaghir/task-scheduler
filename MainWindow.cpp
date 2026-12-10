#include "MainWindow.h"
#include "FileStorage.h"

#include <QCoreApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace {

int dateToInt(const QDate& d) { return d.toString("yyyyMMdd").toInt(); }
QDate intToDate(int v) { return QDate::fromString(QString::number(v), "yyyyMMdd"); }

QString prettyDate(int v) { return intToDate(v).toString("dd MMM yyyy"); }

QColor urgencyColor(int u) {
    switch (u) {
        case 1: return QColor("#f8c9cd");
        case 2: return QColor("#fcdcc0");
        case 3: return QColor("#fff0b8");
        case 4: return QColor("#d3ecd6");
        default: return QColor("#e2e6ea");
    }
}

QTableWidgetItem* makeItem(const QString& text, bool center = true) {
    auto* item = new QTableWidgetItem(text);
    if (center) item->setTextAlignment(Qt::AlignCenter);
    return item;
}

QTableWidget* makeTable(const QStringList& headers) {
    auto* t = new QTableWidget(0, headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->verticalHeader()->setVisible(false);
    t->setAlternatingRowColors(true);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    return t;
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    QString dir = QCoreApplication::applicationDirPath();
    taskFile = dir + "/tasks.txt";
    logFile = dir + "/completed.txt";

    buildUi();
    loadData();
    refresh();
}

void MainWindow::buildUi() {
    setWindowTitle("Task & Deadline Scheduler");
    resize(900, 620);

    auto* central = new QWidget;
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(16, 16, 16, 16);
    mainLayout->setSpacing(12);

    topBanner = new QLabel;
    topBanner->setObjectName("banner");
    topBanner->setWordWrap(true);
    mainLayout->addWidget(topBanner);

    // new task form
    auto* formBox = new QGroupBox("New task");
    auto* formLayout = new QHBoxLayout(formBox);
    titleEdit = new QLineEdit;
    titleEdit->setPlaceholderText("Task title");
    urgencyBox = new QComboBox;
    urgencyBox->addItem("1 - Most urgent", 1);
    urgencyBox->addItem("2 - High", 2);
    urgencyBox->addItem("3 - Medium", 3);
    urgencyBox->addItem("4 - Low", 4);
    urgencyBox->addItem("5 - Least urgent", 5);
    urgencyBox->setCurrentIndex(2);
    deadlineEdit = new QDateEdit(QDate::currentDate());
    deadlineEdit->setCalendarPopup(true);
    deadlineEdit->setDisplayFormat("dd MMM yyyy");
    deadlineEdit->setMinimumDate(QDate(2000, 1, 1));
    addButton = new QPushButton("Add task");
    addButton->setObjectName("primary");
    formLayout->addWidget(titleEdit, 1);
    formLayout->addWidget(urgencyBox);
    formLayout->addWidget(deadlineEdit);
    formLayout->addWidget(addButton);
    mainLayout->addWidget(formBox);

    // action row
    auto* actionLayout = new QHBoxLayout;
    completeButton = new QPushButton("Complete top task");
    updateButton = new QPushButton("Update selected");
    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText("Search by task ID");
    searchEdit->setMaximumWidth(170);
    searchButton = new QPushButton("Search");
    actionLayout->addWidget(completeButton);
    actionLayout->addWidget(updateButton);
    actionLayout->addStretch();
    actionLayout->addWidget(searchEdit);
    actionLayout->addWidget(searchButton);
    mainLayout->addLayout(actionLayout);

    // tabs
    auto* tabs = new QTabWidget;
    activeTable = makeTable({"ID", "Title", "Urgency", "Deadline"});
    doneTable = makeTable({"ID", "Title", "Urgency", "Deadline", "Completed at"});
    reportLabel = new QLabel;
    reportLabel->setObjectName("report");
    reportLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    reportLabel->setTextFormat(Qt::RichText);
    tabs->addTab(activeTable, "Active tasks");
    tabs->addTab(doneTable, "Completed");
    tabs->addTab(reportLabel, "Report");
    mainLayout->addWidget(tabs, 1);

    setCentralWidget(central);

    connect(addButton, &QPushButton::clicked, this, &MainWindow::addTask);
    connect(titleEdit, &QLineEdit::returnPressed, this, &MainWindow::addTask);
    connect(completeButton, &QPushButton::clicked, this, &MainWindow::completeTop);
    connect(updateButton, &QPushButton::clicked, this, &MainWindow::updateSelected);
    connect(searchButton, &QPushButton::clicked, this, &MainWindow::searchTask);
    connect(searchEdit, &QLineEdit::returnPressed, this, &MainWindow::searchTask);

    setStyleSheet(R"(
        QMainWindow, QWidget { background: #f4f6f9; font-size: 13px; }
        QLabel#banner { background: #2f5d9e; color: white; padding: 14px;
                        border-radius: 8px; font-size: 15px; font-weight: bold; }
        QLabel#report { background: white; padding: 16px; font-size: 14px; }
        QGroupBox { background: white; border: 1px solid #d5dbe3; border-radius: 8px;
                    margin-top: 10px; padding: 10px; font-weight: bold; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; }
        QLineEdit, QComboBox, QDateEdit { background: white; border: 1px solid #c3cad4;
                    border-radius: 5px; padding: 6px; }
        QPushButton { background: white; border: 1px solid #c3cad4; border-radius: 5px;
                    padding: 7px 14px; }
        QPushButton:hover { background: #e8eef7; }
        QPushButton#primary { background: #2f5d9e; color: white; border: none; }
        QPushButton#primary:hover { background: #274d83; }
        QTableWidget { background: white; alternate-background-color: #f7f9fc;
                    border: 1px solid #d5dbe3; gridline-color: #e6eaf0; }
        QHeaderView::section { background: #e8eef7; padding: 6px; border: none;
                    font-weight: bold; }
    )");
}

void MainWindow::loadData() {
    for (const Task& t : FileStorage::loadTasks(taskFile.toStdString())) {
        heap.insert(t);
        nextId = std::max(nextId, t.id + 1);
    }

    // file is newest first, so push in reverse to rebuild the same stack order
    std::vector<CompletedEntry> saved = FileStorage::loadLog(logFile.toStdString());
    for (int i = (int)saved.size() - 1; i >= 0; i--) {
        log.pushEntry(saved[i]);
        nextId = std::max(nextId, saved[i].task.id + 1);
    }
}

void MainWindow::saveAll() {
    bool ok1 = FileStorage::saveTasks(taskFile.toStdString(), heap.getAllTasks());
    bool ok2 = FileStorage::saveLog(logFile.toStdString(), log.getAll());
    if (!ok1 || !ok2)
        QMessageBox::warning(this, "Save failed", "Could not write the data files.");
}

void MainWindow::refresh() {
    // heap array is only partly ordered, so sort a copy for display
    std::vector<Task> tasks = heap.getAllTasks();
    std::sort(tasks.begin(), tasks.end(), higherPriority);

    activeTable->setRowCount((int)tasks.size());
    for (int r = 0; r < (int)tasks.size(); r++) {
        const Task& t = tasks[r];
        activeTable->setItem(r, 0, makeItem(QString::number(t.id)));
        activeTable->setItem(r, 1, makeItem(QString::fromStdString(t.title), false));
        QTableWidgetItem* u = makeItem(QString::number(t.urgency));
        u->setBackground(urgencyColor(t.urgency));
        activeTable->setItem(r, 2, u);
        activeTable->setItem(r, 3, makeItem(prettyDate(t.deadline)));
    }

    Task top;
    if (heap.peekMin(top)) {
        topBanner->setText(QString("Most urgent: %1   (ID %2, urgency %3, due %4)")
            .arg(QString::fromStdString(top.title))
            .arg(top.id).arg(top.urgency).arg(prettyDate(top.deadline)));
    } else {
        topBanner->setText("No active tasks. Add one below.");
    }

    std::vector<CompletedEntry> done = log.getAll();
    doneTable->setRowCount((int)done.size());
    for (int r = 0; r < (int)done.size(); r++) {
        const Task& t = done[r].task;
        doneTable->setItem(r, 0, makeItem(QString::number(t.id)));
        doneTable->setItem(r, 1, makeItem(QString::fromStdString(t.title), false));
        QTableWidgetItem* u = makeItem(QString::number(t.urgency));
        u->setBackground(urgencyColor(t.urgency));
        doneTable->setItem(r, 2, u);
        doneTable->setItem(r, 3, makeItem(prettyDate(t.deadline)));
        QString when = QDateTime::fromMSecsSinceEpoch(done[r].completedAt / 1000)
                           .toString("dd MMM yyyy hh:mm");
        doneTable->setItem(r, 4, makeItem(when));
    }

    refreshReport();
}

void MainWindow::refreshReport() {
    std::vector<CompletedEntry> done = log.getAll();
    if (done.empty()) {
        reportLabel->setText("No completed tasks yet, nothing to report.");
        return;
    }

    int perUrgency[6] = {0, 0, 0, 0, 0, 0};
    double totalMinutes = 0;
    for (const CompletedEntry& e : done) {
        if (e.task.urgency >= 1 && e.task.urgency <= 5) perUrgency[e.task.urgency]++;
        totalMinutes += (e.completedAt - e.task.createdAt) / 1e6 / 60.0;
    }

    QString html = QString("<h3>Performance report</h3><p>Total tasks completed: <b>%1</b></p><ul>")
                       .arg(done.size());
    for (int u = 1; u <= 5; u++)
        html += QString("<li>Urgency %1: %2</li>").arg(u).arg(perUrgency[u]);
    html += QString("</ul><p>Average time from creation to completion: <b>%1 minutes</b></p>")
                .arg(totalMinutes / done.size(), 0, 'f', 1);
    reportLabel->setText(html);
}

void MainWindow::addTask() {
    QString title = titleEdit->text().trimmed();
    if (title.isEmpty()) {
        QMessageBox::warning(this, "Missing title", "Title cannot be empty.");
        return;
    }
    title.replace('|', '-');   // '|' separates fields in the data file

    int urgency = urgencyBox->currentData().toInt();
    int deadline = dateToInt(deadlineEdit->date());

    Task t{nextId, title.toStdString(), urgency, deadline, nowStamp()};
    if (heap.insert(t)) {
        statusBar()->showMessage(QString("Task added with ID %1").arg(nextId), 4000);
        nextId++;
        titleEdit->clear();
        saveAll();
        refresh();
    } else {
        QMessageBox::warning(this, "Duplicate", "A task with that ID already exists.");
    }
}

void MainWindow::completeTop() {
    Task t;
    if (!heap.extractMin(t)) {
        QMessageBox::information(this, "Nothing to do", "There are no tasks to complete.");
        return;
    }
    log.logCompleted(t);
    saveAll();
    refresh();
    statusBar()->showMessage(
        QString("Completed: %1").arg(QString::fromStdString(t.title)), 4000);
}

void MainWindow::updateSelected() {
    int row = activeTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "No selection", "Select a task in the table first.");
        return;
    }
    int id = activeTable->item(row, 0)->text().toInt();
    Task t;
    if (!heap.find(id, t)) return;

    QDialog dlg(this);
    dlg.setWindowTitle("Update task");
    auto* form = new QFormLayout(&dlg);
    form->addRow(new QLabel(QString::fromStdString(t.title)));

    auto* urgency = new QComboBox;
    for (int u = 1; u <= 5; u++) urgency->addItem(QString::number(u), u);
    urgency->setCurrentIndex(t.urgency - 1);

    auto* date = new QDateEdit(intToDate(t.deadline));
    date->setCalendarPopup(true);
    date->setDisplayFormat("dd MMM yyyy");
    date->setMinimumDate(QDate(2000, 1, 1));

    form->addRow("New urgency:", urgency);
    form->addRow("New deadline:", date);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted) {
        heap.updatePriority(id, urgency->currentData().toInt(), dateToInt(date->date()));
        saveAll();
        refresh();
        statusBar()->showMessage(QString("Task %1 updated").arg(id), 4000);
    }
}

void MainWindow::searchTask() {
    bool ok = false;
    int id = searchEdit->text().trimmed().toInt(&ok);
    if (!ok) {
        QMessageBox::warning(this, "Invalid ID", "Enter a whole number as the task ID.");
        return;
    }

    Task t;
    if (!heap.find(id, t)) {
        QMessageBox::information(this, "Not found",
                                 QString("No active task with ID %1.").arg(id));
        return;
    }

    for (int r = 0; r < activeTable->rowCount(); r++) {
        if (activeTable->item(r, 0)->text().toInt() == id) {
            activeTable->selectRow(r);
            activeTable->scrollToItem(activeTable->item(r, 0));
            break;
        }
    }
    statusBar()->showMessage(
        QString("Found: %1 (urgency %2, due %3)")
            .arg(QString::fromStdString(t.title)).arg(t.urgency).arg(prettyDate(t.deadline)),
        6000);
}
