#include "items/paintcanvas.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QPainter>
#include <QHoverEvent>
#include <QMatrix4x4>
#include <QPointingDevice>
#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>
#include <QSGTransformNode>
#include <QTabletEvent>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace {

// A árvore de nós do canvas: o papel e uma textura por tile de 256 px do quadro composto.
class CanvasNode : public QSGTransformNode {
public:
    QSGSimpleRectNode *paper = nullptr;
    QVector<QSGSimpleTextureNode *> tiles;
    int dw = 0, dh = 0;

    CanvasNode() {
        paper = new QSGSimpleRectNode;
        appendChildNode(paper);
    }
    ~CanvasNode() override {
        for (auto *t : tiles)
            if (t) delete t->texture();
    }
    void clearTiles() {
        for (auto *t : tiles)
            if (t) {
                removeChildNode(t);
                delete t->texture();
                delete t;
            }
        tiles.clear();
    }
};

QElapsedTimer g_logClock;

} // namespace

PaintCanvas::PaintCanvas(QQuickItem *parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    setClip(true);
    setAcceptedMouseButtons(Qt::AllButtons);
    setAcceptHoverEvents(true);
    setAcceptTouchEvents(false);
    m_tick.setInterval(15);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        if (!m_stroke) return;
        m_stroke->tick(double(m_clock.nsecsElapsed()) / 1e6);
        flushPending();
    });
    connect(this, &PaintCanvas::hoverChanged, this, &PaintCanvas::updateCursor);
    connect(this, &PaintCanvas::viewChanged, this, &PaintCanvas::updateCursor);
    updateCursor();
    const QByteArray path = qgetenv("BUTUREART_PENLOG");
    if (!path.isEmpty()) {
        m_log = std::make_unique<QFile>(QString::fromLocal8Bit(path));
        if (m_log->open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) g_logClock.start();
        else m_log.reset();
    }
}

PaintCanvas::~PaintCanvas() = default;

void PaintCanvas::logSample(const char *kind, const QPointF &p, double pressure, int buttons) {
    if (!m_log) return;
    const QPointF d = itemToDoc(p.x(), p.y());
    m_log->write(QString("%1 %2 %3 %4 %5 %6\n").arg(g_logClock.nsecsElapsed() / 1000).arg(kind).arg(d.x(), 0, 'f', 2)
                     .arg(d.y(), 0, 'f', 2).arg(pressure, 0, 'f', 4).arg(buttons).toUtf8());
    m_log->flush();
}

void PaintCanvas::setEditor(Editor *e) {
    if (e == m_editor) return;
    if (m_editor) m_editor->disconnect(this);
    m_editor = e;
    if (m_editor) {
        connect(m_editor, &Editor::docChanged, this, [this] { rebuild(); m_autoFit = true; geometryChange(QRectF(position(), size()), QRectF(position(), size())); });
        connect(m_editor, &Editor::frameChanged, this, &PaintCanvas::rebuild);
        connect(m_editor, &Editor::brushChanged, this, &PaintCanvas::hoverChanged);
        connect(m_editor, &Editor::toolChanged, this, &PaintCanvas::updateCursor);
        connect(m_editor, &Editor::onionChanged, this, [this] { buildOnion(); recompose(QRect()); });
        connect(m_editor, &Editor::layersChanged, this, [this] { buildOnion(); recompose(QRect()); });
        connect(m_editor, &Editor::selectionDirty, this, [this](const QRect &r) { recompose(r); });
        if (m_editor->project()) connect(m_editor->project(), &Project::referencesChanged, this, [this] { recompose(QRect()); });
        connect(m_editor, &Editor::playingChanged, this, [this] { buildOnion(); recompose(QRect()); });
    }
    rebuild();
    fitView();
    emit editorChanged();
}

