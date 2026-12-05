#include "types.h"

#include <QJsonArray>

QJsonObject LayerDef::toJson() const {
    QJsonObject o{{"id", id}, {"name", name}, {"visible", visible}, {"locked", locked}, {"opacity", opacity},
                  {"blend", blend}, {"clip", clip}, {"inFinal", inFinal}};
    if (fillRef) o["fillRef"] = true;
    return o;
}

LayerDef LayerDef::fromJson(const QJsonObject &o) {
    LayerDef l;
    l.id = o["id"].toString();
    l.name = o["name"].toString(l.id);
    l.visible = o["visible"].toBool(true);
    l.locked = o["locked"].toBool(false);
    l.opacity = o["opacity"].toDouble(1);
    l.blend = o["blend"].toString("normal");
    l.clip = o["clip"].toBool(false);
    l.inFinal = o["inFinal"].toBool(true);
    l.fillRef = o["fillRef"].toBool(false);
    return l;
}

QVector<LayerDef> defaultLayers() {
    auto mk = [](const char *id, const char *name, double op, const char *blend, bool clip, bool inFinal, bool fillRef) {
        LayerDef l;
        l.id = id; l.name = name; l.opacity = op; l.blend = blend; l.clip = clip; l.inFinal = inFinal; l.fillRef = fillRef;
        return l;
    };
    return {mk("rascunho", "Rascunho", 0.55, "normal", false, false, false), mk("cor", "Cor", 1, "normal", false, true, false),
            mk("sombra", "Sombra", 0.6, "multiply", true, true, false), mk("linha", "Linha", 1, "normal", false, true, true)};
}

QJsonObject StrokeRec::toJson() const {
    QJsonArray pts;
    for (const auto &p : points) pts.append(QJsonArray{p[0], p[1], p[2]});
    return {{"layer", layer}, {"brush", brush}, {"size", size}, {"color", color}, {"erase", erase}, {"points", pts}};
}

StrokeRec StrokeRec::fromJson(const QJsonObject &o) {
    StrokeRec s;
    s.layer = o["layer"].toString();
    s.brush = o["brush"].toString();
    s.size = o["size"].toDouble();
    s.color = o["color"].toString();
    s.erase = o["erase"].toBool();
    for (const auto &v : o["points"].toArray()) {
        const QJsonArray a = v.toArray();
        s.points.push_back({a.at(0).toDouble(), a.at(1).toDouble(), a.at(2).toDouble()});
    }
    return s;
}
