#pragma once

#include <QListWidget>

struct ElementTemplate;

/**
 * The editor's palette: every ElementTemplate as an icon with its name.
 *
 * Entries are dragged into the floor plan (FloorPlanView accepts the drop) or
 * double-clicked, which adds them in the middle of the plan. Used in
 * mainwindow.ui as a promoted widget inside the "Tischplan-Elemente" dock.
 */
class FloorPlanPalette : public QListWidget {
    Q_OBJECT

public:
    explicit FloorPlanPalette(QWidget *parent = nullptr);

    /// A preview image of the template, drawn with the same items as the plan.
    static QPixmap renderIcon(const ElementTemplate &element, QSize size);

signals:
    /// Double-click or Enter on an entry.
    void templateActivated(int index);

protected:
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override;
    QStringList mimeTypes() const override;
};
