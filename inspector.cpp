#include "editor.h"

Object *Properties::obj() const {
    return s.get(*s.targets().begin());
}
QString Properties::name() const {
    return s.edge >= 0 ? s.links.at(s.edge).name : obj()->name;
}
void Properties::rename(QString v) {
    v = v.trimmed().left(60);
    if (v.isEmpty())
        return;
    if (s.edge >= 0)
        s.links[s.edge].name = v;
    else
        obj()->name = v;
}

void Editor::inspect() {
    QSignalBlocker lock(table);
    table->setRowCount(0);
    bool arrow = s.edge >= 0;
    if (!arrow && s.targets().size() != 1)
        return;
    const auto *meta = props.metaObject();
    const QMap<QString, QString> labels = {{"name", "Имя"},   {"x", "Центр X"},
                                           {"y", "Центр Y"},  {"width", "Ширина"},
                                           {"color", "Цвет"}, {"both", "В обе стороны"}};
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
        auto field = meta->property(i);
        QString key = field.name();
        if (key != "name" && (arrow != (key == "both")))
            continue;
        auto val = field.read(&props);
        int row = table->rowCount();
        table->insertRow(row);
        auto *label = new QTableWidgetItem(labels.value(key, key));
        label->setFlags(Qt::ItemIsEnabled);
        table->setItem(row, 0, label);
        QString text = val.typeId() == QMetaType::Double
                           ? QString::number(val.toDouble(), 'f', 1)
                           : val.toString();
        auto *cell = new QTableWidgetItem(text);
        cell->setData(Qt::UserRole, i);
        if (key == "both") {
            cell->setText("");
            cell->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
            cell->setCheckState(val.toBool() ? Qt::Checked : Qt::Unchecked);
        }
        cell->setToolTip("Двойной щелчок для изменения. Геометрия относится ко всей группе.");
        table->setItem(row, 1, cell);
    }
}

void Editor::propertyChanged(int row) {
    auto *cell = table->item(row, 1);
    auto field = props.metaObject()->property(cell->data(Qt::UserRole).toInt());
    QVariant val = cell->text();
    if (field.typeId() == QMetaType::Bool)
        val = cell->checkState() == Qt::Checked;
    if (field.typeId() == QMetaType::Double)
        val = cell->text().replace(',', '.');
    if (!val.convert(field.metaType()) ||
        (field.typeId() == QMetaType::Double && !std::isfinite(val.toDouble())) ||
        (field.typeId() == QMetaType::QColor &&
         (!val.value<QColor>().isValid() || val.value<QColor>().alpha() != 255))) {
        inspect();
        return;
    }
    s.edit("Изменить свойство", [&] { field.write(&props, val); });
}
