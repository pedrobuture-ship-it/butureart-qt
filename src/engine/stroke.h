#pragma once

#include <QColor>
#include <QImage>
#include <QRect>

#include "engine/animdoc.h"
#include "engine/brush.h"
#include "engine/smoothing.h"

// Um traço do início ao fim: suavização (curva entre as amostras, sem atraso perceptível), carimbos numa máscara,
// composição só no retângulo sujo e um comando de desfazer com os pixels antes/depois.
class StrokeSession : private SmoothSink {
public:
    StrokeSession(AnimDoc *doc, int frame, const LayerDef &layer, const BrushDef &brush, const QColor &color, bool erase,
                  double sizeOverride = 0, const SmoothingOptions &smoothing = {}, double zoom = 1);

    void begin(double x, double y, double pressure, double tMs = 0);
    void add(double x, double y, double pressure, double tMs = 0);
    // relógio do estabilizador / fim por inatividade; devolve se há algo novo a recompor
    void tick(double nowMs) { m_smoother.tick(nowMs); }
    // Termina o traço e empilha o desfazer. Devolve a área total alterada.
    QRect end();
    // Área alterada desde a última chamada (para o canvas recompor só ela).
    QRect takeDirty();
    QRect totalDirty() const { return m_total; }
    // O que o `end()` ainda desenhou (a ponta da curva): o canvas recompõe só isso.
    QRect tail() const { return m_tail; }
    bool empty() const { return m_total.isEmpty(); }

private:
    void line(const SPoint &a, const SPoint &b) override;
    void bezier(const SPoint &a, const QPointF &c1, const QPointF &c2, const SPoint &b) override;
    void emit_(const QVector<Stamp> &stamps);
    void apply(const QRect &r);

    AnimDoc *m_doc;
    int m_frame;
    QString m_layerId;
    BrushDef m_brush;
    QColor m_color;
    bool m_erase;
    QImage m_before, m_mask;
    StampWalker m_walker;
    StrokeRec m_rec;

    FreehandSmoother m_smoother;
    bool m_began = false;
    QRect m_pending, m_total, m_tail;
};
