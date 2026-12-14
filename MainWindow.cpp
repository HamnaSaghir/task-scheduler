#include "MainWindow.h"
#include "FileStorage.h"

#include <QCoreApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetricsF>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLinearGradient>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QShortcut>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {

int dateToInt(const QDate& d) { return d.toString("yyyyMMdd").toInt(); }
QDate intToDate(int v) { return QDate::fromString(QString::number(v), "yyyyMMdd"); }
QString prettyDate(int v) { return intToDate(v).toString("dd MMM yyyy"); }

QColor urgencyColor(int u) {
    switch (u) {
        case 1: return QColor("#ff9c8f");
        case 2: return QColor("#ffc98a");
        case 3: return QColor("#ffeb8a");
        case 4: return QColor("#c3e8a5");
        default: return QColor("#d3dcf0");
    }
}

QTableWidgetItem* makeItem(const QString& text, bool center = true) {
    auto* item = new QTableWidgetItem(text);
    if (center) item->setTextAlignment(Qt::AlignCenter);
    return item;
}

// a small hand-drawn five point star, a little uneven so it looks doodled
void doodledStar(QPainter& p, const QPointF& c, double r, const QColor& fill,
                 const QColor& edge = QColor(20, 34, 63, 190), double rot = 0.0,
                 int alpha = 255) {
    QPainterPath path;
    for (int i = 0; i < 10; i++) {
        const double a = rot - 3.14159265 / 2.0 + i * 3.14159265 / 5.0;
        const double rr = (i % 2 == 0) ? r : r * 0.44;
        const QPointF pt(c.x() + rr * std::cos(a), c.y() + rr * std::sin(a));
        if (i == 0) path.moveTo(pt);
        else path.lineTo(pt);
    }
    path.closeSubpath();
    QColor f = fill;
    f.setAlpha(alpha);
    QColor e = edge;
    e.setAlpha(std::min(255, (int)(alpha * 0.75)));
    p.setPen(QPen(e, std::max(1.0, r * 0.12), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(f);
    p.drawPath(path);
}

QTableWidget* makeTable(const QStringList& headers) {
    auto* t = new QTableWidget(0, headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(36);
    t->setAlternatingRowColors(true);
    t->setShowGrid(true);
    t->setFrameShape(QFrame::NoFrame);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    return t;
}

// one fade tool for every panel, so the whole app moves at the same pace
void fadeIn(QWidget* w, int ms = 450, int delay = 0) {
    // A fading panel inside another fading panel makes Qt paint the same widget twice at
    // once ("a paint device can only be painted by one painter"), which is what froze the
    // tabs. So skip a fade when one is already running above or below this widget.
    for (QWidget* p = w->parentWidget(); p; p = p->parentWidget())
        if (p->graphicsEffect()) return;
    for (QWidget* c : w->findChildren<QWidget*>())
        if (c->graphicsEffect()) return;

    auto* fx = qobject_cast<QGraphicsOpacityEffect*>(w->graphicsEffect());
    if (!fx) {
        fx = new QGraphicsOpacityEffect(w);
        w->setGraphicsEffect(fx);
    }
    QPointer<QGraphicsOpacityEffect> guard(fx);
    auto* a = new QPropertyAnimation(fx, "opacity", fx);
    a->setDuration(ms);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);

    // when the fade is done, take the effect off again so the panel paints normally
    QObject::connect(a, &QPropertyAnimation::finished, w, [w, guard]() {
        QTimer::singleShot(0, w, [w, guard]() {
            if (guard && w->graphicsEffect() == guard.data()) w->setGraphicsEffect(nullptr);
        });
    });

    if (delay > 0) {
        QTimer::singleShot(delay, a, [a]() { a->start(QAbstractAnimation::DeleteWhenStopped); });
    } else {
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

// Desktop wallpaper: blue sky, drifting clouds, a breathing sun, swaying grass,
// and a hard offset shadow behind the main window frame.
class Wallpaper : public QWidget {
public:
    QWidget* frame = nullptr;
    explicit Wallpaper(QWidget* parent = nullptr) : QWidget(parent) {
        cloudsX = {0.04, 0.30, 0.58, 0.86};
        auto* t = new QTimer(this);
        t->setInterval(33);
        connect(t, &QTimer::timeout, this, [this]() {
            time += 0.033;
            for (int i = 0; i < (int)cloudsX.size(); i++) {
                cloudsX[i] += 0.004 + 0.0015 * i;
                if (cloudsX[i] > 1.25) cloudsX[i] -= 1.5;
            }
            if (frame) update(QRegion(rect()).subtracted(QRegion(frame->geometry())));
            else update();
        });
        t->start();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double W = width(), H = height();

        QLinearGradient sky(0, 0, 0, H);
        sky.setColorAt(0.0, QColor("#3f8cf0"));
        sky.setColorAt(0.55, QColor("#9ccbff"));
        sky.setColorAt(0.84, QColor("#d8d6ff"));   // soft lavender haze
        sky.setColorAt(1.0, QColor("#fdeaf3"));    // warm pink near the hill
        p.fillRect(rect(), sky);

        // sun: soft glow that breathes, and slow turning rays
        const double glow = 0.5 + 0.5 * std::sin(time * 0.9);
        const QPointF sun(W * 0.88, H * 0.15);
        p.setPen(Qt::NoPen);
        for (int i = 3; i >= 1; i--) {
            p.setBrush(QColor(255, 246, 180, 10 + (int)(20 * glow)));
            p.drawEllipse(sun, 34 * i + glow * 5, 34 * i + glow * 5);
        }
        p.setBrush(QColor("#fff3b0"));
        p.drawEllipse(sun, 26, 26);

        QPen ray(QColor(255, 249, 205, 210), 3, Qt::SolidLine, Qt::RoundCap);
        p.setPen(ray);
        for (int i = 0; i < 8; i++) {
            const double a = time * 0.25 + i * 3.14159265 / 4.0;
            const double r0 = 34 + 3 * glow;
            const double r1 = r0 + 10 + 5 * glow;
            p.drawLine(QPointF(sun.x() + r0 * std::cos(a), sun.y() + r0 * std::sin(a)),
                       QPointF(sun.x() + r1 * std::cos(a), sun.y() + r1 * std::sin(a)));
        }

        // drifting clouds
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 212));
        auto cloud = [&](double x, double y, double s) {
            p.drawEllipse(QPointF(x, y), 62 * s, 22 * s);
            p.drawEllipse(QPointF(x + 46 * s, y - 14 * s), 42 * s, 24 * s);
            p.drawEllipse(QPointF(x - 44 * s, y - 8 * s), 36 * s, 18 * s);
        };
        cloud(W * cloudsX[0], H * 0.18, 1.0);
        cloud(W * cloudsX[1], H * 0.09, 1.3);
        cloud(W * cloudsX[2], H * 0.30, 0.8);
        cloud(W * cloudsX[3], H * 0.22, 1.1);

        // yellow doodle stars twinkle along the sky border, with a few pink and lavender ones
        const QColor starTone[3] = {QColor("#ffe27a"), QColor("#f9c0dd"), QColor("#cdbdf5")};
        const double sx[7] = {0.06, 0.17, 0.29, 0.47, 0.62, 0.78, 0.93};
        const double sy[7] = {0.013, 0.021, 0.010, 0.018, 0.012, 0.020, 0.011};
        for (int i = 0; i < 7; i++) {
            const double tw = 0.55 + 0.45 * std::sin(time * 1.2 + i * 1.1);
            doodledStar(p, QPointF(W * sx[i], H * sy[i] + 2), 3.6 + 1.6 * tw,
                        starTone[i % 3], QColor(255, 255, 255, 120), 0.3 * i,
                        140 + (int)(100 * tw));
        }

        QPainterPath hill;
        hill.moveTo(0, H * 0.80);
        hill.quadTo(W * 0.30, H * 0.62, W * 0.62, H * 0.78);
        hill.quadTo(W * 0.85, H * 0.88, W, H * 0.74);
        hill.lineTo(W, H);
        hill.lineTo(0, H);
        hill.closeSubpath();
        QLinearGradient grass(0, H * 0.6, 0, H);
        grass.setColorAt(0.0, QColor("#7cc34a"));
        grass.setColorAt(1.0, QColor("#3d8f2c"));
        p.fillPath(hill, grass);

        // grass blades bend in the wind
        p.setPen(QPen(QColor("#2f7a22"), 2.0, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 26; i++) {
            const double bx = W * (i / 26.0) + 12;
            const double by = H * (0.87 + 0.015 * std::sin(i * 1.7));
            const double sway = 6.0 * std::sin(time * 1.6 + i * 0.7);
            const double tall = 12.0 + 5.0 * std::sin(i * 2.1);
            p.drawLine(QPointF(bx, by), QPointF(bx + sway, by - tall));
        }

        // small pollen dots that float slowly over the hill
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 10; i++) {
            const double px = W * std::fmod(i * 0.137 + time * 0.010, 1.0);
            const double py = H * (0.90 - 0.30 * std::fmod(i * 0.211 + time * 0.018, 1.0));
            const int alpha = 90 + (int)(60 * (0.5 + 0.5 * std::sin(time * 2.0 + i)));
            p.setBrush(QColor(255, 255, 255, alpha));
            p.drawEllipse(QPointF(px, py), 2.2, 2.2);
        }

        // frame shadow, it breathes with the sun
        if (frame) {
            const int b = 9 + (int)(3.0 * glow);
            p.setBrush(QColor(15, 25, 55, 215));
            p.drawRoundedRect(frame->geometry().translated(b, b), 10, 10);
        }
    }

private:
    double time = 0.0;
    std::vector<double> cloudsX;
};

// Custom title bar: drag to move the window, double click to maximize.
class TitleBar : public QFrame {
public:
    explicit TitleBar(QWidget* parent = nullptr) : QFrame(parent) {}

protected:
    void paintEvent(QPaintEvent* e) override {
        QFrame::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double W = width();
        const QColor edge(20, 34, 63, 165);
        doodledStar(p, QPointF(W * 0.30, 16), 6.0, QColor("#ffe27a"), edge, 0.2, 220);
        doodledStar(p, QPointF(W * 0.36, 31), 4.0, QColor("#f9c0dd"), edge, -0.4, 210);
        doodledStar(p, QPointF(W * 0.68, 14), 5.0, QColor("#cdbdf5"), edge, 0.5, 215);
        doodledStar(p, QPointF(W * 0.74, 32), 4.2, QColor("#ffe27a"), edge, 0.9, 200);
    }

    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && !window()->isMaximized()) {
            if (QWindow* h = window()->windowHandle()) h->startSystemMove();
        }
        QFrame::mousePressEvent(e);
    }
    void mouseDoubleClickEvent(QMouseEvent*) override {
        if (window()->isMaximized()) window()->showNormal();
        else window()->showMaximized();
    }
};

