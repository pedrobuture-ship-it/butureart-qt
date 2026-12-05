#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QQuickPaintedItem>
#include <QTimer>

#include "engine/editor.h"

// Prévia da animação em loop, independente do canvas: serve a janela flutuante.
// Usa o contexto "reprodução" das camadas e acompanha edições feitas enquanto toca.
class AnimPreview : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Editor *editor READ editor WRITE setEditor NOTIFY editorChanged)
    Q_PROPERTY(bool playing READ playing WRITE setPlaying NOTIFY playingChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(QString background READ background WRITE setBackground NOTIFY backgroundChanged)   // dark | light | checker
    Q_PROPERTY(int frame READ frame NOTIFY frameChanged)
    Q_PROPERTY(bool followEditor READ followEditor WRITE setFollowEditor NOTIFY followChanged)   // mostra o quadro que está sendo editado
public:
    explicit AnimPreview(QQuickItem *parent = nullptr);

    Editor *editor() const { return m_editor; }
    void setEditor(Editor *e);
    bool playing() const { return m_playing; }
    void setPlaying(bool v);
    double speed() const { return m_speed; }
    void setSpeed(double v);
    QString background() const { return m_bg; }
    void setBackground(const QString &b);
    int frame() const { return m_index; }
    bool followEditor() const { return m_follow; }
    void setFollowEditor(bool v);

    void paint(QPainter *p) override;

signals:
    void editorChanged();
    void playingChanged();
    void speedChanged();
    void backgroundChanged();
    void frameChanged();
    void followChanged();

private:
    void rebuildSequence();
    void onTick();
    void show(int index);
    void restartTimer();

    Editor *m_editor = nullptr;
    QTimer m_timer;
    QVector<int> m_seq;
    qint64 m_tick = 0;
    int m_index = 0;
    bool m_playing = true, m_follow = false;
    double m_speed = 1;
    QString m_bg = "checker";
    QImage m_img;
    int m_imgFrame = -1, m_imgRev = -1;
};
