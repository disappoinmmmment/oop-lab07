#include "editor.h"

static QIcon symbol(Object &o) {
    QPixmap img(44, 44);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    double k = 38 / qMax(o.rect().width(), o.rect().height());
    p.translate(22, 22);
    p.scale(k, k);
    p.translate(-o.rect().center());
    o.paint(p);
    return QIcon(img);
}

Editor::Editor(Scene &scene) : props(scene), s(scene) {
    setWindowTitle("Векторный редактор  •  ООП 6 и 7");
    resize(1190, 785);
    setStyleSheet(R"(
        QWidget {font-family:Arial; font-size:14px; color:#192e49;}
        QMainWindow,QMenuBar,QMenu,QToolBar,QTreeView,QListView,QTableView,QLineEdit {
            background:white;}
        QMenuBar::item:selected,QMenu::item:selected {background:#dcecff;}
        QToolBar {spacing:4px;padding:5px;border:0;border-bottom:1px solid #dfe7ef;}
        QToolButton {background:white;padding:6px;border-radius:5px;}
        QToolButton:hover {background:#ecf3ff;}
        QToolButton:checked {background:#dceafe;color:#1243b5;}
        QToolButton:disabled,QMenu::item:disabled {color:#8e9ba8;}
        QTreeView,QListView,QTableView {border:none;outline:0;selection-background-color:#dbeaff;
            selection-color:#153e9c;alternate-background-color:#f5f8fc;}
        QTreeView::item,QListView::item {height:28px;}
        QTreeView::item:selected {background:#dbeaff;color:#153e9c;}
        QTabBar::tab {background:#f0f4fa;padding:9px 13px;}
        QTabBar::tab:selected {background:white;color:#1b53bd;}
        QTabWidget::pane {border:none;background:white;}
        QStatusBar {background:#f7faff;}
        QLabel#heading {font-weight:bold; padding:9px; color:#3e5878;background:#edf3fa;}
        QSplitter::handle {background:#dde6f1;}
    )");
    auto *split = new QSplitter;
    canvas = new Canvas(s);
    split->addWidget(canvas);
    auto *side = new QWidget;
    auto *layout = new QVBoxLayout(side);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *tabs = new QTabWidget;
    tree = new QTreeWidget;
    tree->setHeaderHidden(true);
    tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tree->setIndentation(16);
    tree->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    tree->setIconSize({16, 16});
    tabs->addTab(tree, "Объекты");
    auto *history = new QUndoView(&s.history);
    history->setEmptyLabel("Начало работы");
    tabs->addTab(history, "История");
    layout->addWidget(tabs, 1);
    auto *title = new QLabel("Свойства  ·  двойной щелчок");
    title->setObjectName("heading");
    layout->addWidget(title);
    table = new QTableWidget(0, 2);
    table->horizontalHeader()->hide();
    table->verticalHeader()->hide();
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setDefaultSectionSize(29);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->setFixedHeight(152);
    table->setColumnWidth(0, 111);
    layout->addWidget(table);
    split->addWidget(side);
    side->setMinimumWidth(240);
    split->setStretchFactor(0, 1);
    split->setSizes({915, 275});
    setCentralWidget(split);
    canvas->hint = new QLabel;
    count = new QLabel;
    statusBar()->addWidget(canvas->hint, 1);
    statusBar()->addPermanentWidget(count);
    actions();
    connect(&s, &Scene::changed, this, &Editor::rebuildTree);
    connect(&s, &Scene::selectionChanged, this, &Editor::sync);
    connect(table, &QTableWidget::cellChanged, this, [this](int row, int col) {
        if (col == 1)
            propertyChanged(row);
    });
    connect(tree, &QTreeWidget::itemSelectionChanged, this, [this] {
        Ids ids;
        int arrow = -1;
        for (auto *node : tree->selectedItems()) {
            int n = node->data(0, Qt::UserRole).toInt();
            if (n > 0)
                ids.insert(n);
            else
                arrow = -n - 1;
        }
        s.select(ids, arrow);
    });
    connect(tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item, int) {
        int n = item->data(0, Qt::UserRole).toInt();
        if (n > 0 && (canvas->tool == "→" || canvas->tool == "↔"))
            canvas->linkTo(s.root(n));
    });
    rebuildTree();
    tools({});
}

void Editor::rebuildTree() {
    QSignalBlocker lock(tree);
    tree->clear();
    std::function<void(QTreeWidgetItem *, Object &)> processNode;
    processNode = [&](QTreeWidgetItem *parent, Object &p) {
        auto *item = new QTreeWidgetItem(parent);
        item->setText(0, p.name + "  №" + QString::number(p.id));
        item->setData(0, Qt::UserRole, p.id);
        item->setIcon(0, symbol(p));
        if (s.root(p.id) != p.id)
            item->setToolTip(0, "Выделен участник. Изменения применяются к группе №" +
                                    QString::number(s.root(p.id)));
        if (auto *parts = p.children()) {
            for (auto &child : *parts)
                processNode(item, *child);
            item->setExpanded(true);
        }
    };
    for (auto &p : s.roots)
        processNode(tree->invisibleRootItem(), *p);
    for (int i = 0; i < s.links.size(); ++i) {
        const auto &a = s.links.at(i);
        auto *item = new QTreeWidgetItem(tree);
        item->setText(0, a.text() + (a.start == a.end ? "  · внутри" : ""));
        item->setData(0, Qt::UserRole, -1 - i);
        item->setForeground(0, QColor("#2357b6"));
    }
    sync();
}

// Блокировка обратного сигнала предотвращает повторный выбор при обновлении дерева.
void Editor::sync() {
    QSignalBlocker lock(tree);
    QTreeWidgetItem *first = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it) {
        int id = (*it)->data(0, Qt::UserRole).toInt();
        bool on = id > 0 ? s.selected.contains(id) : s.edge == -1 - id;
        (*it)->setSelected(on);
        if (on && !first)
            first = *it;
    }
    if (first)
        tree->scrollToItem(first);
    count->setText(QString("Объекты: %1    Стрелки: %2    Выбрано: %3  ")
                       .arg(s.roots.getCount())
                       .arg(s.links.size())
                       .arg(s.selected.size() + (s.edge >= 0)));
    if (s.selected.size() == 1 && s.root(*s.selected.begin()) != *s.selected.begin())
        count->setText("Выбран участник • свойства группы №" +
                       QString::number(s.root(*s.selected.begin())) + "  ");
    inspect();
}

void Editor::tools(QString mode) {
    canvas->mode(mode);
    for (auto *a : findChildren<QAction *>())
        if (a->property("mode").isValid())
            a->setChecked(a->property("mode").toString() == mode);
}

void Editor::actions() {
    menuBar()->setNativeMenuBar(false);
    auto *files = menuBar()->addMenu("Файл");
    auto *edit = menuBar()->addMenu("Правка");
    auto *fig = menuBar()->addMenu("Фигуры");
    auto *demo = menuBar()->addMenu("Примеры");
    auto *bar = addToolBar("Фигуры");
    bar->setMovable(false);
    bar->setIconSize({22, 22});
    bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto *ops = addToolBar("Действия");
    insertToolBarBreak(ops);
    ops->setMovable(false);
    auto add = [this](QMenu *menu, QToolBar *row, QString title, QKeySequence key,
                      Action fn) {
        auto *a = menu->addAction(title);
        a->setShortcut(key);
        if (row)
            row->addAction(a);
        connect(a, &QAction::triggered, this, [this, fn] {
            tools({});
            fn();
        });
        return a;
    };
    add(files, ops, "Открыть", QKeySequence::Open, [this] { open(); });
    add(files, ops, "Сохранить", QKeySequence::Save, [this] { save(); });
    add(files, nullptr, "Очистить поле", QKeySequence::New,
        [this] { s.edit("Очистить поле", [this] { s.clear(); }); });
    ops->addSeparator();
    auto *undo = s.history.createUndoAction(this, "Отменить");
    auto *redo = s.history.createRedoAction(this, "Повторить");
    undo->setShortcut(QKeySequence::Undo);
    redo->setShortcuts(QKeySequence::Redo);
    edit->addAction(undo);
    edit->addAction(redo);
    auto *back = add(edit, ops, "↶ Отмена", {}, [this] { s.history.undo(); });
    back->setEnabled(false);
    connect(&s.history, &QUndoStack::canUndoChanged, back, &QAction::setEnabled);
    auto *forward = add(edit, ops, "↷ Повтор", {}, [this] { s.history.redo(); });
    forward->setEnabled(false);
    connect(&s.history, &QUndoStack::canRedoChanged, forward, &QAction::setEnabled);
    ops->addSeparator();
    auto *group = add(edit, ops, "Группа", QKeySequence("Ctrl+G"), [this] {
        if (s.targets().size() < 2) {
            statusBar()->showMessage("Выберите минимум два объекта с Shift", 2500);
            return;
        }
        s.edit("Сгруппировать", [this] { s.group(); });
    });
    group->setToolTip("Выделите несколько фигур с Shift и объедините их");
    add(edit, ops, "Разобрать", QKeySequence("Ctrl+Shift+G"),
        [this] { s.edit("Разгруппировать", [this] { s.ungroup(); }); });
    add(edit, ops, "Цвет", QKeySequence("C"), [this] {
        if (s.selected.empty())
            return;
        auto c = QColorDialog::getColor(s.get(*s.selected.begin())->color(), this,
                                        "Цвет выделения");
        if (c.isValid())
            s.edit("Изменить цвет", [&] { s.paintColor(c); });
    });
    auto size = [this](double k) { s.edit("Изменить размер", [&] { s.resize(k); }); };
    auto *plus = add(edit, ops, "＋", QKeySequence("+"), [=] { size(1.1); });
    plus->setShortcuts({QKeySequence("+"), QKeySequence("=")});
    add(edit, ops, "−", QKeySequence("-"), [=] { size(1 / 1.1); });
    auto *del = add(edit, ops, "Удалить", QKeySequence::Delete,
                    [this] { s.edit("Удалить", [this] { s.erase(); }); });
    del->setShortcuts({QKeySequence(Qt::Key_Backspace), QKeySequence(Qt::Key_Delete)});
    add(edit, nullptr, "Выделить всё", QKeySequence::SelectAll, [this] { s.all(); });
    add(edit, nullptr, "Снять выделение", QKeySequence(Qt::Key_Escape),
        [this] { s.select({}); });
    auto copy = [this] {
        if (s.selected.empty())
            return;
        auto *data = new QMimeData;
        data->setData("application/x-oop67", s.copy());
        QApplication::clipboard()->setMimeData(data);
    };
    add(edit, nullptr, "Копировать", QKeySequence::Copy, copy);
    add(edit, nullptr, "Вырезать", QKeySequence::Cut, [this, copy] {
        if (s.selected.empty())
            return;
        copy();
        s.edit("Вырезать", [this] { s.erase(); });
    });
    add(edit, nullptr, "Вставить", QKeySequence::Paste, [this] {
        auto *mime = QApplication::clipboard()->mimeData();
        if (mime)
            s.edit("Вставить", [&] { s.paste(mime->data("application/x-oop67")); });
    });

    auto mode = [&](QString caption, QString name, QString shortcut) {
        auto *a =
            add(fig, bar, caption, QKeySequence(shortcut), [this, name] { tools(name); });
        a->setCheckable(true);
        a->setProperty("mode", name);
        return a;
    };
    mode("Выбор", {}, "V");
    int n = 0;
    for (const auto &kind : s.factory.types()) {
        auto *a = mode(kind, kind, QString::number(++n));
        a->setIcon(symbol(*s.factory.create(kind)));
    }
    bar->addSeparator();
    mode("→ Связь", "→", "7");
    mode("↔ Взаимная", "↔", "8");
    connect(&s, &Scene::changed, this, [this] {
        if (!canvas->tool.isEmpty())
            tools({});
    });
    add(demo, nullptr, "ЛР 6 • Вложенные группы", QKeySequence("Ctrl+6"),
        [this] { example(false); });
    add(demo, nullptr, "ЛР 7 • Цикл и ветвление", QKeySequence("Ctrl+7"),
        [this] { example(true); });
}

void Editor::example(bool arrows) {
    s.edit(arrows ? "Пример ЛР 7" : "Пример ЛР 6", [&] {
        s.clear();
        s.add("Круг", {170, 165});
        s.add("Квадрат", {315, 165});
        s.select({1, 2});
        s.group();
        s.add("Треугольник", {575, 165});
        s.add("Прямоугольник", {735, 165});
        s.select({4, 5});
        s.group();
        if (arrows) {
            s.add("Эллипс", {655, 425});
            s.add("Отрезок", {230, 425});
            s.connectIds(3, 6);
            s.connectIds(6, 7);
            s.connectIds(7, 3);
            s.connectIds(3, 8);
            s.select({3});
        } else {
            s.select({3, 6});
            s.group();
            s.add("Эллипс", {305, 415});
            s.add("Отрезок", {600, 415});
            s.select({7});
        }
    });
}

void Editor::save() {
    QString path = QFileDialog::getSaveFileName(this, "Сохранить сцену", "scene.json",
                                                "JSON (*.json);;Текст (*.txt)");
    if (path.isEmpty())
        return;
    if (!s.writeFile(path))
        QMessageBox::warning(this, "Ошибка", "Не удалось записать файл.");
    else
        statusBar()->showMessage("Сохранено • " + path, 4000);
}
void Editor::open() {
    QString path = QFileDialog::getOpenFileName(this, "Открыть сцену", {},
                                                "Сцены (*.json *.txt);;Все файлы (*)");
    if (path.isEmpty())
        return;
    bool ok = false;
    s.edit("Открыть сцену", [&] { ok = s.readFile(path); });
    if (!ok)
        QMessageBox::warning(this, "Ошибка",
                             "Файл не читается или повреждён. Сцена сохранена в памяти.");
    else
        statusBar()->showMessage("Открыто • " + path, 4000);
}
