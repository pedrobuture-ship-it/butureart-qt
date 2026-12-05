#pragma once

#include <QJsonObject>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>
#include <array>

// Formatos salvos em disco (FORMATO.md). Os nomes dos campos JSON são os mesmos do app antigo.

struct LayerDef {
    QString id, name;
    bool visible = true, locked = false;
    double opacity = 1;
    QString blend = "normal";   // normal | multiply | screen | overlay
    bool clip = false;          // recorta pela camada normal abaixo
    bool inFinal = true;        // entra no PNG final?
    bool fillRef = false;       // parede do balde

    QJsonObject toJson() const;
    static LayerDef fromJson(const QJsonObject &o);
};

QVector<LayerDef> defaultLayers();

struct StrokeRec {
    QString layer, brush, color;
    double size = 0;
    bool erase = false;
    QVector<std::array<double, 3>> points;   // x, y, pressão

    QJsonObject toJson() const;
    static StrokeRec fromJson(const QJsonObject &o);
};
