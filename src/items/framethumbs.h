#pragma once

#include <QQuickImageProvider>

class Editor;

// Miniaturas dos quadros da animação aberta: image://frame/<índice>/<revisão>/<uid>. A revisão muda quando o quadro muda.
class FrameThumbs : public QQuickImageProvider {
public:
    explicit FrameThumbs(Editor *editor) : QQuickImageProvider(QQuickImageProvider::Image), m_editor(editor) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requested) override;

private:
    Editor *m_editor;
};
