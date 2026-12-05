#include "engine/editor.h"

#include <QSettings>
#include <algorithm>

#include "engine/flood.h"
#include "engine/playback.h"
#include "project/project.h"

Editor::Editor(Project *project, QObject *parent) : QObject(parent), m_project(project) {
    m_all = defaultBrushes();
    m_brush = m_all[1];   // nanquim
    m_smooth.mode = QSettings().value("smooth/mode", "basic").toString();
    m_smooth.distance = QSettings().value("smooth/distance", 50.0).toDouble();
    m_swatches = QSettings().value("swatches", QStringList{"#1d1d1f", "#ffffff", "#ff453a", "#ff9f0a", "#ffd60a", "#30d158", "#0a84ff",
                                                           "#5e5ce6", "#bf5af2", "#ff375f", "#8e5a3c", "#f2c9a0"}).toStringList();
    m_playTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_playTimer, &QTimer::timeout, this, [this] {
        if (!m_doc) { stop(); return; }
        ++m_tick;
        if (m_doc->loop == "once" && m_tick >= m_seq.size()) { stop(); return; }
        setFrame(indexAtTick(m_seq, m_tick, m_doc->loop));
    });
    if (m_project) {
        connect(m_project, &Project::closing, this, &Editor::closeAll);
        connect(m_project, &Project::changed, this, [this] { emit tabsChanged(); emit docChanged(); });
    }
}

Editor::~Editor() {
    if (m_ownsDoc) delete m_doc;
}

// ───────── documento e abas ─────────

void Editor::attach(AnimDoc *d) {
    connect(d, &AnimDoc::painted, this, [this] { emit framesChanged(); emit historyChanged(); });
    connect(d, &AnimDoc::edited, this, [this] { emit framesChanged(); emit historyChanged(); });
    connect(d, &AnimDoc::structureChanged, this, [this] {
        if (m_doc) m_frame = std::clamp(m_frame, 0, int(m_doc->frames.size()) - 1);
        if (!currentLayer() && m_doc && !m_doc->layers.isEmpty()) m_layerId = m_doc->layers.last().id;
        emit layersChanged();
        emit framesChanged();
        emit historyChanged();
        emit frameChanged();
        emit layerChanged();
    });
    connect(&d->history, &History::changed, this, &Editor::historyChanged);
}

void Editor::setDoc(AnimDoc *doc, bool owned) {
    if (m_doc == doc) return;
    stop();
    if (m_doc) m_doc->disconnect(this);
    if (m_doc) m_doc->history.disconnect(this);
    AnimDoc *old = m_doc;
    const bool oldOwned = m_ownsDoc;
    m_doc = doc;
    m_ownsDoc = owned;
    m_frame = 0;
    m_lightbox = -1;
    if (m_doc) {
        attach(m_doc);
        if (!currentLayer() && !m_doc->layers.isEmpty()) m_layerId = m_doc->layers.last().id;
    }
    emit docChanged();
    emit frameChanged();
    emit layerChanged();
    emit layersChanged();
    emit framesChanged();
    emit historyChanged();
    emit animChanged();
    emit onionChanged();
    if (oldOwned) delete old;
}

void Editor::newDocument(int w, int h) { setDoc(new AnimDoc(w, h), true); }

void Editor::saveTabState() {
    if (m_tab >= 0 && m_tab < m_tabs.size()) {
        m_tabs[m_tab].frame = m_frame;
        m_tabs[m_tab].layerId = m_layerId;
    }
}

void Editor::openAnim(const QString &charId, const QString &animId) {
    saveTabState();
    for (int i = 0; i < m_tabs.size(); ++i)
        if (m_tabs[i].charId == charId && m_tabs[i].animId == animId) { activateTab(i); return; }
    Tab t;
    t.charId = charId;
    t.animId = animId;
    m_tabs.push_back(t);
    activateTab(m_tabs.size() - 1);
}

void Editor::activateTab(int i) {
    if (i < 0 || i >= m_tabs.size()) return;
    if (i != m_tab) saveTabState();
    m_tab = i;
    const Tab t = m_tabs[i];
    AnimDoc *d = m_project ? m_project->animation(t.charId, t.animId) : nullptr;
    setDoc(d, false);
    if (d) {
        m_frame = std::clamp(t.frame, 0, int(d->frames.size()) - 1);
        if (!t.layerId.isEmpty() && d->layer(t.layerId)) m_layerId = t.layerId;
        emit frameChanged();
        emit layerChanged();
    }
    emit tabsChanged();
}

