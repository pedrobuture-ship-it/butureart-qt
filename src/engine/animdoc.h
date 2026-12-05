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
    QSet<QString> hidden;   // camadas escondidas só neste quadro
    bool noOnion = false;   // este quadro não aparece como papel vegetal nos outros
    QVector<BoxDef> boxes;  // hitboxes, hurtboxes, pontos de encaixe e eventos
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
    QVector<GroupDef> groups;
    QVector<ViewDef> views;
    // estado só de exibição (não é salvo): solo de uma camada e destaque da camada atual
    QString solo, focusId;
    QVector<Frame> frames;
    QString name = "Animação";
    int fps = 12;
    QString loop = "loop";
    QStringList tags;
    History history;

    int layerIndex(const QString &id) const;
    const LayerDef *layer(const QString &id) const;
    const GroupDef *group(const QString &id) const;
    int groupIndex(const QString &id) const;
    QString newUid();
    int addFrame(int at = -1);   // devolve o índice criado
    int frameIndex(const QString &uid) const;

    // Muda o tamanho da tela. "canvas": o desenho fica no tamanho, ancorado em (ax, ay) de 0 a 1 (corta ou ganha espaço);
    // "scale": o desenho é escalado de forma uniforme para caber, centralizado. Devolve a transformação aplicada.
    QTransform resizeCanvas(int w, int h, const QString &mode, double ax, double ay);

    const QImage *cel(int frame, const QString &layerId) const;
    QImage &ensureCel(int frame, const QString &layerId);
    void setCel(int frame, const QString &layerId, const QImage &img);

    // Marca o quadro como alterado e avisa as vistas (r vazio = quadro inteiro).
    void notifyPainted(int frame, const QRect &r);
    void notifyStructure();
    // Fim de um traço/edição: o projeto agenda o salvamento (a vista já foi atualizada durante o traço).
    void notifyEdited(int frame) { markDirty(frame); emit edited(); }
    void notifyLayers() { emit layersChanged(); notifyStructure(); }
    // mudança de exibição de camadas (olho, opacidade de exibição): salva o personagem, sem reescrever quadros
    void notifyView() { emit layersChanged(); emit displayChanged(); }
    // solo/destaque: só a tela muda
    void notifyDisplay() { emit displayChanged(); }
    const QSet<QString> &dirty() const { return m_dirty; }
    void clearDirty() { m_dirty.clear(); }
    void markDirty(int frame);

signals:
    void painted(int frame, const QRect &rect);
    void structureChanged();
    void layersChanged();
    void displayChanged();
    void edited();

private:
    int m_w, m_h;
    int m_uid = 1;
    QSet<QString> m_dirty;
};

// Mistura as camadas visíveis de um quadro em `dst` (ARGB32 premultiplicado, tamanho do documento) só dentro de `r`.
// Onde o quadro será mostrado; cada camada tem uma chave para cada contexto.
struct ComposeOpts {
    enum Ctx {
        Screen,     // a tela de edição: olho (visible), opacidade de exibição, solo e destaque
        Onion,      // papel vegetal: olho e "papel vegetal"
        Playback,   // reprodução: "reprodução"
        Export      // PNG final e miniaturas: "exportação" (inFinal)
    };
    Ctx ctx = Screen;
};
void composeFrame(const AnimDoc &doc, int frame, const QRect &r, QImage &dst, const ComposeOpts &opts = {});
void putPatch(QImage &dst, const QImage &patch, const QPoint &at);
