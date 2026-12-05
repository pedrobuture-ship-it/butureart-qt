#include "types.h"

#include <QJsonArray>
#include <algorithm>

QJsonObject LayerDef::toJson() const {
    QJsonObject o{{"id", id}, {"name", name}, {"visible", visible}, {"locked", locked}, {"opacity", opacity},
                  {"blend", blend}, {"clip", clip}, {"inFinal", inFinal}};
    if (fillRef) o["fillRef"] = true;
    // campos novos: o app antigo os ignora
    o["showOnion"] = showOnion;
    o["showPlayback"] = showPlayback;
    if (viewOpacity < 0.999) o["viewOpacity"] = viewOpacity;
    if (!group.isEmpty()) o["group"] = group;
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
    // projetos do app antigo não têm estes campos: o padrão acompanha a exportação (o rascunho some do papel vegetal e da reprodução)
    l.showOnion = o["showOnion"].toBool(l.inFinal);
    l.showPlayback = o["showPlayback"].toBool(l.inFinal);
    l.viewOpacity = std::clamp(o["viewOpacity"].toDouble(1), 0.0, 1.0);
    l.group = o["group"].toString();
    return l;
}

QJsonObject BoxDef::toJson() const {
    QJsonObject o{{"kind", kind}, {"name", name}, {"x", x}, {"y", y}};
    if (!isPoint()) { o["w"] = w; o["h"] = h; }
    return o;
}

BoxDef BoxDef::fromJson(const QJsonObject &o) {
    BoxDef b;
    b.kind = o["kind"].toString("hit");
    b.name = o["name"].toString();
    b.x = o["x"].toDouble();
    b.y = o["y"].toDouble();
    b.w = o["w"].toDouble();
    b.h = o["h"].toDouble();
    return b;
}

QJsonObject GroupDef::toJson() const {
    return {{"id", id}, {"name", name}, {"visible", visible}, {"locked", locked}, {"collapsed", collapsed}, {"opacity", opacity}};
}

GroupDef GroupDef::fromJson(const QJsonObject &o) {
    GroupDef g;
    g.id = o["id"].toString();
    g.name = o["name"].toString(g.id);
    g.visible = o["visible"].toBool(true);
    g.locked = o["locked"].toBool(false);
    g.collapsed = o["collapsed"].toBool(false);
    g.opacity = std::clamp(o["opacity"].toDouble(1), 0.0, 1.0);
    return g;
}

QJsonObject ViewDef::toJson() const {
    QJsonArray ls, gs;
    for (const L &l : layers) ls.append(QJsonObject{{"id", l.id}, {"visible", l.visible}, {"viewOpacity", l.viewOpacity}});
    for (const G &g : groups) gs.append(QJsonObject{{"id", g.id}, {"visible", g.visible}});
    return {{"name", name}, {"layers", ls}, {"groups", gs}};
}

ViewDef ViewDef::fromJson(const QJsonObject &o) {
    ViewDef v;
    v.name = o["name"].toString();
    for (const QJsonValue &x : o["layers"].toArray()) {
        const QJsonObject lo = x.toObject();
        v.layers.push_back({lo["id"].toString(), lo["visible"].toBool(true), lo["viewOpacity"].toDouble(1)});
    }
    for (const QJsonValue &x : o["groups"].toArray()) {
        const QJsonObject go = x.toObject();
        v.groups.push_back({go["id"].toString(), go["visible"].toBool(true)});
    }
    return v;
}

QVector<LayerDef> defaultLayers() {
    auto mk = [](const char *id, const char *name, double op, const char *blend, bool clip, bool inFinal, bool fillRef) {
        LayerDef l;
        l.id = id; l.name = name; l.opacity = op; l.blend = blend; l.clip = clip; l.inFinal = inFinal; l.fillRef = fillRef;
        l.showOnion = l.showPlayback = inFinal;
        return l;
    };
    // o rascunho só aparece na tela: fora do papel vegetal, da reprodução e da exportação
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
