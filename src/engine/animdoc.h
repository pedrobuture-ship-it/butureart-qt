#pragma once

#include <QHash>
#include <QImage>
#include <QObject>
#include <QSet>

#include "engine/history.h"
#include "project/types.h"

// Pixels de um personagem/animação: uma imagem por (quadro, camada), criada só quando há desenho.
struct Frame {
    QString uid;
    int hold = 1;
    bool hasPivot = false;
    QPointF pivot;
    QHash<QString, QImage> cels;
    QVector<StrokeRec> strokes;
    int rev = 0;   // muda a cada alteração (as miniaturas se atualizam por ele)
};

class AnimDoc : public QObject {
    Q_OBJECT
public:
    AnimDoc(int w, int h, QObject *parent = nullptr);

    int width() const { return m_w; }
    int height() const { return m_h; }
    QSize size() const { return {m_w, m_h}; }

    QVector<LayerDef> layers;
    QVector<Frame> frames;
    QString name = "Animação";
    int fps = 12;
    QString loop = "loop";
    QStringList tags;
    History history;

    int layerIndex(const QString &id) const;
    const LayerDef *layer(const QString &id) const;
    QString newUid();
    int addFrame(int at = -1);   // devolve o índice criado
    int frameIndex(const QString &uid) const;

    const QImage *cel(int frame, const QString &layerId) const;
    QImage &ensureCel(int frame, const QString &layerId);
    void setCel(int frame, const QString &layerId, const QImage &img);

    // Marca o quadro como alterado e avisa as vistas (r vazio = quadro inteiro).
    void notifyPainted(int frame, const QRect &r);
    void notifyStructure();
    // Fim de um traço/edição: o projeto agenda o salvamento (a vista já foi atualizada durante o traço).
    void notifyEdited(int frame) { markDirty(frame); emit edited(); }
    void notifyLayers() { emit layersChanged(); notifyStructure(); }
    const QSet<QString> &dirty() const { return m_dirty; }
    void clearDirty() { m_dirty.clear(); }
    void markDirty(int frame);

signals:
    void painted(int frame, const QRect &rect);
    void structureChanged();
    void layersChanged();
    void edited();

private:
    int m_w, m_h;
    int m_uid = 1;
    QSet<QString> m_dirty;
};

// Mistura as camadas visíveis de um quadro em `dst` (ARGB32 premultiplicado, tamanho do documento) só dentro de `r`.
struct ComposeOpts {
    bool finalOnly = false;
    bool ignoreVisibility = false;
};
void composeFrame(const AnimDoc &doc, int frame, const QRect &r, QImage &dst, const ComposeOpts &opts = {});
void putPatch(QImage &dst, const QImage &patch, const QPoint &at);