// A focused panel that keeps a few doodle stars in its corners.
class StarFrame : public QFrame {
public:
    explicit StarFrame(QWidget* parent = nullptr) : QFrame(parent) {}

protected:
    void paintEvent(QPaintEvent* e) override {
        QFrame::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double W = width(), H = height();
        const QColor edge(20, 34, 63, 170);
        doodledStar(p, QPointF(W - 24, 22), 8.0, QColor("#ffe27a"), edge, 0.3, 235);
        doodledStar(p, QPointF(W - 44, H - 18), 5.0, QColor("#cdbdf5"), edge, 0.7, 220);
        doodledStar(p, QPointF(20, H - 18), 5.5, QColor("#f9c0dd"), edge, -0.3, 220);
    }
};

// The mascot. A line-art cat that gets rounder as more tasks pile up.
// It bobs, wags, blinks, twitches an ear, floats hearts and now and then says meow.
class CatWidget : public QWidget {
public:
    explicit CatWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumSize(170, 150);
        auto* a = new QVariantAnimation(this);
        a->setStartValue(0.0);
        a->setEndValue(6.2831853);
        a->setDuration(2600);
        a->setLoopCount(-1);
        connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            phase = v.toDouble();
        });
        a->start();

        // hearts and the meow bubble have their own gentle clock
        auto* t = new QTimer(this);
        t->setInterval(40);
        connect(t, &QTimer::timeout, this, [this]() {
            life += 0.04;
            for (Heart& h : hearts) {
                h.y -= h.vy;
                h.age += 0.016;
                h.x += 0.35 * std::sin(h.age * 6.0);
            }
            hearts.erase(std::remove_if(hearts.begin(), hearts.end(),
                                        [](const Heart& h) { return h.age > 1.0; }),
                         hearts.end());
            update();
        });
        t->start();
    }

    void setWeight(double w) {
        weight = std::max(0.0, std::min(1.0, w));
        update();
    }

    // happy burst of hearts, used when a task comes in or is finished
    void cheer() {
        for (int i = 0; i < 6; i++) {
            Heart h;
            h.x = width() / 2.0 + (i - 2.5) * 8.0;
            h.y = height() * 0.34;
            h.vy = 0.5 + 0.25 * (i % 3);
            h.size = 4.0 + (i % 3) * 1.6;
            h.age = -0.05 * i;
            h.tone = i % 3;
            hearts.push_back(h);
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        const double W = width(), H = height();
        const double breathe = 1.0 + 0.02 * std::sin(phase);
        const double bob = 2.0 * std::sin(phase * 0.9);
        const double cx = W / 2.0;
        const double ground = H * 0.90 + bob;
        const QColor ink("#14223f");
        const QColor fur("#fffdf7");

        // two tiny clouds drift inside the cat box
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 120));
        for (int i = 0; i < 2; i++) {
            const double cxp = W * std::fmod(0.15 + i * 0.55 + life * 0.02, 1.0);
            const double cyp = 18 + i * 22;
            p.drawEllipse(QPointF(cxp, cyp), 22, 9);
            p.drawEllipse(QPointF(cxp + 14, cyp - 5), 14, 8);
        }

        const double bw = W * (0.34 + 0.18 * weight);
        const double bh = H * (0.28 + 0.14 * weight) * breathe;
        const QRectF bodyR(cx - bw / 2.0, ground - bh, bw, bh);

        // ground shadow
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 34, 63, 45));
        p.drawEllipse(QPointF(cx, ground + 2), bw * 0.58, H * 0.03);

        // tail (wags)
        const double wag = std::sin(phase * 2.0) * bh * 0.18;
        const QPointF t0(bodyR.right() - bw * 0.05, ground - bh * 0.30);
        QPainterPath tail;
        tail.moveTo(t0);
        tail.cubicTo(QPointF(t0.x() + bw * 0.30, t0.y() + bh * 0.05),
                     QPointF(t0.x() + bw * 0.32, t0.y() - bh * 0.50 + wag),
                     QPointF(t0.x() + bw * 0.12, t0.y() - bh * 0.62 + wag));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(ink, 10, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(tail);
        p.setPen(QPen(fur, 5, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(tail);

        // body
        QPainterPath bodyPath;
        bodyPath.addEllipse(bodyR);
        p.setPen(QPen(ink, 3));
        p.setBrush(fur);
        p.drawPath(bodyPath);

        // black patches on the body
        p.save();
        p.setClipPath(bodyPath);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawEllipse(QPointF(bodyR.left() + bw * 0.30, bodyR.top() + bh * 0.50), bw * 0.20, bh * 0.30);
        p.drawEllipse(QPointF(bodyR.right() - bw * 0.10, bodyR.bottom() - bh * 0.05), bw * 0.20, bh * 0.28);
        p.restore();

        // paws
        p.setPen(QPen(ink, 2.5));
        p.setBrush(fur);
        p.drawEllipse(QPointF(cx - bw * 0.18, ground - 2), bw * 0.10, bh * 0.09);
        p.drawEllipse(QPointF(cx + bw * 0.18, ground - 2), bw * 0.10, bh * 0.09);

        // ears and head
        const double hr = H * 0.15;
        const QPointF hc(cx - bw * 0.08, bodyR.top() + hr * 0.15);
        const double twitch = 0.16 * std::sin(phase * 3.0 + 1.0);

        QPolygonF earL;
        earL << QPointF(hc.x() - hr * 1.00, hc.y() - hr * 0.15)
             << QPointF(hc.x() - hr * 0.80, hc.y() - hr * (1.30 + twitch))
             << QPointF(hc.x() - hr * 0.10, hc.y() - hr * 0.80);
        QPolygonF earR;
        earR << QPointF(hc.x() + hr * 1.00, hc.y() - hr * 0.15)
             << QPointF(hc.x() + hr * 0.80, hc.y() - hr * (1.30 - twitch))
             << QPointF(hc.x() + hr * 0.10, hc.y() - hr * 0.80);
        p.setPen(QPen(ink, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(ink);
        p.drawPolygon(earL);
        p.setBrush(fur);
        p.drawPolygon(earR);

        p.setBrush(fur);
        p.drawEllipse(hc, hr * 1.15, hr);

        QPainterPath headPath;
        headPath.addEllipse(hc, hr * 1.15, hr);
        p.save();
        p.setClipPath(headPath);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawEllipse(QPointF(hc.x() - hr * 0.85, hc.y() - hr * 0.55), hr * 0.55, hr * 0.45);
        p.restore();

        // eyes (blink once per cycle)
        const bool blinking = std::fmod(phase, 6.2831853) > 6.05;
        const double ex = hr * 0.42;
        const double ey = hc.y() + hr * 0.05;
        if (blinking) {
            p.setPen(QPen(ink, 2.5, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(hc.x() - ex - 4, ey), QPointF(hc.x() - ex + 4, ey));
            p.drawLine(QPointF(hc.x() + ex - 4, ey), QPointF(hc.x() + ex + 4, ey));
        } else {
            p.setPen(Qt::NoPen);
            p.setBrush(ink);
            p.drawEllipse(QPointF(hc.x() - ex, ey), 3.2, 3.8);
            p.drawEllipse(QPointF(hc.x() + ex, ey), 3.2, 3.8);
        }

        // nose, mouth, cheeks
        const QPointF nose(hc.x(), hc.y() + hr * 0.30);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#f08aa0"));
        p.drawEllipse(nose, 3.0, 2.2);

        QPainterPath mouth;
        mouth.moveTo(nose.x() - hr * 0.28, nose.y() + hr * 0.22);
        mouth.quadTo(nose.x() - hr * 0.12, nose.y() + hr * 0.38, nose.x(), nose.y() + hr * 0.18);
        mouth.quadTo(nose.x() + hr * 0.12, nose.y() + hr * 0.38, nose.x() + hr * 0.28, nose.y() + hr * 0.22);
        p.setPen(QPen(ink, 2, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(mouth);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(240, 138, 160, 90));
        p.drawEllipse(QPointF(hc.x() - hr * 0.80, hc.y() + hr * 0.32), hr * 0.20, hr * 0.13);
        p.drawEllipse(QPointF(hc.x() + hr * 0.80, hc.y() + hr * 0.32), hr * 0.20, hr * 0.13);

        // whiskers
        p.setPen(QPen(ink, 1.4));
        for (int i = -1; i <= 1; i++) {
            p.drawLine(QPointF(hc.x() - hr * 1.05, hc.y() + hr * 0.30 + i * hr * 0.12),
                       QPointF(hc.x() - hr * 1.55, hc.y() + hr * 0.22 + i * hr * 0.22));
            p.drawLine(QPointF(hc.x() + hr * 1.05, hc.y() + hr * 0.30 + i * hr * 0.12),
                       QPointF(hc.x() + hr * 1.55, hc.y() + hr * 0.22 + i * hr * 0.22));
        }

        // floating hearts, they rise and fade
        p.setPen(Qt::NoPen);
        for (const Heart& h : hearts) {
            if (h.age < 0.0 || h.age > 1.0) continue;
            const int alpha = (int)(230 * (1.0 - h.age));
            QPainterPath hp;
            const double s = h.size;
            hp.moveTo(h.x, h.y + s * 0.9);
            hp.cubicTo(h.x - s * 1.7, h.y - s * 0.4, h.x - s * 0.6, h.y - s * 1.6, h.x, h.y - s * 0.4);
            hp.cubicTo(h.x + s * 0.6, h.y - s * 1.6, h.x + s * 1.7, h.y - s * 0.4, h.x, h.y + s * 0.9);
            const QColor tone = h.tone == 0 ? QColor(242, 140, 150)
                              : h.tone == 1 ? QColor(176, 148, 226)
                                            : QColor(246, 172, 190);
            QColor c = tone;
            c.setAlpha(alpha);
            p.setBrush(c);
            p.drawPath(hp);
        }

        // little yellow doodle stars twinkle around the cat, with a pink and a lavender one
        const QPointF starAt[5] = {
            QPointF(hc.x() - hr * 2.15, hc.y() - hr * 1.15),
            QPointF(hc.x() + hr * 2.20, hc.y() - hr * 0.35),
            QPointF(hc.x() - hr * 1.95, hc.y() + hr * 0.95),
            QPointF(hc.x() + hr * 1.70, hc.y() + hr * 1.20),
            QPointF(cx, bodyR.top() - hr * 0.75),
        };
        const QColor starTone[3] = {QColor("#ffe27a"), QColor("#f9c0dd"), QColor("#cdbdf5")};
        for (int i = 0; i < 5; i++) {
            const double tw = 0.5 + 0.5 * std::sin(phase * 1.6 + i * 1.3);
            doodledStar(p, starAt[i], 3.2 + 2.4 * tw, starTone[i % 3],
                        QColor(20, 34, 63, 150), 0.4 * i, 120 + (int)(120 * tw));
        }

        // the cat says meow now and then
        if (std::fmod(life, 9.0) < 2.6) {
            const QString text = "meow!";
            QFont f = font();
            f.setBold(true);
            f.setPointSize(9);
            p.setFont(f);
            QFontMetricsF fm(f);
            const double bw2 = fm.horizontalAdvance(text) + 16;
            const QRectF box(hc.x() + hr * 1.2, hc.y() - hr * 1.9, bw2, 22);
            p.setPen(QPen(QColor("#b9a4e8"), 2));
            p.setBrush(QColor("#ffeef6"));
            p.drawRoundedRect(box, 9, 9);
            p.setPen(QPen(QColor("#b9a4e8"), 2));
            QPolygonF tailTip;
            tailTip << QPointF(box.left() + 6, box.bottom() - 1)
                    << QPointF(box.left() + 2, box.bottom() + 8)
                    << QPointF(box.left() + 18, box.bottom() - 1);
            p.drawPolygon(tailTip);
            p.setPen(ink);
            p.drawText(box, Qt::AlignCenter, text);
        }
    }

private:
    struct Heart {
        double x = 0.0, y = 0.0, vy = 0.6, size = 4.0, age = 0.0;
        int tone = 0;
    };
    double weight = 0.0;
    double phase = 0.0;
    double life = 0.0;
    std::vector<Heart> hearts;
};

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    QString dir = QCoreApplication::applicationDirPath();
    taskFile = dir + "/tasks.txt";
    logFile = dir + "/completed.txt";

    buildUi();
    loadData();
    refresh();

    // the whole window blooms in
    setWindowOpacity(0.0);
    auto* a = new QPropertyAnimation(this, "windowOpacity", this);
    a->setDuration(600);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::buildUi() {
    setWindowTitle("Task & Deadline Scheduler");
    setWindowFlag(Qt::FramelessWindowHint, true);
    resize(1060, 740);
    setMinimumSize(920, 640);

    // wallpaper + the big window frame on top of it
    auto* wall = new Wallpaper;
    auto* wallLayout = new QVBoxLayout(wall);
    wallLayout->setContentsMargins(26, 26, 38, 40);
    auto* win = new QFrame;
    win->setObjectName("win");
    wall->frame = win;
    wallLayout->addWidget(win);

    auto* winLayout = new QVBoxLayout(win);
    winLayout->setContentsMargins(0, 0, 0, 0);
    winLayout->setSpacing(0);

    // title bar with the three round buttons
    auto* bar = new TitleBar;
    bar->setObjectName("bar");
    bar->setFixedHeight(46);
    auto* barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(14, 0, 14, 0);
    barLayout->setSpacing(8);

    auto makeWinDot = [](const char* name) {
        auto* b = new QPushButton;
        b->setObjectName(name);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    };
    QPushButton* red = makeWinDot("winR");
    QPushButton* yellow = makeWinDot("winY");
    QPushButton* green = makeWinDot("winG");
    connect(red, &QPushButton::clicked, this, &QWidget::close);
    connect(yellow, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(green, &QPushButton::clicked, this, [this]() {
        if (isMaximized()) showNormal();
        else showMaximized();
    });

    auto* barTitle = new QLabel("MY TASKS");
    barTitle->setObjectName("barTitle");
    QFont bf = barTitle->font();
    bf.setLetterSpacing(QFont::AbsoluteSpacing, 4);
    barTitle->setFont(bf);

    barLayout->addWidget(red);
    barLayout->addWidget(yellow);
    barLayout->addWidget(green);
    barLayout->addStretch();
    barLayout->addWidget(barTitle);
    barLayout->addStretch();
    barLayout->addSpacing(64);
    winLayout->addWidget(bar);

    // body: sidebar on the left, main column on the right
    auto* body = new QWidget;
    body->setObjectName("body");
    auto* bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(18, 16, 18, 18);
    bodyLayout->setSpacing(18);
    winLayout->addWidget(body, 1);

    // ----- sidebar -----
    auto* side = new QFrame;
    side->setObjectName("side");
    side->setFixedWidth(250);
    auto* sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(12, 12, 12, 12);
    sideLayout->setSpacing(8);

    auto* catBox = new QFrame;
    catBox->setObjectName("catbox");
    catBox->setFixedHeight(190);
    auto* catLayout = new QVBoxLayout(catBox);
    catLayout->setContentsMargins(0, 0, 0, 0);
    cat = new CatWidget;
    catLayout->addWidget(cat);
    sideLayout->addWidget(catBox);

    moodLabel = new QLabel;
    moodLabel->setObjectName("mood");
    moodLabel->setAlignment(Qt::AlignCenter);
    moodLabel->setWordWrap(true);
    sideLayout->addWidget(moodLabel);

    auto* gaugeCap = new QLabel("WORKLOAD");
    gaugeCap->setObjectName("cap");
    gauge = new QProgressBar;
    gauge->setRange(0, 100);
    gauge->setTextVisible(false);
    gauge->setFixedHeight(18);
    sideLayout->addWidget(gaugeCap);
    sideLayout->addWidget(gauge);

    auto* infoCap = new QLabel("INFO");
    infoCap->setObjectName("cap");
    infoLabel = new QLabel;
    infoLabel->setObjectName("info");
    infoLabel->setTextFormat(Qt::RichText);
    sideLayout->addWidget(infoCap);
    sideLayout->addWidget(infoLabel);

    auto* findCap = new QLabel("FIND TASK BY ID");
    findCap->setObjectName("cap");
    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText("task id");
    searchButton = new QPushButton("Search");
    searchButton->setCursor(Qt::PointingHandCursor);
    sideLayout->addWidget(findCap);
    sideLayout->addWidget(searchEdit);
    sideLayout->addWidget(searchButton);
    sideLayout->addStretch();

    auto* foot = new QLabel("~ min-heap + hash map ~");
    foot->setObjectName("foot");
    foot->setAlignment(Qt::AlignCenter);
    sideLayout->addWidget(foot);

    bodyLayout->addWidget(side);

    // ----- main column -----
    auto* mainCol = new QVBoxLayout;
    mainCol->setSpacing(14);
    bodyLayout->addLayout(mainCol, 1);

    // hero box (the "most urgent" panel), like a small window inside the window
    auto* hero = new StarFrame;
    hero->setObjectName("hero");
    auto* heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(14, 10, 14, 14);
    heroLayout->setSpacing(8);

    auto* heroBar = new QHBoxLayout;
    heroBar->setSpacing(6);
    auto addDot = [&](const char* name) {
        auto* d = new QLabel;
        d->setObjectName(name);
        d->setFixedSize(14, 14);
        heroBar->addWidget(d);
    };
    addDot("dotR");
    addDot("dotY");
    addDot("dotG");
    heroBar->addSpacing(8);
    auto* heroTitle = new QLabel("NEXT_UP.EXE");
    heroTitle->setObjectName("heroTitle");
    QFont hf = heroTitle->font();
    hf.setLetterSpacing(QFont::AbsoluteSpacing, 2);
    heroTitle->setFont(hf);
    auto* cursor = new QLabel("_");
    cursor->setObjectName("heroTitle");
    heroBar->addWidget(heroTitle);
    heroBar->addWidget(cursor);
    heroBar->addStretch();

    topBanner = new QLabel;
    topBanner->setObjectName("banner");
    topBanner->setWordWrap(true);
    topBanner->setTextFormat(Qt::RichText);
    heroLayout->addLayout(heroBar);
    heroLayout->addWidget(topBanner);
    mainCol->addWidget(hero);

    // blinking cursor
    auto* blink = new QTimer(this);
    blink->setInterval(550);
    connect(blink, &QTimer::timeout, this, [cursor]() { cursor->setVisible(!cursor->isVisible()); });
    blink->start();

    // new task panel
    auto* formBox = new QGroupBox("new_task.txt");
    auto* formLayout = new QHBoxLayout(formBox);
    formLayout->setSpacing(10);
    titleEdit = new QLineEdit;
    titleEdit->setPlaceholderText("what needs to be done?");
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
    addButton = new QPushButton("+ Add task");
    addButton->setObjectName("primary");
    addButton->setCursor(Qt::PointingHandCursor);
    formLayout->addWidget(titleEdit, 1);
    formLayout->addWidget(urgencyBox);
    formLayout->addWidget(deadlineEdit);
    formLayout->addWidget(addButton);
    mainCol->addWidget(formBox);

    // action buttons
    auto* actionLayout = new QHBoxLayout;
    actionLayout->setSpacing(10);
    completeButton = new QPushButton(QString::fromUtf8("\xE2\x9C\x93  Complete top task"));
    completeButton->setObjectName("success");
    completeButton->setCursor(Qt::PointingHandCursor);
    updateButton = new QPushButton("Update selected");
    updateButton->setCursor(Qt::PointingHandCursor);
    deleteButton = new QPushButton("Delete selected");
    deleteButton->setObjectName("danger");
    deleteButton->setCursor(Qt::PointingHandCursor);
    resetButton = new QPushButton("Reset records");
    resetButton->setObjectName("danger");
    resetButton->setCursor(Qt::PointingHandCursor);
    actionLayout->addWidget(completeButton);
    actionLayout->addWidget(updateButton);
    actionLayout->addWidget(deleteButton);
    actionLayout->addStretch();
    actionLayout->addWidget(resetButton);
    mainCol->addLayout(actionLayout);

    // tabs that look like little files
    auto* tabs = new QTabWidget;
    activeTable = makeTable({"ID", "Title", "Urgency", "Deadline"});
    doneTable = makeTable({"ID", "Title", "Urgency", "Deadline", "Completed at"});
    reportLabel = new QLabel;
    reportLabel->setObjectName("report");
    reportLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    reportLabel->setTextFormat(Qt::RichText);
    tabs->addTab(activeTable, "tasks.txt");
    tabs->addTab(doneTable, "done.txt");
    tabs->addTab(reportLabel, "report.txt");
    mainCol->addWidget(tabs, 1);

    connect(tabs, &QTabWidget::currentChanged, this, [tabs](int i) {
        if (QWidget* page = tabs->widget(i)) fadeIn(page, 300);
    });

    setCentralWidget(wall);

    // the panels step in one after the other, shortly after the window opens
    QTimer::singleShot(280, this, [side]() { fadeIn(side, 420); });
    QTimer::singleShot(360, this, [hero]() { fadeIn(hero, 420); });
    QTimer::singleShot(440, this, [formBox]() { fadeIn(formBox, 420); });
    QTimer::singleShot(520, this, [tabs]() { fadeIn(tabs, 420); });

    connect(addButton, &QPushButton::clicked, this, &MainWindow::addTask);
    connect(titleEdit, &QLineEdit::returnPressed, this, &MainWindow::addTask);
    connect(completeButton, &QPushButton::clicked, this, &MainWindow::completeTop);
    connect(updateButton, &QPushButton::clicked, this, &MainWindow::updateSelected);
    connect(deleteButton, &QPushButton::clicked, this, &MainWindow::deleteSelected);
    connect(resetButton, &QPushButton::clicked, this, &MainWindow::resetRecords);
    connect(searchButton, &QPushButton::clicked, this, &MainWindow::searchTask);
    connect(searchEdit, &QLineEdit::returnPressed, this, &MainWindow::searchTask);

    auto* delKey = new QShortcut(QKeySequence::Delete, activeTable);
    delKey->setContext(Qt::WidgetShortcut);
    connect(delKey, &QShortcut::activated, this, &MainWindow::deleteSelected);

    setStyleSheet(R"CSS(
        QMainWindow { background: #3d8f2c; }
        QWidget { font-family: "Consolas", "Courier New", "Menlo", monospace; font-size: 13px; color: #14223f; }
        QLabel { background: transparent; }
        QDialog, QMessageBox { background: #f8f5ec; }

        QFrame#win { background: #f8f5ec; border: 4px solid #2f62b0; border-radius: 10px; }
        QFrame#bar { background: white; border: none; border-bottom: 3px solid #2f62b0;
                     border-top-left-radius: 5px; border-top-right-radius: 5px; }
        QLabel#barTitle { font-size: 20px; font-weight: bold; color: #2f62b0; }
        QWidget#body { background: transparent; }

        QPushButton#winR, QPushButton#winY, QPushButton#winG {
            border: 2px solid #14223f; border-radius: 8px; padding: 0;
            min-width: 16px; max-width: 16px; min-height: 16px; max-height: 16px; }
        QPushButton#winR { background: #ff5f57; }
        QPushButton#winY { background: #febc2e; }
        QPushButton#winG { background: #28c840; }
        QPushButton#winR:hover { background: #ff8c85; }
        QPushButton#winY:hover { background: #ffd36b; }
        QPushButton#winG:hover { background: #6ae07f; }

        QFrame#side { background: white; border: 3px solid #2f62b0; border-radius: 8px; }
        QFrame#catbox { background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #cfe3ff, stop:1 #f6e8ff);
                        border: 2px solid #b9a4e8; border-radius: 6px; }
        QLabel#mood { font-size: 12px; font-weight: bold; color: #6a5aa8; }
        QLabel#cap { font-size: 11px; font-weight: bold; color: #2f62b0; border-bottom: 2px solid #2f62b0;
                     padding-bottom: 2px; margin-top: 6px; }
        QLabel#info { font-size: 12px; }
        QLabel#foot { font-size: 11px; color: #7a8bb0; }

        QProgressBar { background: #f6f4ee; border: 2px solid #14223f; border-radius: 9px; }
        QProgressBar::chunk { background: #14223f; border-radius: 6px; margin: 2px; }

        QFrame#hero { background: #2f62b0; border: 3px solid #14223f; border-radius: 14px; }
        QLabel#heroTitle { color: white; font-weight: bold; font-size: 12px; }
        QLabel#banner { color: white; font-weight: bold; font-size: 14px; }
        QLabel#dotR { background: #ff5f57; border: 2px solid #14223f; border-radius: 7px; }
        QLabel#dotY { background: #febc2e; border: 2px solid #14223f; border-radius: 7px; }
        QLabel#dotG { background: #28c840; border: 2px solid #14223f; border-radius: 7px; }

        QGroupBox { background: white; border: 2px solid #2f62b0; border-radius: 6px;
                    margin-top: 12px; padding: 14px 10px 10px 10px; font-weight: bold; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px;
                           background: #f8f5ec; color: #2f62b0; }

        QLineEdit, QComboBox, QDateEdit { background: #fffefb; border: 2px solid #14223f;
                    border-radius: 4px; padding: 6px 8px; selection-background-color: #bcd4ff; }
        QLineEdit:focus, QComboBox:focus, QDateEdit:focus { border: 2px solid #2f62b0; background: #eef5ff; }

        QPushButton { background: #f4efe0; border: 2px solid #14223f; border-bottom: 4px solid #14223f;
                      border-right: 4px solid #14223f; border-radius: 6px; padding: 7px 16px;
                      font-weight: bold; color: #14223f; }
        QPushButton:hover { background: #fff7cc; }
        QPushButton:pressed { background: #ffe9a8; border-bottom: 2px solid #14223f;
                              border-right: 2px solid #14223f; padding-top: 9px; padding-left: 18px; }
        QPushButton#primary { background: #6a5aa8; color: white; }
        QPushButton#primary:hover { background: #8272c2; }
        QPushButton#primary:pressed { background: #59498f; }
        QPushButton#success { background: #9be06f; }
        QPushButton#success:hover { background: #b4ea91; }
        QPushButton#danger { background: #ff9c8f; }
        QPushButton#danger:hover { background: #ffb8ae; }

        QTabWidget::pane { border: 2px solid #2f62b0; background: white; top: -2px; }
        QTabBar::tab { background: #e9e5d8; border: 2px solid #2f62b0; border-bottom: none;
                       border-top-left-radius: 8px; border-top-right-radius: 8px;
                       padding: 7px 20px; margin-right: 4px; font-weight: bold; color: #6b7694; }
        QTabBar::tab:selected { background: white; color: #2f62b0; }
        QTabBar::tab:hover:!selected { background: #fff7cc; color: #2f62b0; }

        QTableWidget { background: white; alternate-background-color: #f3f7ff; border: none;
                       gridline-color: #dbe6f8; selection-background-color: #bcd4ff;
                       selection-color: #14223f; }
        QHeaderView::section { background: #eef3fb; color: #2f62b0; padding: 8px; border: none;
                               border-bottom: 2px solid #2f62b0; font-weight: bold; }
        QLabel#report { background: white; padding: 18px; font-size: 14px; }

        QScrollBar:vertical { background: #f3f7ff; width: 12px; }
        QScrollBar::handle:vertical { background: #2f62b0; border-radius: 4px; min-height: 30px; margin: 2px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }

        QStatusBar { background: transparent; color: white; font-weight: bold; }
        QStatusBar QLabel { color: white; }
    )CSS");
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

    // most urgent task banner
    QString bannerText;
    Task top;
    if (heap.peekMin(top)) {
        bannerText = QString("<span style='font-size:22px;'>%1</span><br>"
                             "<span style='font-size:12px;'>ID %2 | urgency %3 | due %4</span>")
                         .arg(QString::fromStdString(top.title).toHtmlEscaped(),
                              QString::number(top.id), QString::number(top.urgency),
                              prettyDate(top.deadline));
    } else {
        bannerText = "No active tasks yet. Add one below!";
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

    // sidebar: the cat gets rounder as the heap fills up
    int n = heap.size();
    double ratio = std::min(1.0, n / 10.0);
    static_cast<CatWidget*>(cat)->setWeight(ratio);

    // a new task makes the cat send up a few hearts
    static int lastActive = -1;
    if (lastActive >= 0 && n > lastActive)
        static_cast<CatWidget*>(cat)->cheer();
    lastActive = n;

    int target = (int)std::round(ratio * 100);
    if (gauge->value() != target) {
        auto* ga = new QPropertyAnimation(gauge, "value", gauge);
        ga->setDuration(500);
        ga->setStartValue(gauge->value());
        ga->setEndValue(target);
        ga->setEasingCurve(QEasingCurve::OutCubic);
        ga->start(QAbstractAnimation::DeleteWhenStopped);
    }

    QString moodText;
    if (ratio < 0.34) moodText = "light as a feather (=^.^=)";
    else if (ratio < 0.67) moodText = "nicely balanced (=^.^=)";
    else moodText = "so many tasks... (=;.;=)";
    if (moodLabel->text() != moodText) {
        moodLabel->setText(moodText);
        fadeIn(moodLabel, 320);
    }

    int treeHeight = n > 0 ? (int)std::floor(std::log2((double)n)) + 1 : 0;
    infoLabel->setText(
        QString("<table cellspacing='3'>"
                "<tr><td>active</td><td><b>%1</b></td></tr>"
                "<tr><td>done</td><td><b>%2</b></td></tr>"
                "<tr><td>workload</td><td><b>%3</b> %</td></tr>"
                "<tr><td>heap height</td><td><b>%4</b></td></tr>"
                "<tr><td>next id</td><td><b>%5</b></td></tr>"
                "</table>")
            .arg(n).arg(log.size()).arg(target).arg(treeHeight).arg(nextId));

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
    flashAnim->setStartValue(QColor("#ffe66d"));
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
    static_cast<CatWidget*>(cat)->cheer();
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

// clears the completed list and the report; active tasks are not touched
void MainWindow::resetRecords() {
    if (log.empty()) {
        QMessageBox::information(this, "Nothing to reset", "There are no completed records yet.");
        return;
    }
    QMessageBox::StandardButton answer = QMessageBox::question(
        this, "Reset records",
        "Delete all completed records and the report?\nYour active tasks stay as they are. "
        "This cannot be undone.",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;

    log.clear();
    nextId = 1;
    for (const Task& t : heap.getAllTasks()) nextId = std::max(nextId, t.id + 1);
    saveAll();
    refresh();
    statusBar()->showMessage("All completed records cleared", 4000);
}

void MainWindow::deleteSelected() {
    int row = activeTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "No selection", "Select a task in the table first.");
        return;
    }
    int id = activeTable->item(row, 0)->text().toInt();
    Task t;
    if (!heap.find(id, t)) return;

    QMessageBox::StandardButton answer = QMessageBox::question(
        this, "Delete task",
        QString("Delete \"%1\"?\nThis cannot be undone.").arg(QString::fromStdString(t.title)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;

    heap.remove(id);
    saveAll();
    refresh();
    statusBar()->showMessage(
        QString("Deleted: %1").arg(QString::fromStdString(t.title)), 4000);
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
