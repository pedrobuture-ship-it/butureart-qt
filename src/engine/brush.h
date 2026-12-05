#pragma once

#include <QImage>
#include <QString>
#include <QVector>
#include <QRect>

// Pincéis e carimbos, portados de brush.ts. Raio e opacidade de cada carimbo vêm da pressão;
// os carimbos são espaçados pelo diâmetro, interpolando a pressão entre as amostras.

struct BrushDef {
    QString id, name;
    enum Kind { Pencil, Ink, Paint, Eraser } kind = Pencil;
    double size = 8;          // diâmetro máximo, px do documento
    double minSize = 0.25;    // fração do diâmetro com pressão ~0
    double hardness = 0.8;    // 1 = borda dura
    double opacity = 1;
    double spacing = 0.08;    // fração do diâmetro
    bool pressureSize = true;
    bool pressureOpacity = false;
    double gamma = 1;         // < 1 = mais sensível
};

QVector<BrushDef> defaultBrushes();

struct Stamp {
    double x = 0, y = 0, radius = 1, alpha = 1;
};

struct Dynamics {
    double radius, alpha;
};

double pressureCurve(double p, double gamma);
Dynamics dynamics(const BrushDef &b, double pressure);

struct StrokePoint {
    double x = 0, y = 0, p = 0;
};

// Gera carimbos igualmente espaçados ao longo do traço.
class StampWalker {
public:
    explicit StampWalker(const BrushDef &b) : m_brush(b) {}
    QVector<Stamp> start(const StrokePoint &pt);
    QVector<Stamp> move(const StrokePoint &pt);

private:
    double step(double p) const;
    BrushDef m_brush;
    StrokePoint m_last;
    bool m_has = false;
    double m_next = 0;
};

// Desenha um carimbo numa máscara de alfa (8 bits), guardando o máximo: o traço não "acumula" por cima de si mesmo.
// Devolve a área tocada.
QRect stampMask(QImage &mask, const Stamp &s, double hardness);
