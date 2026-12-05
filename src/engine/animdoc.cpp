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

int AnimDoc::groupIndex(const QString &id) const {
    for (int i = 0; i < groups.size(); ++i)
        if (groups[i].id == id) return i;
    return -1;
}

const GroupDef *AnimDoc::group(const QString &id) const {
    if (id.isEmpty()) return nullptr;
    const int i = groupIndex(id);
    return i < 0 ? nullptr : &groups[i];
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

// A camada entra neste contexto?
static bool shownIn(const AnimDoc &doc, const Frame &fr, const LayerDef &l, ComposeOpts::Ctx ctx) {
    if (fr.hidden.contains(l.id)) return false;
    if (ctx == ComposeOpts::Export) return l.inFinal;
    if (ctx == ComposeOpts::Playback) return l.showPlayback;
    if (!doc.solo.isEmpty()) return l.id == doc.solo;
    const GroupDef *g = doc.group(l.group);
    if (!l.visible || (g && !g->visible)) return false;
    return ctx != ComposeOpts::Onion || l.showOnion;
}

void composeFrame(const AnimDoc &doc, int frame, const QRect &rect, QImage &dst, const ComposeOpts &opts) {
    const QRect r = rect.isEmpty() ? QRect(QPoint(0, 0), doc.size()) : rect.intersected(QRect(QPoint(0, 0), doc.size()));
    if (r.isEmpty() || frame < 0 || frame >= doc.frames.size()) {
        if (!r.isEmpty()) { QPainter p(&dst); p.setCompositionMode(QPainter::CompositionMode_Source); p.fillRect(r, Qt::transparent); }
        return;
    }
    const Frame &fr = doc.frames[frame];
    const bool screen = opts.ctx == ComposeOpts::Screen;
    const QVector<LayerDef> &L = doc.layers;

    // desenha as camadas [from, to) sobre p; `base` é a última camada normal sem recorte (a base do recorte)
    auto drawRun = [&](QPainter &p, int from, int to) {
        const QImage *base = nullptr;
        for (int i = from; i < to; ++i) {
            const LayerDef &l = L[i];
            if (!shownIn(doc, fr, l, opts.ctx)) {
                if (!l.clip) base = nullptr;
                continue;
            }
            const QImage *c = doc.cel(frame, l.id);
            if (!l.clip) base = c;
            if (!c) continue;
            double op = l.opacity;
            if (screen) {
                op *= l.viewOpacity;
                if (!doc.focusId.isEmpty() && l.id != doc.focusId) op *= 0.3;   // destaca a camada atual
            }
            p.setOpacity(op);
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
    };

    QPainter p(&dst);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(r, Qt::transparent);
    p.setClipRect(r);
    for (int i = 0; i < L.size();) {
        const GroupDef *g = doc.group(L[i].group);
        int j = i;
        while (j < L.size() && (doc.group(L[j].group) ? L[j].group == L[i].group : g == nullptr)) ++j;
        if (!g || g->opacity >= 0.999) {
            drawRun(p, i, j);   // a base do recorte vale dentro do trecho (e dentro do grupo)
        } else {
            // o grupo é composto à parte e só então mistura com a opacidade dele
            QImage tmp(doc.size(), QImage::Format_ARGB32_Premultiplied);
            {
                QPainter q(&tmp);
                q.setCompositionMode(QPainter::CompositionMode_Source);
                q.fillRect(r, Qt::transparent);
                q.setClipRect(r);
                drawRun(q, i, j);
            }
            p.setOpacity(g->opacity);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            p.drawImage(r, tmp, r);
        }
        i = j;
    }
}

QTransform AnimDoc::resizeCanvas(int w, int h, const QString &mode, double ax, double ay) {
    QTransform t;
    double s = 1;
    if (mode == "scale") {
        s = std::min(double(w) / m_w, double(h) / m_h);
        t.translate((w - m_w * s) / 2, (h - m_h * s) / 2);
        t.scale(s, s);
    } else {
        t.translate(std::round((w - m_w) * ax), std::round((h - m_h) * ay));
    }
    for (Frame &f : frames) {
        for (auto it = f.cels.begin(); it != f.cels.end(); ++it) {
            QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
            out.fill(Qt::transparent);
            QPainter p(&out);
            p.setRenderHint(QPainter::SmoothPixmapTransform, mode == "scale" && s != 1);
            p.setTransform(t);
            p.drawImage(0, 0, it.value());
            it.value() = out;
        }
        if (f.hasPivot) f.pivot = t.map(f.pivot);
        for (BoxDef &b : f.boxes) {
            const QPointF o = t.map(QPointF(b.x, b.y));
            b.x = std::round(o.x());
            b.y = std::round(o.y());
            b.w = std::round(b.w * s);
            b.h = std::round(b.h * s);
        }
        f.strokes.clear();   // os traços guardados eram do tamanho antigo
        ++f.rev;
    }
    m_w = w;
    m_h = h;
    history.clear();
    for (int i = 0; i < frames.size(); ++i) markDirty(i);
    return t;
}
