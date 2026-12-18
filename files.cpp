#include "scene.h"
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>

QJsonObject Scene::part(bool selectedOnly) const {
    QJsonArray items, arrows;
    Ids ids = targets();
    for (const auto &p : roots)
        if (!selectedOnly || ids.contains(p->id))
            items.append(p->save());
    for (const auto &a : links) {
        if (selectedOnly && !(ids.contains(root(a.a)) && ids.contains(root(a.b))))
            continue;
        arrows.append(
            QJsonObject{{"from", a.a}, {"to", a.b}, {"both", a.both}, {"name", a.name}});
    }
    return {{"version", 1}, {"count", items.size()}, {"objects", items}, {"arrows", arrows}};
}

// Имена классов известны фабрике. Сцена заменяется только после полной проверки.
bool Scene::load(const QJsonObject &data, bool append) {
    if (data["version"].toInt() != 1 || !data["objects"].isArray() ||
        !data["arrows"].isArray())
        return false;
    auto list = data["objects"].toArray();
    int count = data["count"].toInt(-1);
    if (count != list.size())
        return false;
    Storage fresh;
    QHash<int, int> ids;
    int counter = append ? next : 1;
    Read read = [&](QJsonObject j) -> Ptr {
        int id = j["id"].toInt();
        auto name = j["name"].toString();
        if (id <= 0 || id >= 1000000000 || ids.contains(id) || name.trimmed().isEmpty() ||
            name.size() > 60)
            return {};
        Ptr p = factory.create(j["type"].toString());
        if (!p)
            return {};
        p->id = ids[id] = append ? counter++ : id;
        counter = qMax(counter, p->id + 1);
        p->name = name;
        if (!p->load(j, read))
            return {};
        return p;
    };
    for (int i = 0; i < count; ++i) {
        Ptr p = read(list[i].toObject());
        if (!p)
            return false;
        fresh.add(std::move(p));
    }
    QList<Arrow> arrows;
    for (auto v : data["arrows"].toArray()) {
        auto j = v.toObject();
        int a = ids.value(j["from"].toInt()), b = ids.value(j["to"].toInt());
        auto name = j["name"].toString();
        if (!a || !b || a == b || !j["both"].isBool() || name.trimmed().isEmpty() ||
            name.size() > 60)
            return false;
        arrows.append(Arrow(a, b, j["both"].toBool(), name));
    }
    if (!append)
        clear();
    selected.clear();
    edge = -1;
    for (auto &p : fresh) {
        if (append)
            selected.insert(p->id);
        roots.add(std::move(p));
    }
    next = counter;
    links.append(arrows);
    rebuild();
    return true;
}

bool Scene::writeFile(QString path) const {
    QSaveFile file(path);
    auto bytes = QJsonDocument(save()).toJson(QJsonDocument::Indented);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() &&
           file.commit();
}

bool Scene::readFile(QString path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    return load(QJsonDocument::fromJson(file.readAll()).object());
}

QByteArray Scene::copy() const {
    return QJsonDocument(part(true)).toJson(QJsonDocument::Compact);
}

bool Scene::paste(QByteArray bytes) {
    if (bytes.isEmpty() || !load(QJsonDocument::fromJson(bytes).object(), true))
        return false;
    move({24, 24});
    return true;
}