void Editor::closeTab(int i) {
    if (i < 0 || i >= m_tabs.size()) return;
    saveTabState();
    m_tabs.removeAt(i);
    if (m_tabs.isEmpty()) {
        m_tab = -1;
        setDoc(nullptr, false);
        emit tabsChanged();
        return;
    }
    if (i < m_tab) { --m_tab; emit tabsChanged(); return; }
    if (i == m_tab) { m_tab = -1; activateTab(std::min(i, int(m_tabs.size()) - 1)); return; }
    emit tabsChanged();
}

void Editor::closeAll() {
    m_tabs.clear();
    m_tab = -1;
    setDoc(nullptr, false);
    emit tabsChanged();
}

QVariantList Editor::tabs() const {
    QVariantList l;
    for (const Tab &t : m_tabs) {
        const QString title = m_project ? m_project->animName(t.charId, t.animId) : t.animId;
        const QString who = m_project ? m_project->charName(t.charId) : t.charId;
        l << QVariantMap{{"title", title}, {"charId", t.charId}, {"animId", t.animId}, {"charName", who}};
    }
    return l;
}

QString Editor::animName() const {
    if (m_tab < 0 || m_tab >= m_tabs.size() || !m_project) return m_doc ? m_doc->name : QString();
    return m_project->animName(m_tabs[m_tab].charId, m_tabs[m_tab].animId);
}

// ───────── estado simples ─────────

void Editor::setFrame(int f) {
    if (!m_doc) return;
    f = std::clamp(f, 0, int(m_doc->frames.size()) - 1);
    if (f == m_frame) return;
    m_frame = f;
    emit frameChanged();
}

void Editor::step(int delta) {
    if (!m_doc) return;
    const int n = m_doc->frames.size();
    setFrame(std::clamp(m_frame + delta, 0, n - 1));
}

void Editor::setLayerId(const QString &id) {
    if (id == m_layerId) return;
    m_layerId = id;
    emit layerChanged();
}

const LayerDef *Editor::currentLayer() const { return m_doc ? m_doc->layer(m_layerId) : nullptr; }

void Editor::setTool(const QString &t) {
    if (t == m_tool) return;
    m_tool = t;
    emit toolChanged();
    emit brushChanged();
}

void Editor::setBrushId(const QString &id) {
    for (const BrushDef &b : m_all)
        if (b.id == id && id != "eraser") {
            if (m_brush.id == id) { if (m_tool == "eraser") setTool("brush"); return; }
            m_gammas[m_brush.id] = m_brush.gamma;
            m_brush = b;
            m_brush.gamma = m_gammas.value(id, b.gamma);
            if (m_tool == "eraser") m_tool = "brush", emit toolChanged();
            emit brushChanged();
            return;
        }
}

double Editor::sizeOf(const QString &id) const {
    if (m_sizes.contains(id)) return m_sizes[id];
    for (const BrushDef &b : m_all)
        if (b.id == id) return b.size;
    return 10;
}

void Editor::setBrushSize(double s) {
    s = std::clamp(s, 1.0, 400.0);
    if (qFuzzyCompare(s, brushSize())) return;
    m_sizes[activeBrushId()] = s;
    emit brushChanged();
}

void Editor::stepBrushSize(double factor) {
    double s = brushSize() * factor;
    if (std::abs(s - brushSize()) < 1) s = brushSize() + (factor > 1 ? 1 : -1);
    setBrushSize(std::round(s));
}

void Editor::setSmoothMode(const QString &m) {
    if (m == m_smooth.mode || !QStringList{"none", "basic", "weighted", "stabilizer"}.contains(m)) return;
    m_smooth.mode = m;
    QSettings().setValue("smooth/mode", m);
    emit smoothChanged();
}

void Editor::setSmoothDistance(double d) {
    d = std::clamp(d, 3.0, 200.0);
    if (qFuzzyCompare(d, m_smooth.distance)) return;
    m_smooth.distance = d;
    QSettings().setValue("smooth/distance", d);
    emit smoothChanged();
}

void Editor::setGamma(double g) {
    g = std::clamp(g, 0.3, 3.0);
    if (qFuzzyCompare(g, m_brush.gamma)) return;
    m_brush.gamma = g;
    emit brushChanged();
}

void Editor::setFillGap(int g) {
    g = std::clamp(g, 0, 12);
    if (g == m_fillGap) return;
    m_fillGap = g;
    emit brushChanged();
}

