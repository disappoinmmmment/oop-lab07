#include "editor.h"
#include <cmath>

Canvas::Canvas(Scene &scene) : s(scene) {
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(520, 360);
    connect(&s, &Scene::changed, this, [this] { update(); });
    connect(&s, &Scene::selectionChanged, this, [this] { update(); });
}

// При изменении окна меняется только масштаб отображения.
QTransform Canvas::view() const {
    double k = qMin((width() - 24.) / 900, (height() - 24.) / 600);
    QTransform t;
    t.translate((width() - 900 * k) / 2, (height() - 600 * k) / 2);
    t.scale(k, k);
    return t;
}

void Canvas::mode(QString name) {
    start = 0;
    tool = name;
    setFocus();
    setCursor(tool.isEmpty() ? Qt::ArrowCursor : Qt::CrossCursor);
    if (hint) {
        if (name.isEmpty())
            hint->setText("Shift — выбор нескольких фигур    •    Перетащите для сдвига    • "
                          "   + и − размер");
        else if (name == "→" || name == "↔")
            hint->setText(
                "Выберите начало стрелки на холсте или в дереве    •    Esc — отмена");
        else
            hint->setText(
                name + "    •    Щёлкните на холсте или нажмите Enter    •    Esc — отмена");
    }
    update();
}

void Canvas::place(QPointF pos) {
    s.edit("Добавить фигуру", [&] { s.add(tool, pos); });
    mode({});
}

void Canvas::linkTo(int id) {
    if (!id)
        return;
    if (!start || !s.get(start)) {
        start = id;
        s.select({id});
        hint->setText("Теперь выберите второй объект    •    Esc — отмена");
    } else if (s.root(start) != s.root(id)) {
        s.edit("Создать стрелку", [&] { s.connectIds(start, id, tool == "↔"); });
        mode({});
    } else
        hint->setText("Выберите другую фигуру или группу");
}

static QPointF border(QRectF box, QPointF target) {
    auto c = box.center(), d = target - c;
    double k = 2 * qMax(qAbs(d.x()) / box.width(), qAbs(d.y()) / box.height());
    return k < 1e-8 ? c : c + d / k;
}

QLineF Canvas::line(const Arrow &a) const {
    auto u = s.get(a.start)->rect(), v = s.get(a.end)->rect();
    auto p = border(u, v.center()), q = border(v, u.center());
    if (QPointF::dotProduct(q - p, v.center() - u.center()) <= 0)
        return {u.center(), v.center()};
    return {p, q};
}

static void tip(QPainter &p, QPointF a, QPointF b) {
    QLineF ray(a, b);
    if (ray.length() < 1)
        return;
    auto d = ray.unitVector().p2() - a;
    auto n = QPointF(-d.y(), d.x());
    double size = qMin(14., ray.length() * .38);
    p.drawPolygon(QPolygonF{b, b - size * d + size * .43 * n, b - size * d - size * .43 * n});
}

void Canvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#eaf0f6"));
    p.setTransform(view());
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(QRectF(0, 0, 900, 600), Qt::white);
    p.setPen(QPen(QColor("#dce4ef"), 1.8));
    for (int x = 20; x < 900; x += 20)
        for (int y = 20; y < 600; y += 20)
            p.drawPoint(x, y);
    if (!s.roots.getCount()) {
        p.setPen(QColor("#455977"));
        p.setFont(QFont("Arial", 17, QFont::DemiBold));
        p.drawText(QRectF(0, 240, 900, 50), Qt::AlignCenter, "Выберите фигуру на панели");
        p.setFont(QFont("Arial", 13));
        p.drawText(QRectF(0, 288, 900, 40), Qt::AlignCenter,
                   "Щёлкните на поле или откройте пример из меню «Примеры»");
    }
    auto selected = s.targets();
    for (auto &obj : s.roots) {
        obj->paint(p);
        bool active = selected.contains(obj->id);
        if (!active && !obj->children())
            continue;
        p.setPen(
            QPen(QColor(active ? "#155bdc" : "#77889d"), active ? 2.5 : 1.6, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(obj->rect().adjusted(-4, -4, 4, 4), 4, 4);
    }
    for (int id : s.selected)
        if (s.root(id) != id) {
            p.setPen(QPen(QColor("#155bdc"), 2, Qt::DotLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(s.get(id)->rect());
        }
    for (int i = 0; i < s.links.size(); ++i) {
        auto &a = s.links.at(i);
        if (a.start == a.end)
            continue;
        auto l = line(a);
        QColor c(i == s.edge ? "#db3f57" : "#334a72");
        p.setPen(QPen(c, i == s.edge ? 4 : 2.5));
        p.setBrush(c);
        p.drawLine(l);
        tip(p, l.p1(), l.p2());
        if (a.both)
            tip(p, l.p2(), l.p1());
    }
}

QVector<int> Canvas::hits(QPointF p) const {
    QVector<int> result;
    for (auto &obj : s.roots)
        if (obj->hit(p))
            result.prepend(obj->id);
    return result;
}

void Canvas::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    setFocus();
    last = view().inverted().map(e->position());
    if (!QRectF(0, 0, 900, 600).contains(last))
        return;
    auto ids = hits(last);
    int id = ids.value(0);
    if (tool == "→" || tool == "↔") {
        linkTo(id);
        return;
    }
    if (!tool.isEmpty()) {
        place(last);
        return;
    }
    if (!id) {
        for (int i = s.links.size() - 1; i >= 0; --i) {
            auto &a = s.links.at(i);
            if (a.start == a.end)
                continue;
            auto l = line(a);
            auto d = l.p2() - l.p1();
            if (d.isNull())
                continue;
            auto t = std::clamp(
                QPointF::dotProduct(last - l.p1(), d) / QPointF::dotProduct(d, d), 0., 1.);
            if (QLineF(last, l.p1() + t * d).length() < 8) {
                s.select({}, i);
                return;
            }
        }
        s.select({});
        return;
    }
    cursorId = id;
    if (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::MetaModifier)) {
        if (e->modifiers() & Qt::ShiftModifier)
            ids = {id};
        Ids set = s.targets();
        bool remove =
            std::all_of(ids.begin(), ids.end(), [&](int n) { return set.contains(n); });
        for (int n : ids) {
            if (remove)
                set.remove(n);
            else
                set.insert(n);
        }
        s.select(set);
    } else if (!s.selected.contains(id))
        s.select({id});
    if (s.selected.contains(id))
        drag = s.snapshot();
}

void Canvas::mouseMoveEvent(QMouseEvent *e) {
    if (!drag || !(e->buttons() & Qt::LeftButton))
        return;
    auto pt = view().inverted().map(e->position());
    s.move(pt - last);
    last = pt;
    update();
}

void Canvas::finishDrag() {
    if (!drag)
        return;
    auto before = std::move(*drag);
    drag.reset();
    s.commit("Перетащить", before);
}

void Canvas::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton)
        finishDrag();
}

void Canvas::wheelEvent(QWheelEvent *e) {
    if (s.selected.empty() || !e->angleDelta().y())
        return;
    s.edit("Изменить размер", [&] { s.resize(e->angleDelta().y() > 0 ? 1.1 : 1 / 1.1); });
}

bool Canvas::focusNextPrevChild(bool forward) {
    int n = int(s.roots.getCount());
    if (!n || !hasFocus())
        return QWidget::focusNextPrevChild(forward);
    int i = forward ? -1 : 0;
    for (int j = 0; j < n; ++j)
        if (s.roots.getObject(j)->id == cursorId)
            i = j;
    cursorId = s.roots.getObject((i + n + (forward ? 1 : -1)) % n)->id;
    s.select({cursorId});
    return true;
}

void Canvas::keyPressEvent(QKeyEvent *e) {
    double step = (e->modifiers() & Qt::ShiftModifier) ? 20 : 5;
    QPointF delta;
    switch (e->key()) {
    case Qt::Key_Left:
        delta = {-step, 0};
        break;
    case Qt::Key_Right:
        delta = {step, 0};
        break;
    case Qt::Key_Up:
        delta = {0, -step};
        break;
    case Qt::Key_Down:
        delta = {0, step};
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (tool == "→" || tool == "↔")
            linkTo(s.selected.size() == 1 ? s.root(*s.selected.begin()) : cursorId);
        else if (!tool.isEmpty())
            place(field.center());
        return;
    case Qt::Key_Space: {
        auto ids = s.selected;
        focusNextPrevChild(true);
        ids.unite(s.selected);
        s.select(ids);
        return;
    }
    default:
        QWidget::keyPressEvent(e);
        return;
    }
    s.edit("Переместить", [&] { s.move(delta); });
}
