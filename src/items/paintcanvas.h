#pragma once

#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QMatrix4x4>
#include <QPointF>
#include <QQuickItem>
#include <QTimer>
#include <QTransform>
#include <memory>

#include "engine/editor.h"
#include "engine/stroke.h"

// O canvas de desenho. Recebe a mesa direto do Qt (QTabletEvent: posição, pressão e botões num evento só, sem
// heurística de casamento), desenha pelos tiles do scene graph e só sobe as texturas sujas.
class PaintCanvas : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(Editor *editor READ editor WRITE setEditor NOTIFY editorChanged)
    Q_PROPERTY(double zoom READ zoom WRITE setZoom NOTIFY viewChanged)
    Q_PROPERTY(double viewRotation READ viewRotation WRITE setViewRotation NOTIFY viewChanged)
    Q_PROPERTY(bool mirrored READ mirrored WRITE setMirrored NOTIFY viewChanged)
    Q_PROPERTY(QMatrix4x4 viewMatrix READ viewMatrix NOTIFY viewChanged)
    Q_PROPERTY(QRectF boxPreview READ boxPreview NOTIFY boxPreviewChanged)
    Q_PROPERTY(QPointF hoverPos READ hoverPos NOTIFY hoverChanged)
    Q_PROPERTY(bool hovering READ hovering NOTIFY hoverChanged)
    Q_PROPERTY(bool drawing READ drawing NOTIFY drawingChanged)
    Q_PROPERTY(double ringRadius READ ringRadius NOTIFY hoverChanged)
    Q_PROPERTY(bool brushLike READ brushLike NOTIFY hoverChanged)
    Q_PROPERTY(QColor paper READ paper WRITE setPaper NOTIFY viewChanged)

public:
    explicit PaintCanvas(QQuickItem *parent = nullptr);
    ~PaintCanvas() override;

    Editor *editor() const { return m_editor; }
    void setEditor(Editor *e);
    double zoom() const { return m_zoom; }
    void setZoom(double z);
    double viewRotation() const { return m_rot; }
    void setViewRotation(double r);
    bool mirrored() const { return m_mirror; }
    QMatrix4x4 viewMatrix() const { return QMatrix4x4(viewTransform()); }
    QRectF boxPreview() const { return m_boxPreview; }
    void setMirrored(bool v);
    QPointF hoverPos() const { return m_hover; }
    bool hovering() const { return m_hovering; }
    bool drawing() const { return m_stroke != nullptr; }
    double ringRadius() const;
    void updateCursor();   // cursor do sistema conforme a ferramenta (o pincel grande usa o contorno desenhado)
    bool brushLike() const { return m_editor && (m_editor->tool() == "brush" || m_editor->tool() == "eraser"); }
    QColor paper() const { return m_paper; }
    void setPaper(const QColor &c);

    Q_INVOKABLE void fitView();
    Q_INVOKABLE void resetView();
    Q_INVOKABLE QPointF docToItem(double x, double y) const;
    Q_INVOKABLE QPointF itemToDoc(double x, double y) const;
    // Imagem composta do quadro atual (para testes e miniaturas)
    QImage composite() const { return m_comp; }

    // entrada direta, usada pelo filtro da janela e pelos testes
    bool handleTablet(QTabletEvent *ev);

signals:
    void boxPreviewChanged();
    void editorChanged();
    void viewChanged();
    void hoverChanged();
    void drawingChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    bool eventFilter(QObject *o, QEvent *e) override;
    void itemChange(ItemChange c, const ItemChangeData &d) override;
    void geometryChange(const QRectF &n, const QRectF &o) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void hoverMoveEvent(QHoverEvent *e) override;
    void hoverLeaveEvent(QHoverEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void keyReleaseEvent(QKeyEvent *e) override;

private:
    enum class Mode { None, Draw, Erase, Pan, Rotate, Click, Pick, Undo, Box, Select, Ref };
    static Mode actionMode(const QString &action);
    static constexpr int TILE = 256;

    QTransform viewTransform() const;
    void rebuild();
    void buildOnion();
    void blendDisplay(const QRect &r);
    void drawRefs(QPainter &p, bool above);
    void composeLive(int frame, const QRect &r);
    void recompose(const QRect &docRect);
    void markTiles(const QRect &docRect);
    Mode modeFor(Qt::MouseButtons b, bool eraserEnd) const;
    void begin(const QPointF &itemPos, double pressure, Mode mode);
    void move(const QPointF &itemPos, double pressure);
    void finish();
    void setHover(const QPointF &p, bool on);
    void zoomAt(const QPointF &itemPos, double factor);
    void logSample(const char *kind, const QPointF &p, double pressure, int buttons);
    void flushPending();

    Editor *m_editor = nullptr;
    QPointer<AnimDoc> m_doc;
    double m_zoom = 1, m_rot = 0;
    QPointF m_pan{0, 0};
    QColor m_paper{"#ffffff"};
    QImage m_comp, m_frameImg, m_onionImg;
    QVector<bool> m_dirtyTiles;
    bool m_allDirty = true, m_viewDirty = true;
    bool m_autoFit = true;   // enquanto o usuário não mexeu na vista, ela acompanha o tamanho da janela
    int m_tx = 0, m_ty = 0;

    std::unique_ptr<StrokeSession> m_stroke;
    QElapsedTimer m_clock;   // tempo do traço em ms, para as tangentes e o estabilizador
    QTimer m_tick;           // 15 ms enquanto desenha: o estabilizador e o fechamento da curva dependem do relógio
    Mode m_mode = Mode::None;
    QPointF m_lastItem;
    QPointF m_hover;
    bool m_hovering = false;
    enum class BoxAct { Create, Move, Resize };
    BoxAct m_boxAct = BoxAct::Create;
    QString m_refId;            // referência sendo arrastada
    int m_refKind = 0;
    QPointF m_refStartDoc, m_refOrigPos;
    double m_refOrigScale = 1;
    int m_selDragKind = 0;      // arrastando a seleção flutuante (1 mover, 2..5 escalar)
    bool m_selBand = false;     // desenhando o retângulo de seleção
    int m_boxIdx = -1;
    bool m_boxCreating = false;
    QPointF m_boxStart;
    QRectF m_boxOrig, m_boxPreview;
    bool m_spaceDown = false, m_rotDown = false, m_mirror = false;
    double m_rotStartAngle = 0, m_rotStartRot = 0;
    QPointF m_rotStartPan;
    bool m_tabletActive = false;   // um traço de caneta em andamento (ignora o mouse sintetizado)
    Qt::MouseButtons m_lastTabletButtons;
    int m_frameAtStroke = 0;
    std::unique_ptr<QFile> m_log;
};