void Editor::setColor(const QColor &c) {
    if (c == m_color) return;
    m_color = c;
    emit colorChanged();
}

void Editor::addSwatch(const QColor &c) {
    const QString n = c.name();
    m_swatches.removeAll(n);
    m_swatches.prepend(n);
    while (m_swatches.size() > 24) m_swatches.removeLast();
    QSettings().setValue("swatches", m_swatches);
    emit swatchesChanged();
}

BrushDef Editor::currentBrush() const {
    BrushDef b = m_tool == "eraser" ? m_all.last() : m_brush;
    if (m_tool == "eraser") b.gamma = m_gammas.value("eraser", b.gamma);
    b.size = brushSize();
    return b;
}

QVariantList Editor::brushList() const {
    QVariantList l;
    for (const BrushDef &b : m_all)
        if (b.id != "eraser") l << QVariantMap{{"id", b.id}, {"name", b.name}};
    return l;
}

void Editor::setOnion(bool v) { if (v != m_onion) { m_onion = v; emit onionChanged(); } }
void Editor::setOnionBefore(int v) { v = std::clamp(v, 0, 4); if (v != m_onionBefore) { m_onionBefore = v; emit onionChanged(); } }
void Editor::setOnionAfter(int v) { v = std::clamp(v, 0, 4); if (v != m_onionAfter) { m_onionAfter = v; emit onionChanged(); } }

void Editor::toggleLightbox(int i) {
    m_lightbox = m_lightbox == i ? -1 : i;
    emit onionChanged();
}

void Editor::setFps(int v) {
    if (!m_doc) return;
    v = std::clamp(v, 1, 60);
    if (v == m_doc->fps) return;
    m_doc->fps = v;
    if (m_playing) play();
    m_doc->notifyStructure();
    emit animChanged();
}

void Editor::setLoopMode(const QString &m) {
    if (!m_doc || m == m_doc->loop) return;
    m_doc->loop = m;
    m_doc->notifyStructure();
    emit animChanged();
}

void Editor::undo() { if (m_doc) m_doc->history.undo(); }
void Editor::redo() { if (m_doc) m_doc->history.redo(); }

// ───────── camadas ─────────

QVariantList Editor::layers() const {
    QVariantList l;
    if (!m_doc) return l;
    for (const LayerDef &d : m_doc->layers)
        l << QVariantMap{{"id", d.id}, {"name", d.name}, {"visible", d.visible}, {"locked", d.locked}, {"opacity", d.opacity},
                         {"blend", d.blend}, {"clip", d.clip}, {"inFinal", d.inFinal}, {"fillRef", d.fillRef}};
    return l;
}

// Uma edição estrutural (camadas/quadros) desfazível: guarda as listas antes e depois (as imagens são compartilhadas).
void Editor::snapshot(const QString &label, const std::function<void()> &mutate) {
    if (!m_doc) return;
    AnimDoc *d = m_doc;
    const auto beforeF = d->frames;
    const auto beforeL = d->layers;
    const int fb = m_frame;
    const QString lb = m_layerId;
    mutate();
    const auto afterF = d->frames;
    const auto afterL = d->layers;
    const int fa = m_frame;
    const QString la = m_layerId;
    auto apply = [this, d](const QVector<Frame> &f, const QVector<LayerDef> &l, int fr, const QString &layer) {
        d->frames = f;
        d->layers = l;
        if (d == m_doc) {
            m_frame = std::clamp(fr, 0, int(f.size()) - 1);
            m_layerId = d->layer(layer) ? layer : (l.isEmpty() ? QString() : l.last().id);
        }
        d->notifyLayers();
    };
    Command c;
    c.label = label;
    c.bytes = 4096;
    c.undo = [=] { apply(beforeF, beforeL, fb, lb); };
    c.redo = [=] { apply(afterF, afterL, fa, la); };
    d->history.push(std::move(c));
    d->notifyLayers();
}

void Editor::setLayerProp(const QString &id, const QString &prop, const QVariant &value) {
    if (!m_doc) return;
    const int i = m_doc->layerIndex(id);
    if (i < 0) return;
    LayerDef &l = m_doc->layers[i];
    if (prop == "visible") l.visible = value.toBool();
    else if (prop == "locked") l.locked = value.toBool();
    else if (prop == "opacity") l.opacity = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (prop == "blend") l.blend = value.toString();
    else if (prop == "clip") l.clip = value.toBool();
    else if (prop == "inFinal") l.inFinal = value.toBool();
    else if (prop == "fillRef") l.fillRef = value.toBool();
    else if (prop == "name") l.name = value.toString();
    else return;
    m_doc->notifyLayers();
}

