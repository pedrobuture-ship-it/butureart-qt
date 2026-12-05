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
    // Onde a camada aparece (além de `visible` = tela e `inFinal` = exportação):
    bool showOnion = true;      // papel vegetal
    bool showPlayback = true;   // reprodução
    double viewOpacity = 1;     // opacidade só de exibição na tela (não afeta PNG nem reprodução)
    QString group;              // id do grupo ("" = fora de grupos); as camadas de um grupo são contíguas

    QJsonObject toJson() const;
    static LayerDef fromJson(const QJsonObject &o);
};

// Caixa de um quadro: acerto (hit), dano (hurt), ponto de encaixe (attach) ou evento. Pontos têm w = h = 0.
struct BoxDef {
    QString kind = "hit";   // hit | hurt | attach | event
    QString name;
    double x = 0, y = 0, w = 0, h = 0;

    bool isPoint() const { return kind == "attach" || kind == "event"; }
    QJsonObject toJson() const;
    static BoxDef fromJson(const QJsonObject &o);
    bool operator==(const BoxDef &o) const { return kind == o.kind && name == o.name && x == o.x && y == o.y && w == o.w && h == o.h; }
};

// Pasta de camadas: olho, bloqueio e opacidade próprios.
struct GroupDef {
    QString id, name;
    bool visible = true, locked = false, collapsed = false;
    double opacity = 1;

    QJsonObject toJson() const;
    static GroupDef fromJson(const QJsonObject &o);
};

// Vista: combinação de visibilidade e opacidade de exibição, com nome (F1..F4).
struct ViewDef {
    struct L { QString id; bool visible = true; double viewOpacity = 1; };
    struct G { QString id; bool visible = true; };
    QString name;
    QVector<L> layers;
    QVector<G> groups;

    QJsonObject toJson() const;
    static ViewDef fromJson(const QJsonObject &o);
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