void PaintCanvas::rebuild() {
    if (m_doc) m_doc->disconnect(this);
    m_doc = m_editor ? m_editor->doc() : nullptr;
    if (m_doc) {
        connect(m_doc, &AnimDoc::painted, this, [this](int frame, const QRect &r) {
            if (m_editor && frame == m_editor->frame()) recompose(r);
        });
        connect(m_doc, &AnimDoc::structureChanged, this, &PaintCanvas::rebuild);
        if (m_comp.size() != m_doc->size()) {
            m_comp = QImage(m_doc->size(), QImage::Format_ARGB32_Premultiplied);
            m_frameImg = QImage(m_doc->size(), QImage::Format_ARGB32_Premultiplied);
        }
        m_tx = (m_doc->width() + TILE - 1) / TILE;
        m_ty = (m_doc->height() + TILE - 1) / TILE;
        m_dirtyTiles.assign(m_tx * m_ty, true);
        buildOnion();
        composeLive(m_editor->frame(), QRect());
    } else {
        m_comp = m_frameImg = m_onionImg = QImage();
    }
    m_allDirty = true;
    update();
}

void PaintCanvas::markTiles(const QRect &r) {
    if (!m_doc || m_dirtyTiles.isEmpty()) return;
    const int x0 = std::max(0, r.left() / TILE), x1 = std::min(m_tx - 1, r.right() / TILE);
    const int y0 = std::max(0, r.top() / TILE), y1 = std::min(m_ty - 1, r.bottom() / TILE);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) m_dirtyTiles[y * m_tx + x] = true;
}

