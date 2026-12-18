#pragma once
#include "objects.h"
#include <QUndoStack>
#include <QSet>

using Ids = QSet<int>;

struct Arrow final : Observer {
    int a, b;
    bool both;
    QString name;
    int start = 0, end = 0;
    Arrow(int from, int to, bool two, QString label = "Стрелка")
        : a(from), b(to), both(two), name(label) {}
    void notify(int source, QList<int> &queue) const override {
        if (start == source)
            queue.append(end);
        if (both && end == source)
            queue.append(start);
    }
    QString text() const {
        return name + "  " + QString::number(a) + (both ? " ↔ " : " → ") + QString::number(b);
    }
};

struct Snapshot {
    QJsonObject data;
    Ids selected;
    int edge;
};

class Scene : public QObject {
    Q_OBJECT
    int next = 1;
    QHash<int, Object *> byId;
    QHash<int, int> owners;
    void index(Object &p, int root);
    void restore(const Snapshot &s);
    QJsonObject part(bool selectedOnly) const;

  public:
    explicit Scene(Factory &f) : factory(f) { history.setUndoLimit(100); }
    Factory &factory;
    Storage roots;
    QList<Arrow> links;
    Ids selected;
    int edge = -1;
    QUndoStack history;

    Object *get(int id) const { return byId.value(id); }
    int root(int id) const { return owners.value(id); }
    Ids targets() const;
    void rebuild();
    void select(Ids ids, int arrow = -1);
    void all();
    int add(QString type, QPointF center);
    void group();
    void ungroup();
    void erase();
    void clear();
    void connectIds(int a, int b, bool both = false);
    void move(QPointF d);
    void resize(double k);
    void paintColor(QColor c);

    QJsonObject save() const { return part(false); }
    bool load(const QJsonObject &data, bool append = false);
    bool writeFile(QString path) const;
    bool readFile(QString path);
    QByteArray copy() const;
    bool paste(QByteArray data);
    Snapshot snapshot() const { return {save(), selected, edge}; }
    void commit(QString title, Snapshot before);
    void edit(QString title, Action change);
  signals:
    void changed();
    void selectionChanged();
};
