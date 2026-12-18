#include "editor.h"
#include <QtTest>
#include <stdexcept>

static int checks = 0;
#define CHECK(test)                                                                          \
    do {                                                                                     \
        ++checks;                                                                            \
        if (!(test)) {                                                                       \
            qCritical() << "Line" << __LINE__ << #test;                                      \
            return 2;                                                                        \
        }                                                                                    \
    } while (false)

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QPluginLoader module(app.applicationDirPath() + "/EditorTools");
    auto *factory = qobject_cast<Factory *>(module.instance());
    if (!factory)
        qCritical() << module.errorString();
    CHECK(factory);
    Scene s(*factory);
    Editor window(s);
    window.show();
    auto *c = window.canvas;
    auto *tree = window.tree;
    QTemporaryDir temp;
    QString folder = qEnvironmentVariable("LAB67_CAPTURE", temp.path());
    auto capture = [&](QString name) {
        QApplication::processEvents();
        window.grab().save(folder + "/" + name + ".png");
    };
    auto center = [&](int id) { return s.get(id)->rect().center(); };
    auto click = [&](QPointF p, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::mouseClick(c, Qt::LeftButton, m, c->point(p));
        QApplication::processEvents();
    };
    auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(c, k, m);
        QApplication::processEvents();
    };
    auto drag = [&](QPointF from, QPointF to) {
        QTest::mousePress(c, Qt::LeftButton, {}, c->point(from));
        QTest::mouseMove(c, c->point(to));
        QTest::mouseRelease(c, Qt::LeftButton, {}, c->point(to));
        QApplication::processEvents();
    };
    auto ok = [&] {
        for (auto &p : s.roots)
            if (!field.adjusted(-.0001, -.0001, .0001, .0001).contains(p->rect()))
                return false;
        return true;
    };
    QApplication::processEvents();
    window.activateWindow();
    c->setFocus();
    QTest::qWait(100);
    // Ввод через реальные сочетания клавиш и события мыши.
    key(Qt::Key_1);
    click({160, 210});
    key(Qt::Key_2);
    click({340, 215});
    CHECK(s.roots.getCount() == 2);
    click(center(1), Qt::ShiftModifier);
    CHECK(s.selected.size() == 2);
    key(Qt::Key_G, Qt::ControlModifier);
    CHECK(s.root(1) == 3 && s.root(2) == 3);
    auto diff = center(2) - center(1);
    auto old = center(1);
    drag(old, {380, 320});
    CHECK(center(1).x() > old.x() + 200);
    CHECK(QLineF(diff, center(2) - center(1)).length() < 1e-5);
    s.history.undo();
    CHECK(center(1) == old);
    s.history.redo();
    CHECK(center(1) != old);
    key(Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(s.roots.getCount() == 2);
    window.example(false);
    CHECK(tree->topLevelItemCount() == 3 && tree->topLevelItem(0)->childCount() == 2);
    CHECK(s.get(7)->children()->getCount() == 2 && s.root(1) == 7);
    capture("nested");
    QString file = folder + "/groups.json";
    CHECK(s.writeFile(file));
    auto original = s.save();
    s.clear();
    CHECK(s.readFile(file) && s.save() == original);
    s.select({7});
    for (QPointF d :
         {QPointF(-2000, 0), QPointF(2000, 0), QPointF(0, 2000), QPointF(0, -2000)}) {
        auto gap = center(5) - center(1);
        s.move(d);
        CHECK(ok() && QLineF(gap, center(5) - center(1)).length() < 1e-5);
        auto bounds = s.get(7)->rect();
        s.resize(2);
        CHECK(s.get(7)->rect() == bounds);
    }
    s.select({7, 8});
    auto before = s.get(8)->rect();
    s.edit("Независимый рост", [&] { s.resize(1.3); });
    CHECK(s.get(8)->rect().width() > before.width());
    capture("border");
    s.move({0, -15});
    CHECK(center(8).y() == before.center().y() - 15);
    s.edit("Загрузить", [&] { s.load(original); });
    s.select({7});
    s.edit("Масштаб и цвет", [&] {
        s.resize(.74);
        s.paintColor(QColor("#5baddd"));
    });
    CHECK(s.get(1)->color() == s.get(5)->color());
    CHECK(qAbs(center(5).x() - center(1).x() - (735 - 170) * .74) < .01);
    capture("color");
    key(Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(s.root(1) == 3 && s.root(4) == 6 && s.roots.getCount() == 4);
    capture("split");
    key(Qt::Key_Backspace);
    CHECK(!s.get(1) && s.get(8));
    s.history.undo();
    s.history.undo();
    CHECK(s.root(2) == 7);
    auto *tabs = window.findChild<QTabWidget *>();
    tabs->setCurrentIndex(1);
    capture("undo");
    tabs->setCurrentIndex(0);
    // Повреждённые файлы не должны менять текущий проект.
    auto safe = s.save();
    for (QString field : {"count", "version", "objects", "arrows"}) {
        auto broken = safe;
        broken[field] = "ошибка";
        CHECK(!s.load(broken) && s.save() == safe);
    }
    auto broken = safe;
    auto a = broken["objects"].toArray();
    a[0] = QJsonObject{{"type", "Другой"}, {"name", "A"}, {"id", 232}};
    broken["objects"] = a;
    CHECK(!s.load(broken) && s.save() == safe);
    window.example(true);
    CHECK(s.links.size() == 4 && s.root(1) == 3 && s.root(4) == 6);
    capture("cycle");
    CHECK(s.writeFile(folder + "/arrows.json"));
    auto complete = s.save();
    QList<QPointF> initial;
    for (int i = 1; i <= 8; i++)
        initial << center(i);
    key(Qt::Key_Right, Qt::ShiftModifier);
    for (int i = 1; i <= 8; i++)
        CHECK(center(i) == initial[i - 1] + QPointF(20, 0));
    s.move({2000, 0});
    CHECK(ok());
    auto right = center(1);
    s.move({10, 0});
    CHECK(center(1) == right);
    s.edit("Открыть файл", [&] {
        s.clear();
        s.readFile(folder + "/arrows.json");
    });
    CHECK(s.save() == complete);
    auto *leaf = tree->topLevelItem(0)->child(1);
    tree->setCurrentItem(leaf);
    CHECK(s.selected == Ids{2} && s.targets() == Ids{3});
    capture("tree");
    click(center(4));
    CHECK(tree->topLevelItem(1)->isSelected());
    click(center(1), Qt::ShiftModifier);
    CHECK(tree->selectedItems().size() == 2);
    s.select({3});
    s.edit("Разобрать источник", [&] { s.ungroup(); });
    CHECK(!s.get(3) && s.links.size() == 7);
    auto x = center(4);
    s.move({-10, 15});
    CHECK(center(4) == x + QPointF(-10, 15));
    capture("expand");
    s.select({6});
    s.edit("Разобрать получателя", [&] { s.ungroup(); });
    CHECK(!s.get(6) && s.links.size() == 10);
    s.edit("Три фигуры", [&] {
        s.clear();
        s.add("Круг", {175, 270});
        s.add("Квадрат", {440, 270});
        s.add("Эллипс", {705, 270});
    });
    key(Qt::Key_7);
    click(center(1));
    click(center(2));
    key(Qt::Key_7);
    click(center(2));
    click(center(3));
    CHECK(s.links.size() == 2);
    s.select({3});
    s.move({0, 50});
    CHECK(center(1).y() == 270 && center(2).y() == 270);
    s.select({1});
    s.move({0, 50});
    CHECK(center(2).y() == 320 && center(3).y() == 370);
    capture("chain");
    s.select({1, 2});
    s.edit("Сгруппировать", [&] { s.group(); });
    CHECK(s.links[0].start == s.links[0].end && s.links[1].start == 4);
    s.move({0, -20});
    CHECK(center(3).y() == 350);
    s.edit("Разобрать", [&] { s.ungroup(); });
    CHECK(s.links[0].start == 1 && s.links[0].end == 2);
    s.edit("Проверить два пути", [&] { s.connectIds(1, 3); });
    s.select({1, 2});
    s.move({0, -10});
    CHECK(center(3).y() == 340);
    s.select({2});
    s.edit("Удалить", [&] { s.erase(); });
    CHECK(s.links.size() == 1 && s.links[0].a == 1 && s.links[0].b == 3);
    s.history.undo();
    CHECK(s.links.size() == 3);
    s.all();
    key(Qt::Key_C, Qt::ControlModifier);
    key(Qt::Key_V, Qt::ControlModifier);
    CHECK(s.roots.getCount() == 6 && s.links.size() == 6);
    CHECK(s.links[3].a != 1 && s.links[3].b != 2);
    key(Qt::Key_X, Qt::ControlModifier);
    CHECK(s.roots.getCount() == 3 && s.links.size() == 3);
    key(Qt::Key_V, Qt::ControlModifier);
    CHECK(s.roots.getCount() == 6);
    s.edit("Два объекта", [&] {
        s.clear();
        s.add("Круг", {245, 284});
        s.add("Прямоугольник", {650, 284});
    });
    key(Qt::Key_8);
    click(center(1));
    click(center(2));
    CHECK(s.links.size() == 1 && s.links[0].both);
    s.select({2});
    key(Qt::Key_Down);
    CHECK(center(1).y() == 289);
    auto *table = window.findChild<QTableWidget *>();
    table->item(0, 1)->setText("Приёмник");
    CHECK(s.get(2)->name == "Приёмник");
    table->item(3, 1)->setText("160");
    CHECK(qAbs(s.get(2)->rect().width() - 160) < .01);
    capture("props");
    click({450, 289});
    CHECK(s.edge == 0);
    capture("mutual");
    table->item(1, 1)->setCheckState(Qt::Unchecked);
    CHECK(!s.links[0].both);
    key(Qt::Key_Backspace);
    CHECK(s.links.empty());
    s.history.undo();
    CHECK(s.links.size() == 1);
    s.clear();
    for (QString type : factory->types())
        s.add(type, {100 + 130. * s.roots.getCount(), 260});
    s.all();
    s.resize(0.001);
    CHECK(ok());
    s.resize(100);
    CHECK(ok());
    auto shapes = s.save();
    CHECK(s.load(shapes) && s.save() == shapes);
    s.clear();
    s.add("Круг", {215, 215});
    s.add("Круг", {240, 215});
    click({225, 215});
    CHECK(s.selected.size() == 1);
    click({225, 215}, Qt::ControlModifier);
    CHECK(s.selected.size() == 2);
    // Обе группы связаны напрямую, после разборки источника связей две.
    s.edit("Группы и связь", [&] {
        s.clear();
        s.add("Круг", {130, 155});
        s.add("Квадрат", {290, 155});
        s.select({1, 2});
        s.group();
        s.add("Эллипс", {605, 330});
        s.add("Треугольник", {765, 330});
        s.select({4, 5});
        s.group();
        s.connectIds(3, 6);
    });
    s.select({3});
    s.edit("Разобрать группу №3", [&] { s.ungroup(); });
    CHECK(s.links.size() == 2 && s.links[0].a == 1 && s.links[1].a == 2);
    CHECK(s.links[0].end == 6 && s.links[1].end == 6);
    s.select({1});
    key(Qt::Key_Right);
    CHECK(center(2).x() == 290 && center(4).x() == 610 && center(5).x() == 770);
    capture("simple");
    s.select({6});
    key(Qt::Key_Down);
    CHECK(center(1).y() == 155 && center(2).y() == 155);
    s.all();
    auto clone = s.copy();
    s.edit("Вставить набор", [&] { s.paste(clone); });
    CHECK(s.roots.getCount() == 6 && s.links.size() == 4);
    CHECK(s.links[2].b == s.links[3].b && s.links[2].b != 6);
    s.edit("Вторая композиция", [&] { s.move({0, 140}); });
    capture("copies");
    window.example(true);
    window.resize(980, 660);
    QApplication::processEvents();
    CHECK(s.save() == complete);
    auto invalid = complete;
    auto ar = invalid["arrows"].toArray();
    auto bad = ar[0].toObject();
    bad["to"] = 9999;
    ar[0] = bad;
    invalid["arrows"] = ar;
    CHECK(!s.load(invalid) && s.save() == complete);
    s.select({3, 6});
    s.edit("Группа со связями", [&] { s.group(); });
    CHECK(s.links[0].start == s.links[0].end);
    auto frozen = s.save();
    CHECK(s.load(frozen) && s.save() == frozen);
    s.select({s.root(1)});
    s.ungroup();
    CHECK(s.save() == complete);
    s.select({3});
    s.move({-10, 0});
    CHECK(center(7).x() == 645);
    s.clear();
    s.add("Круг", {54, 100});
    s.add("Круг", {490, 110});
    s.all();
    s.move({-40, 0});
    CHECK(center(1).x() == 54 && center(2).x() == 450);
    s.resize(1.3);
    CHECK(s.get(1)->rect().width() == 96 && s.get(2)->rect().width() > 96);
    qInfo() << checks << "checks passed";
}
