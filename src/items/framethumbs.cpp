#include "items/framethumbs.h"

#include "engine/editor.h"
#include <QPainter>

QImage FrameThumbs::requestImage(const QString &id, QSize *size, const QSize &requested) {
    const QStringList parts = id.split('/');
    AnimDoc *doc = m_editor->doc();
    const int i = parts.value(0).toInt();
    QImage out(requested.isValid() ? requested : QSize(96, 96), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    if (doc && i >= 0 && i < doc->frames.size()) {
        QImage full(doc->size(), QImage::Format_ARGB32_Premultiplied);
        composeFrame(*doc, i, QRect(), full, {ComposeOpts::Export});
        const QImage scaled = full.scaled(out.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QPainter p(&out);
        p.drawImage((out.width() - scaled.width()) / 2, (out.height() - scaled.height()) / 2, scaled);
    }
    if (size) *size = out.size();
    return out;
}
