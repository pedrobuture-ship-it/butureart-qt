#pragma once

#include <QImage>
#include <QRect>
#include <QVector>

// Balde de tinta para cartoon (porta de flood.ts): `wall` = alfa da camada de referência; pixels >= limiar são parede,
// `gap` fecha buracos de até ~2*gap px na linha, e a região volta a ocupar o espaço que a dilatação tomou.
struct FillResult {
    QVector<uchar> mask;   // 1 = pintar
    QRect bbox;            // vazio = nada
};

QVector<uchar> dilate(const QVector<uchar> &mask, int w, int h, int r);
FillResult floodMask(const QVector<uchar> &barrier, int w, int h, int sx, int sy);
FillResult fillRegion(const QVector<uchar> &alpha, int w, int h, int sx, int sy, int gap, int threshold = 40);
