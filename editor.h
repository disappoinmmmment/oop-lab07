#pragma once
#include "scene.h"
#include <QtWidgets>
#include <optional>
#include <cmath>

class Canvas : public QWidget {
    Scene &s;
    QPointF last;
    std::optional<Snapshot> drag;
    int start = 0, cursorId = 0;
    QTransform view() const;
    void finishDrag();
    QVector<int> hits(QPointF p) const;
    QLineF line(const Arrow &a) const;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    bool focusNextPrevChild(bool next) override;

  public:
    explicit Canvas(Scene &scene);
    QLabel *hint = nullptr;
    QString tool;
    void mode(QString name);
    QPoint point(QPointF p) const { return view().map(p).toPoint(); }
    void place(QPointF p);
    void linkTo(int id);
};

// Метаданные Qt задают доступные редакторы окна свойств.
class Properties : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name WRITE rename)
    Q_PROPERTY(double x READ x WRITE setX)
    Q_PROPERTY(double y READ y WRITE setY)
    Q_PROPERTY(double width READ width WRITE setWidth)
    Q_PROPERTY(QColor color READ color WRITE setColor)
    Q_PROPERTY(bool both READ both WRITE setBoth)
    Scene &s;
    Object *obj() const;

  public:
    Properties(Scene &scene) : s(scene) {}
    QString name() const;
    void rename(QString v);
    double x() const { return obj()->rect().center().x(); }
    double y() const { return obj()->rect().center().y(); }
    double width() const { return obj()->rect().width(); }
    QColor color() const { return obj()->color(); }
    bool both() const { return s.links[s.edge].both; }
    void setX(double v) { s.move({v - x(), 0}); }
    void setY(double v) { s.move({0, v - y()}); }
    void setWidth(double v) { s.resize(v / width()); }
    void setColor(QColor v) { s.paintColor(v); }
    void setBoth(bool v) { s.links[s.edge].both = v; }
};

class Editor : public QMainWindow {
    Properties props;
    QLabel *count;
    QTableWidget *table;
    void rebuildTree();
    void sync();
    void inspect();
    void propertyChanged(int row);
    void actions();
    void open();
    void save();
    void tools(QString mode);

  public:
    Scene &s;
    Canvas *canvas;
    QTreeWidget *tree;
    explicit Editor(Scene &scene);
    void example(bool arrows);
};
