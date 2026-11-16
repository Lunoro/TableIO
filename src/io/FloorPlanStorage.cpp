#include "FloorPlanStorage.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

namespace {

const QLatin1String FormatName("tableio-floorplan");
constexpr int FormatVersion = 1;

void setError(QString *error, const QString &message) {
    if (error != nullptr) {
        *error = message;
    }
}

// Area kinds as they appear in the file
const QList<QPair<Area::Kind, QLatin1String>> &areaKindNames() {
    static const QList<QPair<Area::Kind, QLatin1String>> names = {
        {Area::Kind::Room, QLatin1String("room")},
        {Area::Kind::Title, QLatin1String("title")},
        {Area::Kind::Terrace, QLatin1String("terrace")},
        {Area::Kind::DanceFloor, QLatin1String("danceFloor")},
        {Area::Kind::Service, QLatin1String("service")},
        {Area::Kind::Fixture, QLatin1String("fixture")},
        {Area::Kind::Bar, QLatin1String("bar")},
        {Area::Kind::Divider, QLatin1String("divider")},
        {Area::Kind::Text, QLatin1String("text")},
    };
    return names;
}

QString areaKindName(Area::Kind kind) {
    for (const auto &[value, name] : areaKindNames()) {
        if (value == kind) {
            return name;
        }
    }
    return QStringLiteral("room");
}

Area::Kind areaKindFromName(const QString &text) {
    for (const auto &[value, name] : areaKindNames()) {
        if (text == name) {
            return value;
        }
    }
    return Area::Kind::Room;
}

QJsonObject rectToJson(const QRectF &rect) {
    return {{QStringLiteral("x"), rect.x()}, {QStringLiteral("y"), rect.y()},
            {QStringLiteral("w"), rect.width()}, {QStringLiteral("h"), rect.height()}};
}

QRectF rectFromJson(const QJsonObject &object) {
    return {object.value(QStringLiteral("x")).toDouble(), object.value(QStringLiteral("y")).toDouble(),
            object.value(QStringLiteral("w")).toDouble(), object.value(QStringLiteral("h")).toDouble()};
}

} // namespace

QJsonObject FloorPlanStorage::toJson(const FloorPlan &plan) {
    QJsonArray areas;
    for (const Area &area : plan.areas()) {
        QJsonObject object = rectToJson(area.bounds);
        object.insert(QStringLiteral("kind"), areaKindName(area.kind));
        if (!area.text.isEmpty()) {
            object.insert(QStringLiteral("text"), area.text);
        }
        areas.append(object);
    }

    QJsonArray tables;
    for (const Table &table : plan.tables()) {
        QJsonArray seats;
        for (const Seat &seat : table.seats()) {
            seats.append(QJsonObject{{QStringLiteral("number"), seat.number},
                                     {QStringLiteral("x"), seat.position.x()},
                                     {QStringLiteral("y"), seat.position.y()}});
        }
        QJsonObject object = rectToJson(table.bounds());
        object.insert(QStringLiteral("number"), table.number());
        object.insert(QStringLiteral("shape"), table.shape() == TableShape::Round ? QStringLiteral("round")
                                                                                 : QStringLiteral("rectangle"));
        object.insert(QStringLiteral("seats"), seats);
        tables.append(object);
    }

    return {{QStringLiteral("format"), FormatName},
            {QStringLiteral("version"), FormatVersion},
            {QStringLiteral("width"), plan.size().width()},
            {QStringLiteral("height"), plan.size().height()},
            {QStringLiteral("areas"), areas},
            {QStringLiteral("tables"), tables}};
}

std::optional<FloorPlan> FloorPlanStorage::fromJson(const QJsonObject &json, QString *error) {
    if (json.value(QStringLiteral("format")).toString() != FormatName) {
        setError(error, QStringLiteral("Die Datei ist kein TableIO-Tischplan."));
        return std::nullopt;
    }
    if (json.value(QStringLiteral("version")).toInt() > FormatVersion) {
        setError(error, QStringLiteral("Der Tischplan stammt aus einer neueren TableIO-Version."));
        return std::nullopt;
    }

    FloorPlan plan;
    plan.setSize(QSizeF(json.value(QStringLiteral("width")).toDouble(1420),
                        json.value(QStringLiteral("height")).toDouble(820)));

    for (const QJsonValue &value : json.value(QStringLiteral("areas")).toArray()) {
        const QJsonObject object = value.toObject();
        plan.addArea(Area{areaKindFromName(object.value(QStringLiteral("kind")).toString()), rectFromJson(object),
                          object.value(QStringLiteral("text")).toString()});
    }

    for (const QJsonValue &value : json.value(QStringLiteral("tables")).toArray()) {
        const QJsonObject object = value.toObject();
        const int number = object.value(QStringLiteral("number")).toInt();
        const TableShape shape = object.value(QStringLiteral("shape")).toString() == QLatin1String("round")
                                     ? TableShape::Round : TableShape::Rectangle;
        Table table(number, shape, rectFromJson(object));
        for (const QJsonValue &seatValue : object.value(QStringLiteral("seats")).toArray()) {
            const QJsonObject seat = seatValue.toObject();
            const int seatNumber = seat.value(QStringLiteral("number")).toInt();
            if (!table.addSeat(seatNumber, QPointF(seat.value(QStringLiteral("x")).toDouble(),
                                                   seat.value(QStringLiteral("y")).toDouble()))) {
                setError(error, QStringLiteral("Tisch %1: Platznummer %2 ist ungültig oder doppelt.").arg(number).arg(seatNumber));
                return std::nullopt;
            }
        }
        if (!plan.addTable(table)) {
            setError(error, QStringLiteral("Tischnummer %1 ist ungültig oder doppelt.").arg(number));
            return std::nullopt;
        }
    }
    return plan;
}

FloorPlan FloorPlanStorage::defaultFloorPlan() {
    // Compiled in via qt_add_resources (see CMakeLists.txt); a failure here is a build error.
    static const FloorPlan plan = [] {
        QFile file(QStringLiteral(":/floorplans/default-floorplan.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            qFatal("Default floor plan resource is missing");
        }
        QString error;
        const std::optional<FloorPlan> loaded = fromJson(QJsonDocument::fromJson(file.readAll()).object(), &error);
        if (!loaded) {
            qFatal("Default floor plan is invalid: %s", qPrintable(error));
        }
        return *loaded;
    }();
    return plan;
}

bool FloorPlanStorage::save(const FloorPlan &plan, const QString &filePath, QString *error) {
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(error, QStringLiteral("Die Datei konnte nicht geschrieben werden: %1").arg(file.errorString()));
        return false;
    }
    file.write(QJsonDocument(toJson(plan)).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        setError(error, QStringLiteral("Die Datei konnte nicht geschrieben werden: %1").arg(file.errorString()));
        return false;
    }
    return true;
}

std::optional<FloorPlan> FloorPlanStorage::load(const QString &filePath, QString *error) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Die Datei konnte nicht geöffnet werden: %1").arg(file.errorString()));
        return std::nullopt;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setError(error, QStringLiteral("Die Datei ist kein gültiger Tischplan (%1).").arg(parseError.errorString()));
        return std::nullopt;
    }
    return fromJson(document.object(), error);
}
