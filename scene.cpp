#include "scene.h"
#include <algorithm>
#include <cmath>

void Scene::index(Object &p, int top) {
    byId[p.id] = &p;
    owners[p.id] = top;
    p.observers.clear();
    if (auto *parts = p.children())
        for (auto &child : *parts)
            index(*child, top);
}

// Переподписываем стрелки после любого изменения иерархии.
// В файле храним исходные концы, а события идут через внешние группы.
void Scene::rebuild() {
    byId.clear();
    owners.clear();
    for (auto &p : roots)
        index(*p, p->id);
    for (auto &a : links) {
        a.start = root(a.a);
        a.end = root(a.b);
        if (a.start == a.end)
            continue;
        get(a.start)->observers.append(&a);
        if (a.both)
            get(a.end)->observers.append(&a);
    }
}

Ids Scene::targets() const {
    Ids result;
    for (int id : selected)
        if (root(id))
            result.insert(root(id));
    return result;
}

void Scene::select(Ids ids, int arrow) {
    selected.clear();
    for (int id : ids)
        if (get(id))
            selected.insert(id);
    edge = (selected.empty() && arrow >= 0 && arrow < links.size()) ? arrow : -1;
    emit selectionChanged();
}

void Scene::all() {
    Ids ids;
    for (auto &p : roots)
        ids.insert(p->id);
    select(ids);
}

static QPointF limit(QRectF box, QPointF d) {
    const double x = field.left() - box.left(), y = field.top() - box.top();
    return {std::clamp(d.x(), x, qMax(x, field.right() - box.right())),
            std::clamp(d.y(), y, qMax(y, field.bottom() - box.bottom()))};
}

int Scene::add(QString type, QPointF center) {
    Ptr p = factory.create(type);
    if (!p || p->children())
        return 0;
    int id = p->id = next++;
    p->name = type;
    p->move(limit(p->rect(), center - p->rect().center()));
    roots.add(std::move(p));
    selected = {id};
    edge = -1;
    rebuild();
    return id;
}

void Scene::group() {
    Ids ids = targets();
    if (ids.size() < 2)
        return;
    Ptr group = factory.create("Группа");
    group->id = next++;
    group->name = group->type;
    // Группа занимает место первого участника, сохраняя порядок соседних слоёв.
    Storage rest;
    Storage *parts = group->children();
    int groupId = group->id;
    for (auto &p : roots) {
        if (ids.contains(p->id)) {
            if (group)
                rest.add(std::move(group));
            parts->add(std::move(p));
        } else {
            rest.add(std::move(p));
        }
    }
    selected = {groupId};
    roots = std::move(rest);
    rebuild();
}

void Scene::ungroup() {
    Ids ids = targets(), after;
    if (ids.empty())
        return;
    Storage result;
    QHash<int, QList<int>> replacements;
    for (auto &p : roots) {
        if (ids.contains(p->id) && p->children()) {
            for (auto &child : *p->children()) {
                after.insert(child->id);
                replacements[p->id].append(child->id);
                result.add(std::move(child));
            }
        } else {
            if (ids.contains(p->id))
                after.insert(p->id);
            result.add(std::move(p));
        }
    }
    roots = std::move(result);
    // Если концом была сама распущенная группа, связь наследуют её участники.
    auto old = links;
    links.clear();
    rebuild();
    for (auto &a : old)
        for (int u : replacements.value(a.a, {a.a}))
            for (int v : replacements.value(a.b, {a.b})) {
                if (u == v)
                    continue;
                bool duplicate = false;
                for (auto &l : links)
                    if (l.a == u && l.b == v && l.both == a.both)
                        duplicate = true;
                if (!duplicate)
                    links.append(Arrow(u, v, a.both, a.name));
            }
    selected = after;
    rebuild();
}

void Scene::erase() {
    if (edge >= 0)
        links.removeAt(edge);
    Ids ids = targets();
    links.removeIf(
        [&](const Arrow &a) { return ids.contains(root(a.a)) || ids.contains(root(a.b)); });
    for (int i = int(roots.getCount()) - 1; i >= 0; --i)
        if (ids.contains(roots.getObject(i)->id))
            roots.remove(i);
    selected.clear();
    edge = -1;
    rebuild();
}

void Scene::clear() {
    roots = Storage();
    links.clear();
    selected.clear();
    edge = -1;
    next = 1;
    rebuild();
}

void Scene::connectIds(int a, int b, bool both) {
    if (!get(a) || !get(b) || root(a) == root(b))
        return;
    for (auto &l : links)
        if ((l.a == a && l.b == b && l.both == both) || (l.both && l.a == b && l.b == a))
            return;
    links.append(Arrow(a, b, both));
    selected.clear();
    edge = links.size() - 1;
    rebuild();
}

// Сначала определяем всех подписчиков. Общая цель двух путей движется один раз.
void Scene::move(QPointF delta) {
    QList<Ids> batches;
    for (int id : targets()) {
        Ids seen;
        QList<int> queue{id};
        while (!queue.empty()) {
            int u = queue.takeFirst();
            if (seen.contains(u))
                continue;
            seen.insert(u);
            for (auto *observer : get(u)->observers)
                observer->notify(u, queue);
        }
        for (int i = batches.size() - 1; i >= 0; --i)
            if (seen.intersects(batches[i]))
                seen.unite(batches.takeAt(i));
        batches.append(seen);
    }
    // Независимые наборы не блокируют друг друга у границ.
    for (auto &ids : batches) {
        QRectF box;
        for (int id : ids)
            box |= get(id)->rect();
        auto step = limit(box, delta);
        for (int id : ids)
            get(id)->move(step);
    }
}

void Scene::resize(double k) {
    if (!std::isfinite(k) || k <= 0)
        return;
    for (int id : targets()) {
        auto *p = get(id);
        auto box = p->rect();
        auto c = box.center();
        double maxX = 2 * qMin(c.x() - field.left(), field.right() - c.x()) / box.width();
        double maxY = 2 * qMin(c.y() - field.top(), field.bottom() - c.y()) / box.height();
        double factor =
            std::clamp(k, qMin(1., 12 / p->minSide()), qMax(1., qMin(maxX, maxY)));
        if (!qFuzzyCompare(factor, 1.))
            p->scale(c, factor);
    }
}

void Scene::paintColor(QColor c) {
    if (c.isValid())
        for (int id : targets())
            get(id)->tint(c);
}

void Scene::restore(const Snapshot &s) {
    if (!load(s.data))
        return;
    selected = s.selected;
    edge = s.edge;
    emit changed();
}

void Scene::commit(QString title, Snapshot before) {
    rebuild();
    auto after = snapshot();
    if (before.data != after.data)
        history.push(factory.command(
            title, [this, before] { restore(before); }, [this, after] { restore(after); }));
    emit changed();
}

void Scene::edit(QString title, Action change) {
    auto before = snapshot();
    change();
    commit(title, before);
}
