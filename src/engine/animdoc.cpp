#include "animdoc.h"

#include <QPainter>

AnimDoc::AnimDoc(int w, int h, QObject *parent) : QObject(parent), m_w(w), m_h(h) {
    layers = defaultLayers();
    addFrame();
}

int AnimDoc::layerIndex(const QString &id) const {
    for (int i = 0; i < layers.size(); ++i)
        if (layers[i].id == id) return i;
    return -1;
}

const LayerDef *AnimDoc::layer(const QString &id) const {
    const int i = layerIndex(id);
    return i < 0 ? nullptr : &layers[i];
}

QString AnimDoc::newUid() { return QString("f%1").arg(m_uid++); }

int AnimDoc::addFrame(int at) {
    Frame f;
    f.uid = newUid();
    if (at < 0 || at > frames.size()) at = frames.size();
    frames.insert(at, f);
    return at;
}

const QImage *AnimDoc::cel(int frame, const QString &layerId) const {
    if (frame < 0 || frame >= frames.size()) return nullptr;
    auto it = frames[frame].cels.constFind(layerId);
    return it == frames[frame].cels.constEnd() ? nullptr : &it.value();
}

QImage &AnimDoc::ensureCel(int frame, const QString &layerId) {
    QImage &img = frames[frame].cels[layerId];
    if (img.isNull()) {
        img = QImage(m_w, m_h, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
    }
    return img;
}

void AnimDoc::setCel(int frame, const QString &layerId, const QImage &img) {
    if (img.isNull()) frames[frame].cels.remove(layerId);
    else frames[frame].cels[layerId] = img;
}

void AnimDoc::markDirty(int frame) {
    if (frame >= 0 && frame < frames.size()) {
        m_dirty.insert(frames[frame].uid);
        ++frames[frame].rev;
    }
}

int AnimDoc::frameIndex(const QString &uid) const {
    for (int i = 0; i < frames.size(); ++i)
        if (frames[i].uid == uid) return i;
    return -1;
}

void AnimDoc::notifyPainted(int frame, const QRect &r) {
    markDirty(frame);
    emit painted(frame, r);
}

void AnimDoc::notifyStructure() { emit structureChanged(); }

void putPatch(QImage &dst, const QImage &patch, const QPoint &at) {
    QPainter p(&dst);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.drawImage(at, patch);
}

static QPainter::CompositionMode modeFor(const QString &b) {
    if (b == "multiply") return QPainter::CompositionMode_Multiply;
    if (b == "screen") return QPainter::CompositionMode_Screen;
    if (b == "overlay") return QPainter::CompositionMode_Overlay;
    return QPainter::CompositionMode_SourceOver;
}

void composeFrame(const AnimDoc &doc, int frame, const QRect &rect, QImage &dst, const ComposeOpts &opts) {
    const QRect r = rect.isEmpty() ? QRect(QPoint(0, 0), doc.size()) : rect.intersected(QRect(QPoint(0, 0), doc.size()));
    if (r.isEmpty()) return;
    QPainter p(&dst);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(r, Qt::transparent);
    p.setClipRect(r);
    const QImage *base = nullptr;   // última camada normal sem recorte (a base do recorte)
    for (const LayerDef &l : doc.layers) {
        const bool shown = opts.ignoreVisibility || l.visible;
        if (!shown || (opts.finalOnly && !l.inFinal)) {
            if (!l.clip) base = nullptr;
            continue;
        }
        const QImage *c = doc.cel(frame, l.id);
        if (!l.clip) base = c;
        if (!c) continue;
        p.setOpacity(l.opacity);
        if (l.clip) {
            if (!base) continue;
            QImage tmp = c->copy(r);
            QPainter q(&tmp);
            q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            q.drawImage(QPoint(0, 0), *base, QRect(r));
            q.end();
            p.setCompositionMode(modeFor(l.blend));
            p.drawImage(r.topLeft(), tmp);
        } else {
            p.setCompositionMode(modeFor(l.blend));
            p.drawImage(r, *c, r);
        }
    }
}