void Editor::addLayer(const QString &name) {
    if (!m_doc) return;
    snapshot("Nova camada", [&] {
        QStringList ids;
        for (const LayerDef &l : m_doc->layers) ids << l.id;
        LayerDef l;
        l.name = name.isEmpty() ? QString("Camada %1").arg(m_doc->layers.size() + 1) : name;
        l.id = Project::uniqueSlug(l.name, ids);
        const int at = std::max(0, m_doc->layerIndex(m_layerId)) + 1;
        m_doc->layers.insert(at, l);
        m_layerId = l.id;
    });
}

void Editor::deleteLayer(const QString &id) {
    if (!m_doc || m_doc->layers.size() <= 1 || m_doc->layerIndex(id) < 0) return;
    snapshot("Apagar camada", [&] {
        const int i = m_doc->layerIndex(id);
        m_doc->layers.removeAt(i);
        for (Frame &f : m_doc->frames) f.cels.remove(id);
        if (m_layerId == id) m_layerId = m_doc->layers[std::min(i, int(m_doc->layers.size()) - 1)].id;
    });
}

void Editor::moveLayer(const QString &id, int dir) {
    if (!m_doc) return;
    const int i = m_doc->layerIndex(id), j = i + dir;
    if (i < 0 || j < 0 || j >= m_doc->layers.size()) return;
    snapshot("Mover camada", [&] { m_doc->layers.move(i, j); });
}

void Editor::clearLayer(const QString &id) {
    if (!m_doc) return;
    snapshot("Limpar camada", [&] { m_doc->frames[m_frame].cels.remove(id); });
}

// ───────── quadros ─────────

QVariantList Editor::frames() const {
    QVariantList l;
    if (!m_doc) return l;
    for (int i = 0; i < m_doc->frames.size(); ++i) {
        const Frame &f = m_doc->frames[i];
        l << QVariantMap{{"uid", f.uid}, {"index", i}, {"hold", f.hold}, {"hasPivot", f.hasPivot}, {"rev", f.rev}};
    }
    return l;
}

QString Editor::thumbUrl(int i) const {
    if (!m_doc || i < 0 || i >= m_doc->frames.size()) return {};
    return QString("image://frame/%1/%2/%3").arg(i).arg(m_doc->frames[i].rev).arg(m_doc->frames[i].uid);
}

void Editor::addFrame(int at, int copyFrom, bool mirror) {
    if (!m_doc) return;
    snapshot(copyFrom >= 0 ? "Duplicar quadro" : "Novo quadro", [&] {
        const int pos = std::clamp(at < 0 ? m_frame + 1 : at, 0, int(m_doc->frames.size()));
        Frame f;
        f.uid = m_doc->newUid();
        if (copyFrom >= 0 && copyFrom < m_doc->frames.size()) {
            const Frame &src = m_doc->frames[copyFrom];
            f.hold = src.hold;
            f.hasPivot = src.hasPivot;
            f.pivot = src.pivot;
            f.strokes = src.strokes;
            for (auto it = src.cels.begin(); it != src.cels.end(); ++it)
                f.cels[it.key()] = mirror ? it.value().flipped(Qt::Horizontal) : it.value();
        }
        m_doc->frames.insert(pos, f);
        m_frame = pos;
    });
}

void Editor::deleteFrame(int i) {
    if (!m_doc || m_doc->frames.size() <= 1 || i < 0 || i >= m_doc->frames.size()) return;
    snapshot("Apagar quadro", [&] {
        m_doc->frames.removeAt(i);
        m_frame = std::clamp(m_frame > i ? m_frame - 1 : m_frame, 0, int(m_doc->frames.size()) - 1);
    });
}

void Editor::clearFrame(int i) {
    if (!m_doc || i < 0 || i >= m_doc->frames.size()) return;
    snapshot("Limpar quadro", [&] {
        m_doc->frames[i].cels.clear();
        m_doc->frames[i].strokes.clear();
    });
}

void Editor::moveFrame(int from, int to) {
    if (!m_doc || from == to || from < 0 || to < 0 || from >= m_doc->frames.size() || to >= m_doc->frames.size()) return;
    snapshot("Mover quadro", [&] {
        m_doc->frames.move(from, to);
        m_frame = to;
    });
}

