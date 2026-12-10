#include "MainWindow.h"
#include "FileStorage.h"

#include <QCoreApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPropertyAnimation>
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
        case 1: return QColor("#ffe69a");
        case 2: return QColor("#d9c8f7");
        case 3: return QColor("#bfe3fa");
        case 4: return QColor("#c4efd4");
        default: return QColor("#e1e8f0");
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
    t->verticalHeader()->setDefaultSectionSize(38);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->setFrameShape(QFrame::NoFrame);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    return t;
}

// smooth fade from transparent to visible
void fadeIn(QWidget* w, int ms = 450) {
    auto* fx = qobject_cast<QGraphicsOpacityEffect*>(w->graphicsEffect());
    if (!fx) {
        fx = new QGraphicsOpacityEffect(w);
        w->setGraphicsEffect(fx);
    }
    auto* a = new QPropertyAnimation(fx, "opacity", fx);
    a->setDuration(ms);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void addShadow(QWidget* w) {
    auto* s = new QGraphicsDropShadowEffect(w);
    s->setBlurRadius(30);
    s->setOffset(0, 6);
    s->setColor(QColor(110, 150, 210, 70));
    w->setGraphicsEffect(s);
}

// banner gradient, the hue slowly changes over time
QString bannerStyle(int t) {
    // ice blue -> lavender -> mint green -> lemon yellow, blended smoothly
    const QColor pal[4] = {QColor("#bfe6fa"), QColor("#d9c9f7"),
                           QColor("#c5f0d5"), QColor("#fff2ae")};
    auto mix = [](const QColor& a, const QColor& b, double f) {
        return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * f,
                                a.greenF() + (b.greenF() - a.greenF()) * f,
                                a.blueF() + (b.blueF() - a.blueF()) * f);
    };
    double p = (t % 360) / 90.0;
    int i = (int)p;
    double f = p - i;
    QColor c1 = mix(pal[i % 4], pal[(i + 1) % 4], f);
    QColor c2 = mix(pal[(i + 1) % 4], pal[(i + 2) % 4], f);
    return QString("QLabel { background: qlineargradient(x1:0, y1:0, x2:1, y2:0,"
                   " stop:0 %1, stop:1 %2); color: #34406a; padding: 20px;"
                   " border-radius: 20px; font-family: Georgia, 'Times New Roman', serif;"
                   " font-size: 18px; font-style: italic; font-weight: bold; }")
        .arg(c1.name(), c2.name());
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    QString dir = QCoreApplication::applicationDirPath();
    taskFile = dir + "/tasks.txt";
    logFile = dir + "/completed.txt";

    buildUi();
    loadData();
    refresh();

    // window fades in when the program starts
    setWindowOpacity(0.0);
    auto* a = new QPropertyAnimation(this, "windowOpacity", this);
    a->setDuration(700);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::buildUi() {
    setWindowTitle("Task & Deadline Scheduler");
    resize(960, 680);

    auto* central = new QWidget;
    central->setObjectName("central");
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(22, 18, 22, 18);
    mainLayout->setSpacing(14);

    auto* header = new QLabel("Task & Deadline Scheduler");
    header->setObjectName("title");
    auto* sub = new QLabel("a fresh, cool way to stay on top of your deadlines \u2726");
    sub->setObjectName("subtitle");
    mainLayout->addWidget(header);
    mainLayout->addWidget(sub);

    topBanner = new QLabel;
    topBanner->setWordWrap(true);
    topBanner->setStyleSheet(bannerStyle(0));
    mainLayout->addWidget(topBanner);

    // slow colour cycle on the banner
    auto* hueAnim = new QVariantAnimation(this);
    hueAnim->setStartValue(0);
    hueAnim->setEndValue(360);
    hueAnim->setDuration(30000);
    hueAnim->setLoopCount(-1);
    connect(hueAnim, &QVariantAnimation::valueChanged, this,
            [this, last = -1](const QVariant& v) mutable {
                int h = v.toInt();
                if (h != last) {
                    last = h;
                    topBanner->setStyleSheet(bannerStyle(h));
                }
            });
    hueAnim->start();

    // new task card
    auto* formBox = new QGroupBox("New task");
    auto* formLayout = new QHBoxLayout(formBox);
    formLayout->setSpacing(10);
    titleEdit = new QLineEdit;
    titleEdit->setPlaceholderText("What are we getting done today?");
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
    addButton = new QPushButton("+  Add task");
    addButton->setObjectName("primary");
    addButton->setCursor(Qt::PointingHandCursor);
    formLayout->addWidget(titleEdit, 1);
    formLayout->addWidget(urgencyBox);
    formLayout->addWidget(deadlineEdit);
    formLayout->addWidget(addButton);
    addShadow(formBox);
    mainLayout->addWidget(formBox);

    // action row
    auto* actionLayout = new QHBoxLayout;
    actionLayout->setSpacing(10);
    completeButton = new QPushButton("\u2713  Complete top task");
    completeButton->setObjectName("success");
    completeButton->setCursor(Qt::PointingHandCursor);
    updateButton = new QPushButton("Update selected");
    updateButton->setCursor(Qt::PointingHandCursor);
    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText("Search by task ID");
    searchEdit->setMaximumWidth(170);
    searchButton = new QPushButton("Search");
    searchButton->setCursor(Qt::PointingHandCursor);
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
    addShadow(tabs);
    mainLayout->addWidget(tabs, 1);

    // every tab page fades in when opened
    connect(tabs, &QTabWidget::currentChanged, this, [tabs](int i) {
        if (QWidget* page = tabs->widget(i)) fadeIn(page, 350);
    });

    setCentralWidget(central);

    connect(addButton, &QPushButton::clicked, this, &MainWindow::addTask);
    connect(titleEdit, &QLineEdit::returnPressed, this, &MainWindow::addTask);
    connect(completeButton, &QPushButton::clicked, this, &MainWindow::completeTop);
    connect(updateButton, &QPushButton::clicked, this, &MainWindow::updateSelected);
    connect(searchButton, &QPushButton::clicked, this, &MainWindow::searchTask);
    connect(searchEdit, &QLineEdit::returnPressed, this, &MainWindow::searchTask);

    setStyleSheet(R"(
        QMainWindow { background: #eef8ff; }
        QWidget#central { background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                          stop:0 #e8f6ff, stop:0.35 #f0eaff, stop:0.7 #e9faf0, stop:1 #fff8d6); }
        QWidget { font-family: "Segoe UI", "Helvetica Neue", Arial; font-size: 13px; color: #3f4a66; }
        QLabel { background: transparent; }
        QLabel#title { font-family: Georgia, "Times New Roman", serif; font-size: 30px;
                       font-style: italic; font-weight: bold; color: #5f7bd8; }
        QLabel#subtitle { font-size: 13px; color: #8795b8; margin-bottom: 6px; }
        QLabel#report { background: white; padding: 22px; font-size: 14px; border-radius: 18px; }

        QGroupBox { background: white; border: 2px solid #dcecf8; border-radius: 20px;
                    margin-top: 14px; padding: 18px 14px 14px 14px; font-weight: bold; }
        QGroupBox::title { subcontrol-origin: margin; left: 18px; padding: 0 8px;
                           color: #5f7bd8; background: transparent; }

        QLineEdit, QComboBox, QDateEdit { background: #f7fbff; border: 2px solid #d8e8f6;
                    border-radius: 14px; padding: 9px 12px; }
        QLineEdit:focus, QComboBox:focus, QDateEdit:focus { border: 2px solid #8dbcf2; background: white; }

        QPushButton { background: white; border: 2px solid #d6e4f5; border-radius: 14px;
                      padding: 10px 20px; font-weight: 600; color: #55648a; }
        QPushButton:hover { background: #eef6ff; border-color: #8dbcf2; color: #4a6ccc; }
        QPushButton:pressed { background: #dcebfb; }

        QPushButton#primary { color: #2f3d6b; border: none;
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #b9e2fa, stop:1 #d7c8f7); }
        QPushButton#primary:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #cbeafc, stop:1 #e2d6fa); }
        QPushButton#primary:pressed { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #a5d4f2, stop:1 #c5b3f0); }

        QPushButton#success { color: #2f5c47; border: none;
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #c2efd3, stop:1 #f1f5b6); }
        QPushButton#success:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #d3f5e0, stop:1 #f7f9c9); }
        QPushButton#success:pressed { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #aee0c2, stop:1 #e4eba0); }

        QTabWidget::pane { border: 2px solid #dcecf8; background: white; border-radius: 20px; }
        QTabBar::tab { background: transparent; padding: 10px 24px; margin-right: 4px;
                       color: #8795b8; font-weight: 700; }
        QTabBar::tab:selected { color: #5f7bd8; border-bottom: 3px solid #8dbcf2; }
        QTabBar::tab:hover:!selected { color: #5f7bd8; }

        QTableWidget { background: white; alternate-background-color: #f6fbff; border: none;
                       selection-background-color: #cfe5fb; selection-color: #2f3d6b; }
        QHeaderView::section { background: #e3f1fc; color: #4f6fb8; padding: 10px; border: none;
                               font-weight: 800; }
        QScrollBar:vertical { background: transparent; width: 10px; }
        QScrollBar::handle:vertical { background: #c9def2; border-radius: 5px; min-height: 30px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QStatusBar { background: transparent; color: #5f7bd8; font-weight: 600; }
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

    QString bannerText;
    Task top;
    if (heap.peekMin(top)) {
        bannerText = QString("Most urgent:  %1     (ID %2  |  urgency %3  |  due %4)")
            .arg(QString::fromStdString(top.title))
            .arg(top.id).arg(top.urgency).arg(prettyDate(top.deadline));
    } else {
        bannerText = "No active tasks. Add one below.";
    }
    if (topBanner->text() != bannerText) {
        topBanner->setText(bannerText);
        fadeIn(topBanner, 500);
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

    if (flashId != -1) {
        flashRow(flashId);
        flashId = -1;
    }
}

// the row of a new or updated task glows yellow, then fades to normal
void MainWindow::flashRow(int id) {
    if (flashAnim) flashAnim->stop();

    auto paint = [this, id](const QColor* c) {
        for (int r = 0; r < activeTable->rowCount(); r++) {
            if (activeTable->item(r, 0)->text().toInt() != id) continue;
            int urg = activeTable->item(r, 2)->text().toInt();
            for (int col = 0; col < activeTable->columnCount(); col++) {
                QTableWidgetItem* it = activeTable->item(r, col);
                if (!it) continue;
                if (c) it->setBackground(QBrush(*c));
                else if (col == 2) it->setBackground(urgencyColor(urg));
                else it->setBackground(QBrush());
            }
            return;
        }
    };

    flashAnim = new QVariantAnimation(this);
    flashAnim->setDuration(1800);
    flashAnim->setStartValue(QColor("#fff0a0"));
    flashAnim->setEndValue(QColor("#ffffff"));
    flashAnim->setEasingCurve(QEasingCurve::OutQuad);
    connect(flashAnim, &QVariantAnimation::valueChanged, this,
            [paint](const QVariant& v) {
                QColor c = v.value<QColor>();
                paint(&c);
            });
    connect(flashAnim, &QVariantAnimation::finished, this, [paint]() { paint(nullptr); });
    flashAnim->start(QAbstractAnimation::DeleteWhenStopped);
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
        flashId = nextId;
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
        flashId = id;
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
    flashRow(id);
    statusBar()->showMessage(
        QString("Found: %1 (urgency %2, due %3)")
            .arg(QString::fromStdString(t.title)).arg(t.urgency).arg(prettyDate(t.deadline)),
        6000);
}
