#include "engine/editor.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QPainter>
#include <QUrl>
#include <QSettings>
#include <algorithm>

static void dropEmptyGroups(AnimDoc *d);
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
        connect(m_project, &Project::closing, this, [this] { commitSelection(); });
        connect(m_project, &Project::aboutToSave, this, [this] { commitSelection(); });
        connect(m_project, &Project::closing, this, &Editor::closeAll);
        connect(m_project, &Project::changed, this, [this] { emit tabsChanged(); emit docChanged(); });
    }
}

Editor::~Editor() {
    if (m_ownsDoc) delete m_doc;
}

// ───────── documento e abas ─────────

void Editor::attach(AnimDoc *d) {
    connect(d, &AnimDoc::displayChanged, this, [this] { emit layersChanged(); });
    connect(d, &AnimDoc::painted, this, [this] { emit framesChanged(); emit historyChanged(); });
    connect(d, &AnimDoc::edited, this, [this] { emit framesChanged(); emit historyChanged(); });
    connect(d, &AnimDoc::structureChanged, this, [this] {
        if (m_doc) m_frame = std::clamp(m_frame, 0, int(m_doc->frames.size()) - 1);
        if (!currentLayer() && m_doc && !m_doc->layers.isEmpty()) m_layerId = m_doc->layers.last().id;
        emit layersChanged();
        emit hiddenHereChanged();
        emit boxesChanged();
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
        m_doc->focusId = m_focus ? m_layerId : QString();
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
    if (f != m_frame) commitSelection();
    if (!m_doc) return;
    f = std::clamp(f, 0, int(m_doc->frames.size()) - 1);
    if (f == m_frame) return;
    m_frame = f;
    m_selBox = -1;
    emit frameChanged();
    emit hiddenHereChanged();
    emit boxesChanged();
}

void Editor::step(int delta) {
    if (!m_doc) return;
    const int n = m_doc->frames.size();
    setFrame(std::clamp(m_frame + delta, 0, n - 1));
}

void Editor::setLayerId(const QString &id) {
    if (id != m_layerId) commitSelection();
    if (id == m_layerId) return;
    m_layerId = id;
    emit layerChanged();
    if (m_focus && m_doc) { m_doc->focusId = id; m_doc->notifyDisplay(); }
}

const LayerDef *Editor::currentLayer() const { return m_doc ? m_doc->layer(m_layerId) : nullptr; }

void Editor::setTool(const QString &t) {
    if (t == m_tool) return;
    if (t != "select") commitSelection();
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

void Editor::undo() {
    if (m_selActive) { cancelSelection(); return; }   // desfazer com algo flutuando solta o que estava sendo mexido
    if (m_doc) m_doc->history.undo();
}
void Editor::redo() { if (m_doc) m_doc->history.redo(); }

// ───────── camadas ─────────

static QVariantMap layerMap(const LayerDef &d) {
    return {{"id", d.id}, {"name", d.name}, {"visible", d.visible}, {"locked", d.locked}, {"opacity", d.opacity},
            {"blend", d.blend}, {"clip", d.clip}, {"inFinal", d.inFinal}, {"fillRef", d.fillRef},
            {"showOnion", d.showOnion}, {"showPlayback", d.showPlayback}, {"viewOpacity", d.viewOpacity}, {"group", d.group}};
}

QVariantList Editor::layers() const {
    QVariantList l;
    if (!m_doc) return l;
    for (const LayerDef &d : m_doc->layers) l << layerMap(d);
    return l;
}

// A lista do painel, de cima para baixo: cabeçalhos de grupo seguidos das camadas deles (a menos que recolhidos).
QVariantList Editor::layerRows() const {
    QVariantList rows;
    if (!m_doc) return rows;
    const auto &L = m_doc->layers;
    QSet<QString> seen;
    for (int i = L.size() - 1; i >= 0; --i) {
        const LayerDef &l = L[i];
        const GroupDef *g = m_doc->group(l.group);
        if (g && !seen.contains(g->id)) {
            seen.insert(g->id);
            int n = 0;
            bool cur = false;
            for (const LayerDef &x : L)
                if (x.group == g->id) { ++n; cur |= x.id == m_layerId; }
            rows << QVariantMap{{"kind", "group"}, {"id", g->id}, {"name", g->name}, {"visible", g->visible}, {"locked", g->locked},
                                {"opacity", g->opacity}, {"collapsed", g->collapsed}, {"count", n}, {"hasCurrent", cur}};
        }
        if (g && g->collapsed) continue;
        QVariantMap m = layerMap(l);
        m["kind"] = "layer";
        m["indent"] = g != nullptr;
        rows << m;
    }
    return rows;
}

QVariantList Editor::groupList() const {
    QVariantList l;
    if (!m_doc) return l;
    for (const GroupDef &g : m_doc->groups) l << QVariantMap{{"id", g.id}, {"name", g.name}};
    return l;
}

QStringList Editor::viewNames() const {
    QStringList n;
    if (m_doc)
        for (const ViewDef &v : m_doc->views) n << v.name;
    return n;
}

QStringList Editor::hiddenHere() const {
    if (!m_doc || m_frame < 0 || m_frame >= m_doc->frames.size()) return {};
    QStringList l(m_doc->frames[m_frame].hidden.begin(), m_doc->frames[m_frame].hidden.end());
    l.sort();
    return l;
}

bool Editor::paintable(const LayerDef &l) const {
    if (!m_doc || l.locked) return false;
    const GroupDef *g = m_doc->group(l.group);
    if (g && g->locked) return false;
    if (m_frame >= 0 && m_frame < m_doc->frames.size() && m_doc->frames[m_frame].hidden.contains(l.id)) return false;
    if (!m_doc->solo.isEmpty()) return l.id == m_doc->solo;
    return l.visible && (!g || g->visible);
}

void Editor::setFocusMode(bool v) {
    if (v == m_focus) return;
    m_focus = v;
    if (m_doc) {
        m_doc->focusId = v ? m_layerId : QString();
        m_doc->notifyDisplay();
    } else {
        emit layersChanged();
    }
}

// Uma edição estrutural (camadas/quadros) desfazível: guarda as listas antes e depois (as imagens são compartilhadas).
void Editor::snapshot(const QString &label, const std::function<void()> &mutate) {
    commitSelection();
    if (!m_doc) return;
    AnimDoc *d = m_doc;
    const auto beforeF = d->frames;
    const auto beforeL = d->layers;
    const auto beforeG = d->groups;
    const int fb = m_frame;
    const QString lb = m_layerId;
    mutate();
    const auto afterF = d->frames;
    const auto afterL = d->layers;
    const auto afterG = d->groups;
    const int fa = m_frame;
    const QString la = m_layerId;
    auto apply = [this, d](const QVector<Frame> &f, const QVector<LayerDef> &l, const QVector<GroupDef> &g, int fr, const QString &layer) {
        d->frames = f;
        d->layers = l;
        d->groups = g;
        if (d == m_doc) {
            m_frame = std::clamp(fr, 0, int(f.size()) - 1);
            m_layerId = d->layer(layer) ? layer : (l.isEmpty() ? QString() : l.last().id);
        }
        d->notifyLayers();
    };
    Command c;
    c.label = label;
    c.bytes = 4096;
    c.undo = [=] { apply(beforeF, beforeL, beforeG, fb, lb); };
    c.redo = [=] { apply(afterF, afterL, afterG, fa, la); };
    d->history.push(std::move(c));
    d->notifyLayers();
}

void Editor::setLayerProp(const QString &id, const QString &prop, const QVariant &value) {
    if (!m_doc) return;
    const int i = m_doc->layerIndex(id);
    if (i < 0) return;
    LayerDef &l = m_doc->layers[i];
    bool onlyView = false;   // só exibição: não reescreve quadros
    if (prop == "visible") { l.visible = value.toBool(); onlyView = true; }
    else if (prop == "showOnion") { l.showOnion = value.toBool(); onlyView = true; }
    else if (prop == "showPlayback") { l.showPlayback = value.toBool(); onlyView = true; }
    else if (prop == "viewOpacity") { l.viewOpacity = std::clamp(value.toDouble(), 0.0, 1.0); onlyView = true; }
    else if (prop == "locked") l.locked = value.toBool();
    else if (prop == "opacity") l.opacity = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (prop == "blend") l.blend = value.toString();
    else if (prop == "clip") l.clip = value.toBool();
    else if (prop == "inFinal") l.inFinal = value.toBool();
    else if (prop == "fillRef") l.fillRef = value.toBool();
    else if (prop == "name") l.name = value.toString();
    else return;
    if (onlyView) m_doc->notifyView();
    else m_doc->notifyLayers();
}

void Editor::addLayer(const QString &name) {
    if (!m_doc) return;
    snapshot("Nova camada", [&] {
        QStringList ids;
        for (const LayerDef &l : m_doc->layers) ids << l.id;
        LayerDef l;
        l.name = name.isEmpty() ? QString("Camada %1").arg(m_doc->layers.size() + 1) : name;
        l.id = Project::uniqueSlug(l.name, ids);
        if (const LayerDef *cur = m_doc->layer(m_layerId)) l.group = cur->group;   // nasce no mesmo grupo da atual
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
        dropEmptyGroups(m_doc);
    });
}

// Grupos vazios não existem: some o grupo quando sua última camada sai.
static void dropEmptyGroups(AnimDoc *d) {
    for (int i = d->groups.size() - 1; i >= 0; --i) {
        bool used = false;
        for (const LayerDef &l : d->layers) used |= l.group == d->groups[i].id;
        if (!used) d->groups.removeAt(i);
    }
}

// [primeira, última] das camadas do grupo (são contíguas); {-1,-1} se não há.
static QPair<int, int> runOf(const AnimDoc *d, const QString &g) {
    int a = -1, b = -1;
    for (int i = 0; i < d->layers.size(); ++i)
        if (d->layers[i].group == g) { if (a < 0) a = i; b = i; }
    return {a, b};
}

// Sobe/desce uma camada. Camada solta salta o grupo inteiro; camada de grupo que passa da borda dele sai do grupo.
void Editor::moveLayer(const QString &id, int dir) {
    if (!m_doc || (dir != 1 && dir != -1)) return;
    const int i = m_doc->layerIndex(id), j = i + dir;
    if (i < 0 || j < 0 || j >= m_doc->layers.size()) return;
    snapshot("Mover camada", [&] {
        auto &L = m_doc->layers;
        if (L[i].group.isEmpty()) {
            int k = j;
            if (!L[j].group.isEmpty())
                while (k + dir >= 0 && k + dir < L.size() && L[k + dir].group == L[j].group) k += dir;
            L.move(i, k);
        } else {
            if (L[j].group != L[i].group) L[i].group.clear();
            L.move(i, j);
        }
        dropEmptyGroups(m_doc);
    });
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
        l << QVariantMap{{"uid", f.uid}, {"index", i}, {"hold", f.hold}, {"hasPivot", f.hasPivot}, {"onion", !f.noOnion}, {"rev", f.rev}};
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

void Editor::setFrameOnion(int i, bool on) {
    if (!m_doc || i < 0 || i >= m_doc->frames.size() || m_doc->frames[i].noOnion == !on) return;
    snapshot(on ? "Mostrar quadro no papel vegetal" : "Ocultar quadro do papel vegetal", [&] { m_doc->frames[i].noOnion = !on; });
    emit layersChanged();   // refaz o papel vegetal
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

// Pinta a região fechada que contém (x, y) neste quadro; devolve o retângulo alterado (vazio = nada a pintar).
// As camadas "parede do balde" (ou a própria, se não houver) fecham a região.
static QRect fillOneFrame(AnimDoc *doc, int frame, const LayerDef &target, double x, double y, int gap, const QColor &color) {
    const int w = doc->width(), h = doc->height();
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
    for (const LayerDef &d : doc->layers)
        if (d.fillRef) addAlpha(doc->cel(frame, d.id));
    if (!any) addAlpha(doc->cel(frame, target.id));
    const FillResult r = fillRegion(alpha, w, h, int(x), int(y), gap);
    if (r.bbox.isEmpty()) return {};
    QImage &cel = doc->ensureCel(frame, target.id);
    const QRgb px = qPremultiply(color.rgba() | 0xff000000);
    for (int yy = r.bbox.top(); yy <= r.bbox.bottom(); ++yy) {
        QRgb *row = reinterpret_cast<QRgb *>(cel.scanLine(yy));
        for (int xx = r.bbox.left(); xx <= r.bbox.right(); ++xx)
            if (r.mask[yy * w + xx]) row[xx] = px;
    }
    return r.bbox;
}

void Editor::fillAt(double x, double y) {
    if (!m_doc) return;
    const LayerDef *l = currentLayer();
    if (!l || !paintable(*l)) { emit message("A camada está travada ou escondida"); return; }
    if (m_fillAll) { fillAllFramesAt(x, y); return; }
    QImage &cel0 = m_doc->ensureCel(m_frame, l->id);
    const QImage whole = cel0;   // cópia (compartilhada) para o desfazer
    const QRect rect = fillOneFrame(m_doc, m_frame, *l, x, y, m_fillGap, m_color);
    if (rect.isEmpty()) return;
    const QImage beforePatch = whole.copy(rect);
    const QImage afterPatch = m_doc->ensureCel(m_frame, l->id).copy(rect);
    AnimDoc *d = m_doc;
    const QString uid = d->frames[m_frame].uid, layer = l->id;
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

// Pinta o mesmo ponto em todos os quadros (cada um com a própria linha como parede): colorir uma animação inteira de uma vez.
void Editor::fillAllFramesAt(double x, double y) {
    if (!m_doc) return;
    const LayerDef *l = currentLayer();
    if (!l || !paintable(*l)) { emit message("A camada está travada ou escondida"); return; }
    const LayerDef target = *l;
    int painted = 0;
    snapshot("Balde em todos os quadros", [&] {
        for (int i = 0; i < m_doc->frames.size(); ++i) {
            if (m_doc->frames[i].hidden.contains(target.id)) continue;
            // o quadro precisa ter a linha no ponto livre: se o ponto cai sobre a própria parede, não pinta
            const QRect r = fillOneFrame(m_doc, i, target, x, y, m_fillGap, m_color);
            if (r.isEmpty()) continue;
            ++painted;
            ++m_doc->frames[i].rev;
            m_doc->markDirty(i);
        }
    });
    if (!painted) emit message("Nada para pintar nesse ponto");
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

// ───────── visibilidade das camadas ─────────

void Editor::soloLayer(const QString &id) {
    if (!m_doc || !m_doc->layer(id)) return;
    m_doc->solo = m_doc->solo == id ? QString() : id;
    m_doc->notifyDisplay();
}

void Editor::setAllVisible(bool v) {
    if (!m_doc) return;
    m_doc->solo.clear();
    for (LayerDef &l : m_doc->layers) l.visible = v;
    for (GroupDef &g : m_doc->groups) g.visible = v;
    m_doc->notifyView();
}

void Editor::showOnlyLayer(const QString &id) {
    if (!m_doc || !m_doc->layer(id)) return;
    m_doc->solo.clear();
    const QString grp = m_doc->layer(id)->group;
    for (LayerDef &l : m_doc->layers) l.visible = l.id == id;
    for (GroupDef &g : m_doc->groups) g.visible = g.id == grp;
    m_doc->notifyView();
}

void Editor::invertVisibility() {
    if (!m_doc) return;
    m_doc->solo.clear();
    for (LayerDef &l : m_doc->layers) l.visible = !l.visible;
    m_doc->notifyView();
}

void Editor::toggleLayerAt(int n) {
    if (!m_doc || n < 1 || n > m_doc->layers.size()) return;
    LayerDef &l = m_doc->layers[m_doc->layers.size() - n];
    l.visible = !l.visible;
    m_doc->notifyView();
}

// ───────── vistas ─────────

void Editor::saveView(const QString &name) {
    if (!m_doc || name.trimmed().isEmpty()) return;
    ViewDef v;
    v.name = name.trimmed();
    for (const LayerDef &l : m_doc->layers) v.layers.push_back({l.id, l.visible, l.viewOpacity});
    for (const GroupDef &g : m_doc->groups) v.groups.push_back({g.id, g.visible});
    for (ViewDef &old : m_doc->views)
        if (old.name.compare(v.name, Qt::CaseInsensitive) == 0) { old = v; m_doc->notifyView(); return; }
    m_doc->views.push_back(v);
    m_doc->notifyView();
}

void Editor::applyView(int i) {
    if (!m_doc || i < 0 || i >= m_doc->views.size()) return;
    const ViewDef v = m_doc->views[i];
    m_doc->solo.clear();
    for (const ViewDef::L &e : v.layers) {
        const int k = m_doc->layerIndex(e.id);
        if (k < 0) continue;
        m_doc->layers[k].visible = e.visible;
        m_doc->layers[k].viewOpacity = e.viewOpacity;
    }
    for (const ViewDef::G &e : v.groups) {
        const int k = m_doc->groupIndex(e.id);
        if (k >= 0) m_doc->groups[k].visible = e.visible;
    }
    m_doc->notifyView();
}

void Editor::deleteView(int i) {
    if (!m_doc || i < 0 || i >= m_doc->views.size()) return;
    m_doc->views.removeAt(i);
    m_doc->notifyView();
}

// ───────── grupos ─────────

void Editor::createGroup(const QString &name, const QString &layerId) {
    if (!m_doc) return;
    const QString lid = layerId.isEmpty() ? m_layerId : layerId;
    if (!m_doc->layer(lid)) return;
    snapshot("Novo grupo", [&] {
        QStringList ids;
        for (const GroupDef &g : m_doc->groups) ids << g.id;
        for (const LayerDef &l : m_doc->layers) ids << l.id;
        GroupDef g;
        g.name = name.isEmpty() ? QString("Grupo %1").arg(m_doc->groups.size() + 1) : name;
        g.id = Project::uniqueSlug(g.name, ids);
        m_doc->groups.push_back(g);
        m_doc->layers[m_doc->layerIndex(lid)].group = g.id;
        dropEmptyGroups(m_doc);
    });
}

void Editor::ungroup(const QString &id) {
    if (!m_doc || !m_doc->group(id)) return;
    snapshot("Desagrupar", [&] {
        for (LayerDef &l : m_doc->layers)
            if (l.group == id) l.group.clear();
        dropEmptyGroups(m_doc);
    });
}

void Editor::setLayerGroup(const QString &layerId, const QString &groupId) {
    if (!m_doc) return;
    const int i = m_doc->layerIndex(layerId);
    if (i < 0 || m_doc->layers[i].group == groupId || (!groupId.isEmpty() && !m_doc->group(groupId))) return;
    snapshot(groupId.isEmpty() ? "Tirar do grupo" : "Mover para o grupo", [&] {
        auto &L = m_doc->layers;
        const QString old = L[i].group;
        LayerDef me = L.takeAt(i);
        me.group = groupId;
        int at;
        if (!groupId.isEmpty()) {
            const auto r = runOf(m_doc, groupId);
            at = r.second >= 0 ? r.second + 1 : i;   // fica no topo do grupo
        } else {
            const auto r = runOf(m_doc, old);
            at = r.second >= 0 ? r.second + 1 : i;   // sai logo acima do grupo
        }
        L.insert(std::clamp(at, 0, int(L.size())), me);
        dropEmptyGroups(m_doc);
    });
}

void Editor::setGroupProp(const QString &id, const QString &prop, const QVariant &value) {
    if (!m_doc) return;
    const int i = m_doc->groupIndex(id);
    if (i < 0) return;
    GroupDef &g = m_doc->groups[i];
    bool onlyView = false;
    if (prop == "visible") { g.visible = value.toBool(); onlyView = true; }
    else if (prop == "collapsed") { g.collapsed = value.toBool(); onlyView = true; }
    else if (prop == "locked") g.locked = value.toBool();
    else if (prop == "opacity") g.opacity = std::clamp(value.toDouble(), 0.0, 1.0);
    else if (prop == "name") g.name = value.toString();
    else return;
    if (onlyView) m_doc->notifyView();
    else m_doc->notifyLayers();
}

void Editor::moveGroup(const QString &id, int dir) {
    if (!m_doc || (dir != 1 && dir != -1)) return;
    const auto r = runOf(m_doc, id);
    if (r.first < 0) return;
    auto &L = m_doc->layers;
    // a unidade vizinha: uma camada solta ou o grupo inteiro
    const int n = dir > 0 ? r.second + 1 : r.first - 1;
    if (n < 0 || n >= L.size()) return;
    int u0 = n, u1 = n;
    if (!L[n].group.isEmpty()) {
        const auto o = runOf(m_doc, L[n].group);
        u0 = o.first;
        u1 = o.second;
    }
    snapshot("Mover grupo", [&] {
        if (dir > 0) std::rotate(L.begin() + r.first, L.begin() + r.second + 1, L.begin() + u1 + 1);
        else std::rotate(L.begin() + u0, L.begin() + r.first, L.begin() + r.second + 1);
    });
}

// ───────── camada escondida só em certos quadros ─────────

void Editor::setCelHidden(const QString &layerId, bool hidden) {
    if (!m_doc || !m_doc->layer(layerId) || m_frame >= m_doc->frames.size()) return;
    snapshot(hidden ? "Esconder camada neste quadro" : "Mostrar camada neste quadro", [&] {
        Frame &f = m_doc->frames[m_frame];
        if (hidden) f.hidden.insert(layerId);
        else f.hidden.remove(layerId);
        ++f.rev;
        m_doc->markDirty(m_frame);
    });
}

void Editor::showOnlyHere(const QString &layerId) {
    if (!m_doc || !m_doc->layer(layerId)) return;
    snapshot("Mostrar camada só neste quadro", [&] {
        for (int i = 0; i < m_doc->frames.size(); ++i) {
            Frame &f = m_doc->frames[i];
            if (i == m_frame) f.hidden.remove(layerId);
            else f.hidden.insert(layerId);
            ++f.rev;
            m_doc->markDirty(i);
        }
    });
}

void Editor::showInAllFrames(const QString &layerId) {
    if (!m_doc || !m_doc->layer(layerId)) return;
    snapshot("Mostrar camada em todos os quadros", [&] {
        for (int i = 0; i < m_doc->frames.size(); ++i) {
            Frame &f = m_doc->frames[i];
            if (f.hidden.remove(layerId)) { ++f.rev; m_doc->markDirty(i); }
        }
    });
}

// ───────── caixas do quadro ─────────

QVariantList Editor::boxes() const {
    QVariantList l;
    if (!m_doc || m_frame < 0 || m_frame >= m_doc->frames.size()) return l;
    int i = 0;
    for (const BoxDef &b : m_doc->frames[m_frame].boxes)
        l << QVariantMap{{"index", i++}, {"kind", b.kind}, {"name", b.name}, {"x", b.x}, {"y", b.y}, {"w", b.w}, {"h", b.h}, {"point", b.isPoint()}};
    return l;
}

const BoxDef *Editor::box(int i) const {
    if (!m_doc || m_frame < 0 || m_frame >= m_doc->frames.size()) return nullptr;
    const auto &b = m_doc->frames[m_frame].boxes;
    return i >= 0 && i < b.size() ? &b[i] : nullptr;
}

void Editor::setBoxKind(const QString &k) {
    if (k == m_boxKind || !QStringList{"hit", "hurt", "attach", "event"}.contains(k)) return;
    m_boxKind = k;
    emit boxesChanged();
}

void Editor::setSelectedBox(int i) {
    if (i == m_selBox) return;
    m_selBox = i;
    emit boxesChanged();
}

int Editor::addBox(const QString &kind, double x, double y, double w, double h) {
    if (!m_doc || m_frame >= m_doc->frames.size()) return -1;
    int idx = -1;
    snapshot("Nova caixa", [&] {
        auto &bs = m_doc->frames[m_frame].boxes;
        BoxDef b;
        b.kind = kind;
        b.x = std::round(x);
        b.y = std::round(y);
        b.w = (kind == "attach" || kind == "event") ? 0 : std::max(1.0, std::round(w));
        b.h = (kind == "attach" || kind == "event") ? 0 : std::max(1.0, std::round(h));
        int n = 1;
        for (const BoxDef &o : bs) n += o.kind == kind;
        b.name = (kind == "hit" ? "hit" : kind == "hurt" ? "hurt" : kind == "attach" ? "encaixe" : "evento") + QString::number(n);
        bs.push_back(b);
        idx = bs.size() - 1;
        ++m_doc->frames[m_frame].rev;
        m_doc->markDirty(m_frame);
    });
    m_selBox = idx;
    emit boxesChanged();
    return idx;
}

void Editor::removeBox(int i) {
    if (!box(i)) return;
    snapshot("Apagar caixa", [&] {
        m_doc->frames[m_frame].boxes.removeAt(i);
        m_doc->markDirty(m_frame);
    });
    m_selBox = -1;
    emit boxesChanged();
}

void Editor::renameBox(int i, const QString &name) {
    if (!box(i) || box(i)->name == name) return;
    snapshot("Renomear caixa", [&] {
        m_doc->frames[m_frame].boxes[i].name = name;
        m_doc->markDirty(m_frame);
    });
    emit boxesChanged();
}

void Editor::copyBoxesToAllFrames() {
    if (!m_doc || m_frame >= m_doc->frames.size()) return;
    snapshot("Copiar caixas para todos os quadros", [&] {
        const auto src = m_doc->frames[m_frame].boxes;
        for (int i = 0; i < m_doc->frames.size(); ++i)
            if (i != m_frame) { m_doc->frames[i].boxes = src; m_doc->markDirty(i); }
    });
    emit boxesChanged();
}

int Editor::boxAt(double x, double y, double tol) const {
    if (!m_doc || m_frame >= m_doc->frames.size()) return -1;
    const auto &bs = m_doc->frames[m_frame].boxes;
    for (int i = bs.size() - 1; i >= 0; --i) {
        const BoxDef &b = bs[i];
        if (b.isPoint() ? std::hypot(x - b.x, y - b.y) <= tol * 1.5 : QRectF(b.x, b.y, b.w, b.h).adjusted(-tol / 2, -tol / 2, tol / 2, tol / 2).contains(x, y)) return i;
    }
    return -1;
}

bool Editor::boxCorner(int i, double x, double y, double tol) const {
    const BoxDef *b = box(i);
    return b && !b->isPoint() && std::hypot(x - (b->x + b->w), y - (b->y + b->h)) <= tol * 1.5;
}

void Editor::beginBoxEdit() {
    if (m_doc && m_frame < m_doc->frames.size()) m_boxBefore = m_doc->frames[m_frame].boxes;
}

void Editor::setBoxGeometry(int i, double x, double y, double w, double h) {
    if (!box(i)) return;
    BoxDef &b = m_doc->frames[m_frame].boxes[i];
    b.x = std::round(x);
    b.y = std::round(y);
    if (!b.isPoint()) { b.w = std::max(1.0, std::round(w)); b.h = std::max(1.0, std::round(h)); }
    emit boxesChanged();
}

void Editor::endBoxEdit() {
    if (!m_doc || m_frame >= m_doc->frames.size()) return;
    const QString uid = m_doc->frames[m_frame].uid;
    const QVector<BoxDef> before = m_boxBefore, after = m_doc->frames[m_frame].boxes;
    if (before == after) return;
    AnimDoc *d = m_doc;
    auto put = [this, d, uid](const QVector<BoxDef> &v) {
        const int fi = d->frameIndex(uid);
        if (fi < 0) return;
        d->frames[fi].boxes = v;
        ++d->frames[fi].rev;
        d->markDirty(fi);
        d->notifyEdited(fi);
        emit boxesChanged();
    };
    Command c;
    c.label = "Mover caixa";
    c.bytes = 512;
    c.undo = [=] { put(before); };
    c.redo = [=] { put(after); };
    d->history.push(std::move(c));
    ++d->frames[m_frame].rev;
    d->markDirty(m_frame);
    d->notifyEdited(m_frame);
}

// ───────── seleção flutuante ─────────

static QRect inkBounds(const QImage &img, const QRect &within) {
    const QRect r = within.intersected(img.rect());
    int x0 = r.right() + 1, y0 = r.bottom() + 1, x1 = r.left() - 1, y1 = r.top() - 1;
    for (int y = r.top(); y <= r.bottom(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = r.left(); x <= r.right(); ++x)
            if (qAlpha(row[x])) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    }
    return x1 < x0 ? QRect() : QRect(QPoint(x0, y0), QPoint(x1, y1));
}

QRect Editor::selDirtyRect() const {
    if (!m_selActive || !m_doc) return {};
    const QRect now = m_selXf.mapRect(QRectF(QPointF(0, 0), QSizeF(m_selImg.size()))).toAlignedRect().adjusted(-2, -2, 2, 2);
    return (now | m_selSrc).intersected(QRect(QPoint(0, 0), m_doc->size()));
}

void Editor::selChanged(const QRect &before) {
    emit selectionStateChanged();
    emit selectionDirty((before | selDirtyRect()).intersected(m_doc ? QRect(QPoint(0, 0), m_doc->size()) : QRect()));
}

bool Editor::selectRect(double x, double y, double w, double h) {
    if (!m_doc || m_frame >= m_doc->frames.size()) return false;
    commitSelection();
    const LayerDef *l = currentLayer();
    if (!l || !paintable(*l)) { emit message("A camada está travada ou escondida"); return false; }
    QImage *cel = const_cast<QImage *>(m_doc->cel(m_frame, l->id));
    if (!cel) { emit message("Nada para selecionar nesta camada"); return false; }
    const QRect box = inkBounds(*cel, QRectF(x, y, w, h).toAlignedRect());
    if (box.isEmpty()) { emit message("Nada para selecionar nesse retângulo"); return false; }
    m_selCelBefore = *cel;
    m_selImg = cel->copy(box);
    QImage &dst = m_doc->ensureCel(m_frame, l->id);
    QPainter p(&dst);
    p.setCompositionMode(QPainter::CompositionMode_Clear);
    for (int yy = box.top(); yy <= box.bottom(); ++yy) p.fillRect(box.left(), yy, box.width(), 1, Qt::transparent);
    p.end();
    m_selSrc = box;
    m_selXf = m_selXf0 = QTransform::fromTranslate(box.x(), box.y());
    m_selUid = m_doc->frames[m_frame].uid;
    m_selLayer = l->id;
    m_selActive = true;
    m_selDiscard = false;
    m_doc->notifyPainted(m_frame, box);
    selChanged(box);
    return true;
}

bool Editor::selectAll() {
    if (!m_doc) return false;
    return selectRect(0, 0, m_doc->width(), m_doc->height());
}

void Editor::cancelSelection() {
    if (!m_selActive) return;
    const int f = m_doc->frameIndex(m_selUid);
    const QRect dirty = selDirtyRect();
    if (f >= 0) {
        m_doc->ensureCel(f, m_selLayer) = m_selCelBefore;
        m_doc->notifyPainted(f, dirty);
    }
    m_selActive = false;
    m_selImg = m_selCelBefore = QImage();
    emit selectionStateChanged();
    emit selectionDirty(dirty);
}

void Editor::deleteSelection() {
    if (!m_selActive) return;
    m_selDiscard = true;
    commitSelection();
}

void Editor::commitSelection() {
    if (!m_selActive) return;
    AnimDoc *d = m_doc;
    const int f = d->frameIndex(m_selUid);
    const QString layer = m_selLayer, uid = m_selUid;
    const QRect dirty = selDirtyRect();
    const bool changed = m_selDiscard || m_selXf != m_selXf0;
    const QImage before = m_selCelBefore;
    const QImage img = m_selImg;
    const QTransform xf = m_selXf;
    const bool discard = m_selDiscard;
    m_selActive = false;
    m_selImg = m_selCelBefore = QImage();
    if (f < 0) { emit selectionStateChanged(); return; }
    QImage &cel = d->ensureCel(f, layer);
    if (!changed) {
        cel = before;   // nada mudou: volta exatamente como estava, sem entrar no histórico
    } else if (!discard) {
        QPainter p(&cel);
        const bool plain = xf.type() <= QTransform::TxTranslate;
        p.setRenderHint(QPainter::SmoothPixmapTransform, !plain);
        p.setTransform(xf);
        p.drawImage(0, 0, img);
    }
    if (changed) {
        const QImage beforePatch = before.copy(dirty), afterPatch = cel.copy(dirty);
        Command c;
        c.label = discard ? "Apagar seleção" : "Transformar seleção";
        c.bytes = beforePatch.sizeInBytes() * 2;
        c.undo = [=] {
            const int fi = d->frameIndex(uid);
            if (fi < 0) return;
            putPatch(d->ensureCel(fi, layer), beforePatch, dirty.topLeft());
            d->notifyPainted(fi, dirty);
            d->notifyEdited(fi);
        };
        c.redo = [=] {
            const int fi = d->frameIndex(uid);
            if (fi < 0) return;
            putPatch(d->ensureCel(fi, layer), afterPatch, dirty.topLeft());
            d->notifyPainted(fi, dirty);
            d->notifyEdited(fi);
        };
        d->history.push(std::move(c));
        d->notifyEdited(f);
    }
    d->notifyPainted(f, dirty);
    emit selectionStateChanged();
    emit selectionDirty(dirty);
}

static QTransform aboutPoint(const QPointF &c, const std::function<void(QTransform &)> &op) {
    QTransform t;
    t.translate(c.x(), c.y());
    op(t);
    t.translate(-c.x(), -c.y());
    return t;
}

void Editor::flipSelection(bool horizontal) {
    if (!m_selActive) return;
    const QRect before = selDirtyRect();
    const QPointF c(m_selImg.width() / 2.0, m_selImg.height() / 2.0);
    m_selXf = aboutPoint(c, [&](QTransform &t) { horizontal ? t.scale(-1, 1) : t.scale(1, -1); }) * m_selXf;
    selChanged(before);
}

void Editor::rotateSelection(double degrees) {
    if (!m_selActive) return;
    const QRect before = selDirtyRect();
    const QPointF c(m_selImg.width() / 2.0, m_selImg.height() / 2.0);
    m_selXf = aboutPoint(c, [&](QTransform &t) { t.rotate(degrees); }) * m_selXf;
    selChanged(before);
}

void Editor::scaleSelection(double factor) {
    if (!m_selActive || factor <= 0.01) return;
    const QRect before = selDirtyRect();
    const QPointF c(m_selImg.width() / 2.0, m_selImg.height() / 2.0);
    m_selXf = aboutPoint(c, [&](QTransform &t) { t.scale(factor, factor); }) * m_selXf;
    selChanged(before);
}

int Editor::selHit(double x, double y, double tol) const {
    if (!m_selActive) return 0;
    const double w = m_selImg.width(), h = m_selImg.height();
    const QPointF corners[4] = {{0, 0}, {w, 0}, {w, h}, {0, h}};
    for (int i = 0; i < 4; ++i) {
        const QPointF d = m_selXf.map(corners[i]) - QPointF(x, y);
        if (std::hypot(d.x(), d.y()) <= tol * 1.6) return 2 + i;
    }
    bool ok = false;
    const QPointF l = m_selXf.inverted(&ok).map(QPointF(x, y));
    return ok && QRectF(0, 0, w, h).adjusted(-tol / 2, -tol / 2, tol / 2, tol / 2).contains(l) ? 1 : 0;
}

void Editor::beginSelDrag(int kind, double x, double y) {
    m_selKind = kind;
    m_selStart = QPointF(x, y);
    m_selDragXf = m_selXf;
}

void Editor::dragSel(double x, double y) {
    if (!m_selActive || !m_selKind) return;
    const QRect before = selDirtyRect();
    if (m_selKind == 1) {
        const QPointF d = QPointF(x, y) - m_selStart;
        m_selXf = m_selDragXf * QTransform::fromTranslate(std::round(d.x()), std::round(d.y()));
    } else {
        bool ok = false;
        const QTransform inv = m_selDragXf.inverted(&ok);
        if (!ok) return;
        const double w = m_selImg.width(), h = m_selImg.height();
        const QPointF corners[4] = {{0, 0}, {w, 0}, {w, h}, {0, h}};
        const QPointF c = corners[m_selKind - 2], f = corners[(m_selKind - 2 + 2) % 4];
        const QPointF p = inv.map(QPointF(x, y));
        double sx = (p.x() - f.x()) / (c.x() - f.x()), sy = (p.y() - f.y()) / (c.y() - f.y());
        if (m_selUniform) {
            const QPointF v = c - f, q = p - f;
            sx = sy = (q.x() * v.x() + q.y() * v.y()) / (v.x() * v.x() + v.y() * v.y());
        }
        sx = std::max(0.02, sx);
        sy = std::max(0.02, sy);
        m_selXf = aboutPoint(f, [&](QTransform &t) { t.scale(sx, sy); }) * m_selDragXf;
    }
    selChanged(before);
}

void Editor::endSelDrag() { m_selKind = 0; }

bool Editor::pasteFromClipboard() {
    const QMimeData *md = QGuiApplication::clipboard()->mimeData();
    QImage img;
    if (md && md->hasImage()) img = qvariant_cast<QImage>(md->imageData());
    if (img.isNull() && md && md->hasUrls())
        for (const QUrl &u : md->urls())
            if (u.isLocalFile() && !QImage(u.toLocalFile()).isNull()) return pasteImageFile(u.toLocalFile());
    if (img.isNull()) { emit message("A área de transferência não tem imagem"); return false; }
    return pasteImage(img);
}

bool Editor::pasteImageFile(const QString &pathOrUrl) {
    const QString path = pathOrUrl.startsWith("file:") ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
    QImage img(path);
    if (img.isNull()) { emit message("Não foi possível ler a imagem"); return false; }
    return pasteImage(img);
}

bool Editor::pasteImage(QImage img) {
    if (!m_doc || m_frame >= m_doc->frames.size() || img.isNull()) return false;
    commitSelection();
    const LayerDef *l = currentLayer();
    if (!l || !paintable(*l)) { emit message("A camada está travada ou escondida"); return false; }
    img = img.convertedTo(QImage::Format_ARGB32_Premultiplied);
    QImage &cel = m_doc->ensureCel(m_frame, l->id);
    m_selCelBefore = cel;
    m_selImg = img;
    // cabe em 90% do canvas (nunca amplia) e fica centralizado
    const double s = std::min({1.0, m_doc->width() * 0.9 / img.width(), m_doc->height() * 0.9 / img.height()});
    m_selSrc = QRect();
    m_selXf0 = QTransform::fromTranslate(0, 0);
    m_selXf = QTransform();
    m_selXf.translate(std::round((m_doc->width() - img.width() * s) / 2), std::round((m_doc->height() - img.height() * s) / 2));
    m_selXf.scale(s, s);
    m_selUid = m_doc->frames[m_frame].uid;
    m_selLayer = l->id;
    m_selActive = true;
    m_selDiscard = false;
    selChanged(QRect());
    return true;
}