void Editor::setHold(int i, int hold) {
    if (!m_doc || i < 0 || i >= m_doc->frames.size()) return;
    hold = std::clamp(hold, 1, 99);
    if (hold == m_doc->frames[i].hold) return;
    snapshot("Duração do quadro", [&] { m_doc->frames[i].hold = hold; });
}

void Editor::setFramePivot(int i, double x, double y, bool has) {
    if (!m_doc || i < 0 || i >= m_doc->frames.size()) return;
    snapshot("Pivô do quadro", [&] {
        m_doc->frames[i].hasPivot = has;
        m_doc->frames[i].pivot = QPointF(x, y);
    });
}

// ───────── reprodução ─────────

void Editor::play() {
    if (!m_doc) return;
    m_seq = playbackSequence(m_doc->frames, m_doc->loop);
    m_tick = std::max<qint64>(0, m_seq.indexOf(m_frame));
    m_playTimer.start(std::max(1, 1000 / m_doc->fps));
    if (!m_playing) { m_playing = true; emit playingChanged(); }
}

void Editor::stop() {
    m_playTimer.stop();
    if (m_playing) { m_playing = false; emit playingChanged(); }
}

// ───────── ferramentas num ponto ─────────

void Editor::fillAt(double x, double y) {
    if (!m_doc) return;
    const LayerDef *l = currentLayer();
    if (!l || l->locked || !l->visible) { emit message("A camada está travada ou escondida"); return; }
    const int w = m_doc->width(), h = m_doc->height();
    QVector<uchar> alpha(w * h, 0);
    bool any = false;
    auto addAlpha = [&](const QImage *img) {
        if (!img) return;
        any = true;
        for (int yy = 0; yy < h; ++yy) {
            const QRgb *row = reinterpret_cast<const QRgb *>(img->constScanLine(yy));
            for (int xx = 0; xx < w; ++xx) alpha[yy * w + xx] = std::max<uchar>(alpha[yy * w + xx], qAlpha(row[xx]));
        }
    };
    for (const LayerDef &d : m_doc->layers)
        if (d.fillRef) addAlpha(m_doc->cel(m_frame, d.id));
    if (!any) addAlpha(m_doc->cel(m_frame, l->id));
    const FillResult r = fillRegion(alpha, w, h, int(x), int(y), m_fillGap);
    if (r.bbox.isEmpty()) return;
    QImage &cel = m_doc->ensureCel(m_frame, l->id);
    const QImage beforePatch = cel.copy(r.bbox);
    const QRgb px = qPremultiply(m_color.rgba() | 0xff000000);
    for (int yy = r.bbox.top(); yy <= r.bbox.bottom(); ++yy) {
        QRgb *row = reinterpret_cast<QRgb *>(cel.scanLine(yy));
        for (int xx = r.bbox.left(); xx <= r.bbox.right(); ++xx)
            if (r.mask[yy * w + xx]) row[xx] = px;
    }
    const QImage afterPatch = cel.copy(r.bbox);
    AnimDoc *d = m_doc;
    const QString uid = d->frames[m_frame].uid, layer = l->id;
    const QRect rect = r.bbox;
    Command c;
    c.label = "Balde de tinta";
    c.bytes = beforePatch.sizeInBytes() * 2;
    c.undo = [=] {
        const int f = d->frameIndex(uid);
        if (f < 0) return;
        putPatch(d->ensureCel(f, layer), beforePatch, rect.topLeft());
        d->notifyPainted(f, rect);
        d->notifyEdited(f);
    };
    c.redo = [=] {
        const int f = d->frameIndex(uid);
        if (f < 0) return;
        putPatch(d->ensureCel(f, layer), afterPatch, rect.topLeft());
        d->notifyPainted(f, rect);
        d->notifyEdited(f);
    };
    d->history.push(std::move(c));
    d->notifyPainted(m_frame, rect);
    d->notifyEdited(m_frame);
}

bool Editor::pickAt(double x, double y) {
    if (!m_doc) return false;
    const int px = int(x), py = int(y);
    if (px < 0 || py < 0 || px >= m_doc->width() || py >= m_doc->height()) return false;
    QImage tmp(m_doc->size(), QImage::Format_ARGB32_Premultiplied);
    composeFrame(*m_doc, m_frame, QRect(px, py, 1, 1), tmp);
    const QColor c = tmp.pixelColor(px, py);
    if (c.alpha() == 0) return false;
    setColor(QColor(c.red(), c.green(), c.blue()));
    return true;
}