// Papel vegetal: quadros vizinhos tingidos (anterior vermelho, próximo verde) e o da mesa de luz (azul), sob o quadro atual.
void PaintCanvas::buildOnion() {
    m_onionImg = QImage();
    if (!m_doc || !m_editor || m_editor->playing()) return;
    const int cur = m_editor->frame();
    const int lb = m_editor->lightbox();
    if ((!m_editor->onion() || (m_editor->onionBefore() == 0 && m_editor->onionAfter() == 0)) && lb < 0) return;
    QImage img(m_doc->size(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    auto draw = [&](int idx, const QColor &tint, double alpha) {
        if (idx < 0 || idx >= m_doc->frames.size() || idx == cur) return;
        if (m_doc->frames[idx].noOnion && idx != lb) return;
        QImage t(m_doc->size(), QImage::Format_ARGB32_Premultiplied);
        composeFrame(*m_doc, idx, QRect(), t, {ComposeOpts::Onion});
        QPainter q(&t);
        q.setCompositionMode(QPainter::CompositionMode_SourceIn);
        q.fillRect(t.rect(), tint);
        q.end();
        p.setOpacity(alpha);
        p.drawImage(0, 0, t);
    };
    if (m_editor->onion()) {
        for (int k = 1; k <= m_editor->onionBefore(); ++k) draw(cur - k, QColor(255, 69, 58), 0.5 / k);
        for (int k = 1; k <= m_editor->onionAfter(); ++k) draw(cur + k, QColor(48, 209, 88), 0.5 / k);
    }
    if (lb >= 0) draw(lb, QColor(10, 132, 255), 0.45);
    p.end();
    m_onionImg = img;
}

// Atualiza a imagem exibida (papel vegetal + quadro) dentro de r.
void PaintCanvas::blendDisplay(const QRect &rect) {
    const QRect r = rect.isEmpty() ? QRect(QPoint(0, 0), m_comp.size()) : rect.intersected(m_comp.rect());
    QPainter p(&m_comp);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(r, Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setClipRect(r);
    drawRefs(p, false);   // referências por baixo
    if (!m_onionImg.isNull()) p.drawImage(r.topLeft(), m_onionImg, r);
    p.drawImage(r.topLeft(), m_frameImg, r);
    if (m_editor && m_editor->selecting() && m_editor->selFrame() == m_editor->frame()) {   // o que está flutuando fica por cima
        p.setRenderHint(QPainter::SmoothPixmapTransform, m_editor->selTransform().type() > QTransform::TxTranslate);
        p.setTransform(m_editor->selTransform());
        p.drawImage(0, 0, m_editor->selImage());
        p.resetTransform();
    }
    drawRefs(p, true);    // e por cima
}

// Imagens de referência (guia): não entram no quadro, só na tela.
void PaintCanvas::drawRefs(QPainter &p, bool above) {
    Project *pr = m_editor ? m_editor->project() : nullptr;
    if (!pr) return;
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    for (const QVariant &v : pr->references()) {
        const QVariantMap r = v.toMap();
        if (!r.value("visible", true).toBool() || r.value("above").toBool() != above) continue;
        const QImage img = pr->referenceImage(r.value("id").toString());
        if (img.isNull()) continue;
        const double s = r.value("scale", 1).toDouble();
        p.setOpacity(r.value("opacity", 0.5).toDouble());
        p.drawImage(QRectF(r.value("x").toDouble(), r.value("y").toDouble(), img.width() * s, img.height() * s), img);
    }
    p.restore();
}

void PaintCanvas::composeLive(int frame, const QRect &r) {
    composeFrame(*m_doc, frame, r, m_frameImg, {m_editor && m_editor->playing() ? ComposeOpts::Playback : ComposeOpts::Screen});
    blendDisplay(r);
}

void PaintCanvas::recompose(const QRect &r) {
    if (!m_doc || !m_editor) return;
    composeLive(m_editor->frame(), r);
    markTiles(r.isEmpty() ? QRect(QPoint(0, 0), m_doc->size()) : r);
    update();
}

QTransform PaintCanvas::viewTransform() const {
    QTransform t;
    const double dw = m_doc ? m_doc->width() : 0, dh = m_doc ? m_doc->height() : 0;
    t.translate(width() / 2 + m_pan.x(), height() / 2 + m_pan.y());
    t.rotate(m_rot);
    t.scale(m_mirror ? -m_zoom : m_zoom, m_zoom);
    t.translate(-dw / 2, -dh / 2);
    return t;
}

QPointF PaintCanvas::docToItem(double x, double y) const { return viewTransform().map(QPointF(x, y)); }
QPointF PaintCanvas::itemToDoc(double x, double y) const { return viewTransform().inverted().map(QPointF(x, y)); }

// Só o pincel e a borracha esconderam o cursor, e só quando o contorno desenhado (QML) é grande o bastante para vê-lo.
// Nas demais ferramentas, e com pincel pequeno, aparece um cursor de verdade; sem isso o ponteiro "sumia" sobre o quadro.
void PaintCanvas::updateCursor() {
    const QString tool = m_editor ? m_editor->tool() : QString();
    Qt::CursorShape s = Qt::CrossCursor;
    if (m_mode == Mode::Pan) s = Qt::ClosedHandCursor;
    else if (m_spaceDown || tool == "hand") s = Qt::OpenHandCursor;
    else if (tool == "ref") s = Qt::SizeAllCursor;
    else if (tool == "brush" || tool == "eraser") s = ringRadius() * 2 >= 12 ? Qt::BlankCursor : Qt::CrossCursor;
    if (cursor().shape() != s) setCursor(s);
}

double PaintCanvas::ringRadius() const { return m_editor ? std::max(1.5, m_editor->brushSize() * m_zoom / 2) : 4; }

void PaintCanvas::setZoom(double z) {
    m_autoFit = false;
    z = std::clamp(z, 0.05, 64.0);
    if (qFuzzyCompare(z, m_zoom)) return;
    m_zoom = z;
    emit viewChanged();
    emit hoverChanged();
    update();
}

void PaintCanvas::setViewRotation(double r) {
    m_autoFit = false;
    m_rot = std::fmod(r, 360.0);
    emit viewChanged();
    update();
}

void PaintCanvas::setMirrored(bool v) {
    if (v == m_mirror) return;
    m_autoFit = false;
    m_mirror = v;
    emit viewChanged();
    emit hoverChanged();
    update();
}

void PaintCanvas::setPaper(const QColor &c) {
    if (c == m_paper) return;
    m_paper = c;
    emit viewChanged();
    update();
}

void PaintCanvas::fitView() {
    m_autoFit = true;
    if (!m_doc || width() < 8 || height() < 8) return;
    m_pan = {0, 0};
    m_rot = 0;
    m_zoom = std::clamp(std::min(width() / m_doc->width(), height() / m_doc->height()) * 0.92, 0.05, 64.0);
    emit viewChanged();
    emit hoverChanged();
    update();
}

void PaintCanvas::resetView() {
    m_autoFit = false;
    m_pan = {0, 0};
    m_rot = 0;
    m_zoom = 1;
    m_mirror = false;
    emit viewChanged();
    emit hoverChanged();
    update();
}

void PaintCanvas::zoomAt(const QPointF &p, double factor) {
    m_autoFit = false;
    const QPointF d = viewTransform().inverted().map(p);
    m_zoom = std::clamp(m_zoom * factor, 0.05, 64.0);
    m_pan += p - viewTransform().map(d);
    emit viewChanged();
    emit hoverChanged();
    update();
}

void PaintCanvas::geometryChange(const QRectF &n, const QRectF &o) {
    QQuickItem::geometryChange(n, o);
    if (m_autoFit && m_doc && n.width() >= 8 && n.height() >= 8) {
        m_zoom = std::clamp(std::min(n.width() / m_doc->width(), n.height() / m_doc->height()) * 0.92, 0.05, 64.0);
        m_pan = {0, 0};
        m_rot = 0;
        emit viewChanged();
        emit hoverChanged();
    }
    update();
}

void PaintCanvas::itemChange(ItemChange c, const ItemChangeData &d) {
    if (c == ItemSceneChange) {
        if (window()) window()->removeEventFilter(this);
        if (d.window) d.window->installEventFilter(this);
    }
    QQuickItem::itemChange(c, d);
}

QSGNode *PaintCanvas::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    auto *n = static_cast<CanvasNode *>(old);
    if (!n) n = new CanvasNode;
    if (!m_doc || m_comp.isNull() || !window()) {
        n->paper->setRect(0, 0, 0, 0);
        return n;
    }
    const int dw = m_doc->width(), dh = m_doc->height();
    if (n->dw != dw || n->dh != dh) {
        n->clearTiles();
        n->dw = dw;
        n->dh = dh;
        n->tiles.resize(m_tx * m_ty);
        m_allDirty = true;
    }
    n->setMatrix(QMatrix4x4(viewTransform()));
    n->paper->setRect(0, 0, dw, dh);
    n->paper->setColor(m_paper);
    const auto filtering = m_zoom >= 1.0 ? QSGTexture::Nearest : QSGTexture::Linear;
    for (int ty = 0; ty < m_ty; ++ty)
        for (int tx = 0; tx < m_tx; ++tx) {
            const int i = ty * m_tx + tx;
            QSGSimpleTextureNode *&node = n->tiles[i];
            if (m_allDirty || m_dirtyTiles.value(i) || !node) {
                const QRect area(tx * TILE, ty * TILE, std::min(TILE, dw - tx * TILE), std::min(TILE, dh - ty * TILE));
                QSGTexture *tex = window()->createTextureFromImage(m_comp.copy(area), QQuickWindow::TextureHasAlphaChannel);
                if (!node) {
                    node = new QSGSimpleTextureNode;
                    node->setOwnsTexture(false);
                    n->appendChildNode(node);
                }
                QSGTexture *oldTex = node->texture();
                node->setTexture(tex);
                node->setRect(area);
                delete oldTex;
            }
            node->setFiltering(filtering);
        }
    m_allDirty = false;
    m_dirtyTiles.fill(false);
    return n;
}

// ───────── entrada ─────────

void PaintCanvas::setHover(const QPointF &p, bool on) {
    m_hover = p;
    m_hovering = on;
    emit hoverChanged();
}

bool PaintCanvas::eventFilter(QObject *o, QEvent *e) {
    switch (e->type()) {
    case QEvent::TabletPress:
    case QEvent::TabletMove:
    case QEvent::TabletRelease:
    case QEvent::TabletEnterProximity:
    case QEvent::TabletLeaveProximity:
        return handleTablet(static_cast<QTabletEvent *>(e));
    case QEvent::KeyPress:
    case QEvent::KeyRelease: {
        auto *k = static_cast<QKeyEvent *>(e);
        if (k->key() == Qt::Key_R && k->modifiers() == Qt::NoModifier && !k->isAutoRepeat()) {
            QQuickItem *f = window() ? window()->activeFocusItem() : nullptr;
            if (f && (f->flags() & QQuickItem::ItemAcceptsInputMethod)) break;
            m_rotDown = e->type() == QEvent::KeyPress;
            if (m_rotDown && m_hovering) return true;
        }
        if (k->key() == Qt::Key_Space && !k->isAutoRepeat()) {
            QQuickItem *f = window() ? window()->activeFocusItem() : nullptr;
            if (f && (f->flags() & QQuickItem::ItemAcceptsInputMethod)) break;   // digitando num campo
            m_spaceDown = e->type() == QEvent::KeyPress;
            updateCursor();
            if (m_spaceDown && m_hovering) return true;
        }
        break;
    }
    default: break;
    }
    return QQuickItem::eventFilter(o, e);
}

bool PaintCanvas::handleTablet(QTabletEvent *ev) {
    const QPointF ip = mapFromScene(ev->position());
    const Qt::MouseButtons b = ev->buttons();
    const bool tip = b & Qt::LeftButton;
    const bool eraserEnd = ev->pointerType() == QPointingDevice::PointerType::Eraser;
    const double pr = std::clamp(ev->pressure(), 0.0, 1.0);
    const QString dev = ev->pointingDevice() ? ev->pointingDevice()->name() : QString();
    PenMonitor *mon = m_editor ? m_editor->pen() : nullptr;

    if (ev->type() == QEvent::TabletEnterProximity) { if (mon) mon->proximity(true); return false; }
    if (ev->type() == QEvent::TabletLeaveProximity) {
        if (mon) mon->proximity(false);
        if (m_mode != Mode::None) finish();
        setHover(m_hover, false);
        return false;
    }
    if (mon) mon->sample(pr, int(b), tip, eraserEnd, dev);
    logSample(ev->type() == QEvent::TabletPress ? "down" : ev->type() == QEvent::TabletRelease ? "up" : "move", ip, pr, int(b));

    const bool inside = contains(ip);
    if (m_mode == Mode::None) {
        if (tip && inside && ev->type() != QEvent::TabletRelease) {
            const Mode mode = modeFor(b, eraserEnd);
            m_tabletActive = true;
            begin(ip, m_editor ? m_editor->penConfig()->map(pr) : pr, mode);
            ev->accept();
            return true;
        }
        if (inside) {
            if ((b & Qt::MiddleButton) && m_hovering) { m_autoFit = false; m_pan += ip - m_lastItem; emit viewChanged(); update(); }
            m_lastItem = ip;
            setHover(ip, true);
            ev->accept();
            return true;
        }
        setHover(ip, false);
        return false;
    }
    if (!tip || ev->type() == QEvent::TabletRelease) {
        finish();
        m_tabletActive = false;
        setHover(ip, inside);
    } else {
        move(ip, m_editor ? m_editor->penConfig()->map(pr) : pr);
    }
    ev->accept();
    return true;
}

PaintCanvas::Mode PaintCanvas::actionMode(const QString &a) {
    if (a == "pan") return Mode::Pan;
    if (a == "erase") return Mode::Erase;
    if (a == "rotate") return Mode::Rotate;
    if (a == "picker") return Mode::Pick;
    if (a == "undo") return Mode::Undo;
    return Mode::Draw;   // "none": o botão não faz nada de especial
}


PaintCanvas::Mode PaintCanvas::modeFor(Qt::MouseButtons b, bool eraserEnd) const {
    const QString tool = m_editor ? m_editor->tool() : "brush";
    if (m_spaceDown || tool == "hand") return Mode::Pan;
    if (m_rotDown) return Mode::Rotate;
    // botões laterais da caneta (e botão do meio/direito do mouse) fazem o que está nos ajustes da caneta
    if (m_editor && (b & Qt::MiddleButton)) { const Mode m = actionMode(m_editor->penConfig()->middle()); if (m != Mode::Draw) return m; }
    if (m_editor && (b & Qt::RightButton)) { const Mode m = actionMode(m_editor->penConfig()->right()); if (m != Mode::Draw) return m; }
    if (tool == "box") return Mode::Box;
    if (tool == "select") return Mode::Select;
    if (tool == "ref") return Mode::Ref;
    if (tool == "fill" || tool == "picker" || tool == "pivot") return Mode::Click;
    if (eraserEnd || tool == "eraser") return Mode::Erase;
    return Mode::Draw;
}

void PaintCanvas::begin(const QPointF &ip, double pressure, Mode mode) {
    m_mode = mode;
    m_lastItem = ip;
    setHover(ip, true);
    if (mode == Mode::Pan) return;
    if (mode == Mode::Rotate) {
        const QPointF c(width() / 2, height() / 2);
        m_rotStartAngle = std::atan2(ip.y() - c.y(), ip.x() - c.x());
        m_rotStartRot = m_rot;
        m_rotStartPan = m_pan;
        m_autoFit = false;
        return;
    }
    if (!m_editor || !m_doc) { m_mode = Mode::None; return; }
    if (mode == Mode::Undo) { m_editor->undo(); m_mode = Mode::None; return; }
    if (mode == Mode::Ref) {
        Project *pr = m_editor->project();
        const QPointF d = itemToDoc(ip.x(), ip.y());
        const QVariantMap hit = pr ? pr->refHit(d.x(), d.y(), 8 / std::max(0.05, m_zoom)) : QVariantMap();
        if (hit.isEmpty()) { if (pr) pr->setSelectedRef({}); m_mode = Mode::None; return; }
        m_refId = hit["id"].toString();
        m_refKind = hit["kind"].toInt();
        pr->setSelectedRef(m_refId);
        for (const QVariant &v : pr->references()) {
            const QVariantMap m = v.toMap();
            if (m["id"].toString() == m_refId) { m_refOrigPos = QPointF(m["x"].toDouble(), m["y"].toDouble()); m_refOrigScale = m["scale"].toDouble(); }
        }
        m_refStartDoc = d;
        return;
    }
    if (mode == Mode::Select) {
        const QPointF d = itemToDoc(ip.x(), ip.y());
        const int hit = m_editor->selHit(d.x(), d.y(), 8 / std::max(0.05, m_zoom));
        if (hit) { m_selDragKind = hit; m_editor->beginSelDrag(hit, d.x(), d.y()); return; }
        m_editor->commitSelection();   // clicar fora aplica e começa outra seleção
        m_selBand = true;
        m_boxStart = d;
        m_boxPreview = QRectF(d, QSizeF(0.01, 0.01));
        emit boxPreviewChanged();
        return;
    }
    if (mode == Mode::Box) {
        const QPointF d = itemToDoc(ip.x(), ip.y());
        const double tol = 8 / std::max(0.05, m_zoom);
        const int hit = m_editor->boxAt(d.x(), d.y(), tol);
        m_boxStart = d;
        if (hit >= 0) {
            m_boxIdx = hit;
            m_editor->setSelectedBox(hit);
            const BoxDef *b = m_editor->box(hit);
            m_boxOrig = QRectF(b->x, b->y, b->w, b->h);
            m_boxAct = m_editor->boxCorner(hit, d.x(), d.y(), tol) ? BoxAct::Resize : BoxAct::Move;
            m_editor->beginBoxEdit();
        } else if (m_editor->boxKind() == "attach" || m_editor->boxKind() == "event") {
            m_boxIdx = -1;
            m_editor->addBox(m_editor->boxKind(), d.x(), d.y());
            m_mode = Mode::Click;   // um clique só cria o ponto
        } else {
            m_boxIdx = -1;
            m_boxAct = BoxAct::Create;
            m_editor->setSelectedBox(-1);
            m_boxPreview = QRectF(d, QSizeF(0.01, 0.01));
            m_boxCreating = true;
            emit boxPreviewChanged();
        }
        return;
    }
    if (mode == Mode::Pick) { const QPointF d = itemToDoc(ip.x(), ip.y()); m_editor->pickAt(d.x(), d.y()); m_mode = Mode::Click; return; }
    if (mode == Mode::Click) {
        const QPointF d = itemToDoc(ip.x(), ip.y());
        const QString tool = m_editor->tool();
        if (tool == "fill") m_editor->fillAt(d.x(), d.y());
        else if (tool == "picker") m_editor->pickAt(d.x(), d.y());
        else if (tool == "pivot") m_editor->setFramePivot(m_editor->frame(), std::round(d.x()), std::round(d.y()));
        return;
    }
    const LayerDef *l = m_editor->currentLayer();
    if (!l || !m_editor->paintable(*l)) { m_mode = Mode::Pan; return; }   // camada travada: ignora o traço (sem mover a tela)
    m_frameAtStroke = m_editor->frame();
    m_stroke = std::make_unique<StrokeSession>(m_doc, m_frameAtStroke, *l, m_editor->currentBrush(), m_editor->color(),
                                               mode == Mode::Erase, 0, m_editor->smoothing(), m_zoom);
    m_clock.start();
    const QPointF d = itemToDoc(ip.x(), ip.y());
    m_stroke->begin(d.x(), d.y(), pressure, 0);
    m_tick.start();
    flushPending();
    emit drawingChanged();
}

void PaintCanvas::move(const QPointF &ip, double pressure) {
    if (m_mode == Mode::Click) { setHover(ip, true); m_lastItem = ip; return; }
    if (m_mode == Mode::Ref) {
        setHover(ip, true);
        Project *pr = m_editor->project();
        const QPointF d = itemToDoc(ip.x(), ip.y());
        if (!pr || m_refId.isEmpty()) return;
        if (m_refKind == 1) pr->setReferenceGeometry(m_refId, m_refOrigPos.x() + d.x() - m_refStartDoc.x(), m_refOrigPos.y() + d.y() - m_refStartDoc.y(), m_refOrigScale);
        else pr->scaleReferenceFromCorner(m_refId, m_refKind, m_refStartDoc.x(), m_refStartDoc.y(), m_refOrigPos.x(), m_refOrigPos.y(), m_refOrigScale, d.x(), d.y());
        return;
    }
    if (m_mode == Mode::Select) {
        setHover(ip, true);
        const QPointF d = itemToDoc(ip.x(), ip.y());
        m_lastItem = ip;
        if (m_selDragKind) m_editor->dragSel(d.x(), d.y());
        else if (m_selBand) { m_boxPreview = QRectF(m_boxStart, d).normalized(); emit boxPreviewChanged(); }
        return;
    }
    if (m_mode == Mode::Box) {
        setHover(ip, true);
        const QPointF d = itemToDoc(ip.x(), ip.y());
        m_lastItem = ip;
        if (m_boxIdx >= 0) {
            const QPointF dd = d - m_boxStart;
            if (m_boxAct == BoxAct::Move) m_editor->setBoxGeometry(m_boxIdx, m_boxOrig.x() + dd.x(), m_boxOrig.y() + dd.y(), m_boxOrig.width(), m_boxOrig.height());
            else m_editor->setBoxGeometry(m_boxIdx, m_boxOrig.x(), m_boxOrig.y(), m_boxOrig.width() + dd.x(), m_boxOrig.height() + dd.y());
        } else if (m_boxAct == BoxAct::Create && m_boxCreating) {
            m_boxPreview = QRectF(m_boxStart, d).normalized();
            emit boxPreviewChanged();
        }
        return;
    }
    if (m_mode == Mode::Rotate) {
        const QPointF c(width() / 2, height() / 2);
        double delta = (std::atan2(ip.y() - c.y(), ip.x() - c.x()) - m_rotStartAngle) * 180 / M_PI;
        m_rot = std::fmod(m_rotStartRot + delta, 360.0);
        // gira a vista em torno do centro da área: a posição do desenho gira junto
        m_pan = QTransform().rotate(delta).map(m_rotStartPan);
        m_lastItem = ip;
        emit viewChanged();
        emit hoverChanged();
        update();
        return;
    }
    if (m_mode == Mode::Pan) {
        m_autoFit = false;
        m_pan += ip - m_lastItem;
        m_lastItem = ip;
        emit viewChanged();
        update();
        return;
    }
    setHover(ip, true);
    if (!m_stroke) { m_lastItem = ip; return; }
    const QPointF d = itemToDoc(ip.x(), ip.y());
    m_stroke->add(d.x(), d.y(), pressure, double(m_clock.nsecsElapsed()) / 1e6);
    flushPending();
    m_lastItem = ip;
}

void PaintCanvas::flushPending() {
    if (!m_stroke) return;
    const QRect r = m_stroke->takeDirty();
    if (!r.isEmpty() && m_doc) {
        composeLive(m_frameAtStroke, r);
        markTiles(r);
        update();
    }
}

void PaintCanvas::finish() {
    m_tick.stop();
    if (m_mode == Mode::Ref) { m_refId.clear(); m_refKind = 0; }
    if (m_mode == Mode::Select && m_editor) {
        if (m_selDragKind) m_editor->endSelDrag();
        else if (m_selBand) {
            const QRectF r = m_boxPreview;
            m_boxPreview = QRectF();
            emit boxPreviewChanged();
            if (r.width() >= 3 && r.height() >= 3) m_editor->selectRect(r.x(), r.y(), r.width(), r.height());
        }
        m_selDragKind = 0;
        m_selBand = false;
    }
    if (m_mode == Mode::Box && m_editor) {
        if (m_boxIdx >= 0) m_editor->endBoxEdit();
        else if (m_boxAct == BoxAct::Create && m_boxCreating) {
            m_boxCreating = false;
            if (m_boxPreview.width() >= 3 && m_boxPreview.height() >= 3)
                m_editor->addBox(m_editor->boxKind(), m_boxPreview.x(), m_boxPreview.y(), m_boxPreview.width(), m_boxPreview.height());
            m_boxPreview = QRectF();
            emit boxPreviewChanged();
        }
        m_boxIdx = -1;
    }
    if (m_stroke) {
        m_stroke->end();
        const QRect t = m_stroke->tail();
        if (!t.isEmpty() && m_doc) {
            composeLive(m_frameAtStroke, t);
            markTiles(t);
            update();
        }
        m_stroke.reset();
        emit drawingChanged();
    }
    m_mode = Mode::None;
}

void PaintCanvas::mousePressEvent(QMouseEvent *e) {
    if (e->source() != Qt::MouseEventNotSynthesized && m_tabletActive) { e->accept(); return; }
    forceActiveFocus();
    const Mode mode = modeFor(e->button() == Qt::MiddleButton ? Qt::MiddleButton : e->button() == Qt::RightButton ? Qt::RightButton : Qt::NoButton, false);
    if (e->button() != Qt::LeftButton && e->button() != Qt::MiddleButton && e->button() != Qt::RightButton) { e->ignore(); return; }
    begin(e->position(), 0.6, mode);
    e->accept();
}

void PaintCanvas::mouseMoveEvent(QMouseEvent *e) {
    if (m_mode == Mode::None) return;
    move(e->position(), 0.6);
    e->accept();
}

void PaintCanvas::mouseReleaseEvent(QMouseEvent *e) {
    if (m_mode != Mode::None) finish();
    e->accept();
}

void PaintCanvas::hoverMoveEvent(QHoverEvent *e) {
    if (m_tabletActive) return;
    setHover(e->position(), true);
}

void PaintCanvas::hoverLeaveEvent(QHoverEvent *) {
    if (m_mode == Mode::None) setHover(m_hover, false);
}

void PaintCanvas::wheelEvent(QWheelEvent *e) {
    const double steps = e->angleDelta().y() / 120.0;
    if (steps == 0) { e->ignore(); return; }
    zoomAt(e->position(), std::pow(1.15, steps));
    e->accept();
}

void PaintCanvas::keyPressEvent(QKeyEvent *e) { e->ignore(); }
void PaintCanvas::keyReleaseEvent(QKeyEvent *e) { e->ignore(); }
