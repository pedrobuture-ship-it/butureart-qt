#include "flood.h"

#include <algorithm>
#include <limits>

QVector<uchar> dilate(const QVector<uchar> &mask, int w, int h, int r) {
    if (r <= 0) return mask;
    QVector<uchar> tmp(w * h, 0), out(w * h, 0);
    const int NEG = std::numeric_limits<int>::min() / 2, POS = std::numeric_limits<int>::max() / 2;
    for (int y = 0; y < h; ++y) {
        const int row = y * w;
        int last = NEG;
        for (int x = 0; x < w; ++x) {
            if (mask[row + x]) last = x;
            if (x - last <= r) tmp[row + x] = 1;
        }
        last = POS;
        for (int x = w - 1; x >= 0; --x) {
            if (mask[row + x]) last = x;
            if (last - x <= r) tmp[row + x] = 1;
        }
    }
    for (int x = 0; x < w; ++x) {
        int last = NEG;
        for (int y = 0; y < h; ++y) {
            if (tmp[y * w + x]) last = y;
            if (y - last <= r) out[y * w + x] = 1;
        }
        last = POS;
        for (int y = h - 1; y >= 0; --y) {
            if (tmp[y * w + x]) last = y;
            if (last - y <= r) out[y * w + x] = 1;
        }
    }
    return out;
}

FillResult floodMask(const QVector<uchar> &barrier, int w, int h, int sx, int sy) {
    FillResult res;
    res.mask = QVector<uchar>(w * h, 0);
    if (sx < 0 || sy < 0 || sx >= w || sy >= h || barrier[sy * w + sx]) return res;
    uchar *mask = res.mask.data();
    int x0 = sx, x1 = sx, y0 = sy, y1 = sy;
    QVector<int> stack{sx, sy};
    while (!stack.isEmpty()) {
        const int y = stack.takeLast();
        int x = stack.takeLast();
        while (x >= 0 && !barrier[y * w + x] && !mask[y * w + x]) --x;
        ++x;
        bool up = false, down = false;
        while (x < w && !barrier[y * w + x] && !mask[y * w + x]) {
            mask[y * w + x] = 1;
            x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
            if (y > 0) {
                const bool free = !barrier[(y - 1) * w + x] && !mask[(y - 1) * w + x];
                if (!up && free) { stack << x << y - 1; up = true; } else if (up && !free) up = false;
            }
            if (y < h - 1) {
                const bool free = !barrier[(y + 1) * w + x] && !mask[(y + 1) * w + x];
                if (!down && free) { stack << x << y + 1; down = true; } else if (down && !free) down = false;
            }
            ++x;
        }
    }
    res.bbox = QRect(QPoint(x0, y0), QPoint(x1, y1));
    return res;
}

FillResult fillRegion(const QVector<uchar> &alpha, int w, int h, int sx, int sy, int gap, int threshold) {
    QVector<uchar> wall(w * h);
    for (int i = 0; i < w * h; ++i) wall[i] = alpha[i] >= threshold ? 1 : 0;
    const QVector<uchar> closed = dilate(wall, w, h, gap);
    FillResult res = floodMask(closed, w, h, sx, sy);
    if (res.bbox.isEmpty()) return res;
    QVector<uchar> grown = dilate(res.mask, w, h, gap);
    int bx0 = w, by0 = h, bx1 = -1, by1 = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            const uchar on = (grown[i] && !wall[i]) ? 1 : res.mask[i];
            grown[i] = on;
            if (on) { bx0 = std::min(bx0, x); bx1 = std::max(bx1, x); by0 = std::min(by0, y); by1 = std::max(by1, y); }
        }
    res.mask = grown;
    res.bbox = bx1 < 0 ? QRect() : QRect(QPoint(bx0, by0), QPoint(bx1, by1));
    return res;
}
