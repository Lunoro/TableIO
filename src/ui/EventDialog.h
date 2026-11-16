#pragma once

#include <QDate>
#include <QDialog>

#include <memory>

namespace Ui {
class EventDialog;
}

/// Dialog "Neue Veranstaltung": asks for name, date and the floor plan to start with.
class EventDialog : public QDialog {
    Q_OBJECT

public:
    enum class FloorPlanSource {
        Default,  ///< the built-in default plan
        Current,  ///< the plan of the event that is open right now
        File      ///< a template file, see templatePath()
    };

    explicit EventDialog(QWidget *parent = nullptr);
    ~EventDialog() override;

    [[nodiscard]] QString eventName() const;
    [[nodiscard]] QDate eventDate() const;
    [[nodiscard]] FloorPlanSource floorPlanSource() const;
    [[nodiscard]] const QString &templatePath() const { return m_templatePath; }

    /// Selects a template file without the file dialog (used by the tests).
    void selectTemplateFile(const QString &filePath);

    /// Sensible default: the next New Year's Eve.
    static QDate defaultDate();
    static QString defaultName(QDate date);

private:
    void onTemplateChosen(int index);

    std::unique_ptr<Ui::EventDialog> m_ui;
    QString m_templatePath;
};
