#pragma once

#include <QColor>
#include <QHash>
#include <QImage>
#include <QMatrix4x4>
#include <QObject>
#include <QTransform>
#include <QTimer>
#include <QVariantList>
#include <functional>

#include "engine/animdoc.h"
#include "engine/brush.h"
#include "engine/smoothing.h"
#include "input/penconfig.h"
#include "input/penmonitor.h"

#include "project/project.h"

// A sessão de edição: abas abertas, documento/quadro/camada ativos, ferramenta, pincel e cor. O QML só lê e escreve aqui.
class Editor : public QObject {
    Q_OBJECT
    Q_PROPERTY(Project *project READ project CONSTANT)
    Q_PROPERTY(AnimDoc *doc READ doc NOTIFY docChanged)
    Q_PROPERTY(bool hasDoc READ hasDoc NOTIFY docChanged)
    Q_PROPERTY(int frame READ frame WRITE setFrame NOTIFY frameChanged)
    Q_PROPERTY(QString layerId READ layerId WRITE setLayerId NOTIFY layerChanged)
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged)
    Q_PROPERTY(QString brushId READ brushId WRITE setBrushId NOTIFY brushChanged)
    Q_PROPERTY(double brushSize READ brushSize WRITE setBrushSize NOTIFY brushChanged)
    Q_PROPERTY(double gamma READ gamma WRITE setGamma NOTIFY brushChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(QStringList swatches READ swatches NOTIFY swatchesChanged)
    Q_PROPERTY(int fillGap READ fillGap WRITE setFillGap NOTIFY brushChanged)
    Q_PROPERTY(bool fillAll READ fillAll WRITE setFillAll NOTIFY brushChanged)
    Q_PROPERTY(QString smoothMode READ smoothMode WRITE setSmoothMode NOTIFY smoothChanged)
    Q_PROPERTY(double smoothDistance READ smoothDistance WRITE setSmoothDistance NOTIFY smoothChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY historyChanged)
    Q_PROPERTY(QString redoLabel READ redoLabel NOTIFY historyChanged)
    Q_PROPERTY(PenMonitor *pen READ pen CONSTANT)
    Q_PROPERTY(PenConfig *penConfig READ penConfig CONSTANT)
    Q_PROPERTY(QVariantList brushes READ brushList CONSTANT)
    Q_PROPERTY(QVariantList layers READ layers NOTIFY layersChanged)
    Q_PROPERTY(QVariantList layerRows READ layerRows NOTIFY layersChanged)
    Q_PROPERTY(QVariantList groups READ groupList NOTIFY layersChanged)
    Q_PROPERTY(QStringList views READ viewNames NOTIFY layersChanged)
    Q_PROPERTY(QString solo READ solo NOTIFY layersChanged)
    Q_PROPERTY(bool focusMode READ focusMode WRITE setFocusMode NOTIFY layersChanged)
    Q_PROPERTY(QStringList hiddenHere READ hiddenHere NOTIFY hiddenHereChanged)
    Q_PROPERTY(QVariantList boxes READ boxes NOTIFY boxesChanged)
    Q_PROPERTY(bool selecting READ selecting NOTIFY selectionStateChanged)
    Q_PROPERTY(QMatrix4x4 selMatrix READ selMatrix NOTIFY selectionStateChanged)
    Q_PROPERTY(QSizeF selSize READ selSize NOTIFY selectionStateChanged)
    Q_PROPERTY(bool selUniform READ selUniform WRITE setSelUniform NOTIFY selectionStateChanged)
    Q_PROPERTY(QString boxKind READ boxKind WRITE setBoxKind NOTIFY boxesChanged)
    Q_PROPERTY(int selectedBox READ selectedBox WRITE setSelectedBox NOTIFY boxesChanged)
    Q_PROPERTY(QVariantList frames READ frames NOTIFY framesChanged)
    Q_PROPERTY(QVariantList tabs READ tabs NOTIFY tabsChanged)
    Q_PROPERTY(int tabIndex READ tabIndex NOTIFY tabsChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool onion READ onion WRITE setOnion NOTIFY onionChanged)
    Q_PROPERTY(int onionBefore READ onionBefore WRITE setOnionBefore NOTIFY onionChanged)
    Q_PROPERTY(int onionAfter READ onionAfter WRITE setOnionAfter NOTIFY onionChanged)
    Q_PROPERTY(int lightbox READ lightbox NOTIFY onionChanged)
    Q_PROPERTY(QString animName READ animName NOTIFY docChanged)
    Q_PROPERTY(int frameCount READ frameCount NOTIFY framesChanged)
    Q_PROPERTY(int docWidth READ docWidth NOTIFY docChanged)
    Q_PROPERTY(int docHeight READ docHeight NOTIFY docChanged)
    Q_PROPERTY(int curHold READ curHold NOTIFY framesChanged)
    Q_PROPERTY(bool curHasPivot READ curHasPivot NOTIFY framesChanged)
    Q_PROPERTY(QPointF curPivot READ curPivot NOTIFY framesChanged)
    Q_PROPERTY(int fps READ fps WRITE setFps NOTIFY animChanged)
    Q_PROPERTY(QString loopMode READ loopMode WRITE setLoopMode NOTIFY animChanged)

public:
    explicit Editor(Project *project = nullptr, QObject *parent = nullptr);
    ~Editor() override;

    Project *project() const { return m_project; }
    AnimDoc *doc() const { return m_doc; }
    bool hasDoc() const { return m_doc != nullptr; }
    int frame() const { return m_frame; }
    void setFrame(int f);
    QString layerId() const { return m_layerId; }
    void setLayerId(const QString &id);
    QString tool() const { return m_tool; }
    void setTool(const QString &t);
    QString brushId() const { return m_brush.id; }
    void setBrushId(const QString &id);
    double brushSize() const { return sizeOf(activeBrushId()); }
    void setBrushSize(double s);
    double gamma() const { return m_brush.gamma; }
    void setGamma(double g);
    QColor color() const { return m_color; }
    void setColor(const QColor &c);
    QStringList swatches() const { return m_swatches; }
    int fillGap() const { return m_fillGap; }
    bool fillAll() const { return m_fillAll; }
    void setFillAll(bool v) { if (v != m_fillAll) { m_fillAll = v; emit brushChanged(); } }
    QString smoothMode() const { return m_smooth.mode; }
    void setSmoothMode(const QString &m);
    double smoothDistance() const { return m_smooth.distance; }
    void setSmoothDistance(double d);
    const SmoothingOptions &smoothing() const { return m_smooth; }
    void setFillGap(int g);
    bool canUndo() const { return m_doc && m_doc->history.canUndo(); }
    bool canRedo() const { return m_doc && m_doc->history.canRedo(); }
    QString undoLabel() const { return m_doc ? m_doc->history.undoLabel() : QString(); }
    QString redoLabel() const { return m_doc ? m_doc->history.redoLabel() : QString(); }
    PenMonitor *pen() { return &m_pen; }
    PenConfig *penConfig() { return &m_penCfg; }
    QVariantList brushList() const;
    QVariantList layers() const;
    QVariantList layerRows() const;
    QVariantList groupList() const;
    QStringList viewNames() const;
    QString solo() const { return m_doc ? m_doc->solo : QString(); }
    bool focusMode() const { return m_focus; }
    void setFocusMode(bool v);
    QStringList hiddenHere() const;
    QVariantList boxes() const;
    QString boxKind() const { return m_boxKind; }
    void setBoxKind(const QString &k);
    int selectedBox() const { return m_selBox; }
    void setSelectedBox(int i);
    // pode desenhar nesta camada? (visível na tela, sem bloqueio na camada nem no grupo, não escondida neste quadro)
    bool paintable(const LayerDef &l) const;
    QVariantList frames() const;
    QVariantList tabs() const;
    int tabIndex() const { return m_tab; }
    bool playing() const { return m_playing; }
    bool onion() const { return m_onion; }
    void setOnion(bool v);
    int onionBefore() const { return m_onionBefore; }
    void setOnionBefore(int v);
    int onionAfter() const { return m_onionAfter; }
    void setOnionAfter(int v);
    int lightbox() const { return m_lightbox; }
    QString animName() const;
    int frameCount() const { return m_doc ? m_doc->frames.size() : 0; }
    int docWidth() const { return m_doc ? m_doc->width() : 0; }
    int docHeight() const { return m_doc ? m_doc->height() : 0; }
    int curHold() const { return m_doc && m_frame < m_doc->frames.size() ? m_doc->frames[m_frame].hold : 1; }
    bool curHasPivot() const { return m_doc && m_frame < m_doc->frames.size() && m_doc->frames[m_frame].hasPivot; }
    QPointF curPivot() const { return m_doc && m_frame < m_doc->frames.size() ? m_doc->frames[m_frame].pivot : QPointF(); }
    int fps() const { return m_doc ? m_doc->fps : 12; }
    void setFps(int v);
    QString loopMode() const { return m_doc ? m_doc->loop : "loop"; }
    void setLoopMode(const QString &m);

    // o pincel de fato usado agora (a borracha é uma ferramenta própria)
    BrushDef currentBrush() const;
    const LayerDef *currentLayer() const;

    Q_INVOKABLE void newDocument(int w = 1024, int h = 1024);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void stepBrushSize(double factor);
    Q_INVOKABLE void addSwatch(const QColor &c);

    // abas
    Q_INVOKABLE void openAnim(const QString &charId, const QString &animId);
    Q_INVOKABLE void closeTab(int i);
    Q_INVOKABLE void activateTab(int i);
    Q_INVOKABLE void closeAll();

    // Seleção flutuante: levanta um pedaço da camada atual, que pode ser movido, escalado, girado e espelhado
    // antes de ser aplicado de volta (um único desfazer). Enquanto flutua, o buraco fica na camada.
    bool selecting() const { return m_selActive; }
    QMatrix4x4 selMatrix() const { return QMatrix4x4(m_selXf); }
    QSizeF selSize() const { return m_selActive ? QSizeF(m_selImg.size()) : QSizeF(); }
    bool selUniform() const { return m_selUniform; }
    void setSelUniform(bool v) { if (v != m_selUniform) { m_selUniform = v; emit selectionStateChanged(); } }
    const QImage &selImage() const { return m_selImg; }
    const QTransform &selTransform() const { return m_selXf; }
    int selFrame() const { return m_selActive && m_doc ? m_doc->frameIndex(m_selUid) : -1; }
    Q_INVOKABLE bool selectRect(double x, double y, double w, double h);   // levanta o conteúdo do retângulo (encolhido ao que tem tinta)
    Q_INVOKABLE bool selectAll();
    // Cola uma foto ou print NO QUADRO atual (camada atual) como seleção flutuante: já vem encaixada no canvas, dá para mover e
    // puxar os cantos, e depois é desenho como qualquer outro (aparece no papel vegetal, some pelo olho do quadro, sai na exportação).
    Q_INVOKABLE bool pasteFromClipboard();
    Q_INVOKABLE bool pasteImageFile(const QString &pathOrUrl);
    bool pasteImage(QImage img);
    Q_INVOKABLE void commitSelection();
    Q_INVOKABLE void cancelSelection();
    Q_INVOKABLE void deleteSelection();
    Q_INVOKABLE void flipSelection(bool horizontal);
    Q_INVOKABLE void rotateSelection(double degrees);
    Q_INVOKABLE void scaleSelection(double factor);
    Q_INVOKABLE int selHit(double x, double y, double tol) const;   // 0 fora, 1 dentro (mover), 2..5 cantos (escalar)
    void beginSelDrag(int kind, double x, double y);
    void dragSel(double x, double y);
    void endSelDrag();

    // caixas do quadro atual (hitbox/hurtbox/encaixe/evento)
    Q_INVOKABLE int addBox(const QString &kind, double x, double y, double w = 0, double h = 0);
    Q_INVOKABLE void removeBox(int i);
    Q_INVOKABLE void renameBox(int i, const QString &name);
    Q_INVOKABLE void copyBoxesToAllFrames();
    Q_INVOKABLE int boxAt(double x, double y, double tol) const;          // índice da caixa sob o ponto (-1 = nenhuma)
    Q_INVOKABLE bool boxCorner(int i, double x, double y, double tol) const;   // perto do canto de redimensionar?
    // edição ao vivo (arrastar): um único desfazer por arrasto
    void beginBoxEdit();
    void setBoxGeometry(int i, double x, double y, double w, double h);
    void endBoxEdit();
    const BoxDef *box(int i) const;

    // camadas: visibilidade
    Q_INVOKABLE void soloLayer(const QString &id);                 // Alt+clique no olho
    Q_INVOKABLE void setAllVisible(bool v);
    Q_INVOKABLE void showOnlyLayer(const QString &id);             // esconde as outras
    Q_INVOKABLE void invertVisibility();
    Q_INVOKABLE void toggleLayerAt(int n);                         // 1 = a de cima
    // vistas (conjuntos salvos de visibilidade)
    Q_INVOKABLE void saveView(const QString &name);
    Q_INVOKABLE void applyView(int i);
    Q_INVOKABLE void deleteView(int i);
    // grupos
    Q_INVOKABLE void createGroup(const QString &name = {}, const QString &layerId = {});
    Q_INVOKABLE void ungroup(const QString &id);
    Q_INVOKABLE void setLayerGroup(const QString &layerId, const QString &groupId);
    Q_INVOKABLE void setGroupProp(const QString &id, const QString &prop, const QVariant &value);
    Q_INVOKABLE void moveGroup(const QString &id, int dir);
    // camada escondida só em certos quadros
    Q_INVOKABLE void setCelHidden(const QString &layerId, bool hidden);
    Q_INVOKABLE void showOnlyHere(const QString &layerId);
    Q_INVOKABLE void showInAllFrames(const QString &layerId);

    // camadas
    Q_INVOKABLE void setLayerProp(const QString &id, const QString &prop, const QVariant &value);
    Q_INVOKABLE void addLayer(const QString &name = {});
    Q_INVOKABLE void deleteLayer(const QString &id);
    Q_INVOKABLE void moveLayer(const QString &id, int dir);
    Q_INVOKABLE void clearLayer(const QString &id);

    // quadros
    Q_INVOKABLE void addFrame(int at = -1, int copyFrom = -1, bool mirror = false);
    Q_INVOKABLE void deleteFrame(int i);
    Q_INVOKABLE void clearFrame(int i);
    Q_INVOKABLE void moveFrame(int from, int to);
    Q_INVOKABLE void setHold(int i, int hold);
    Q_INVOKABLE void setFrameOnion(int i, bool on);   // mostrar/ocultar o quadro como papel vegetal nos outros
    Q_INVOKABLE void setFramePivot(int i, double x, double y, bool has = true);
    Q_INVOKABLE void toggleLightbox(int i);
    Q_INVOKABLE QString thumbUrl(int i) const;
    Q_INVOKABLE void step(int delta);

    // reprodução
    Q_INVOKABLE void play();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void togglePlay() { m_playing ? stop() : play(); }

    // ferramentas que agem num ponto do documento
    Q_INVOKABLE void fillAt(double x, double y);
    Q_INVOKABLE void fillAllFramesAt(double x, double y);
    Q_INVOKABLE bool pickAt(double x, double y);

    void setDoc(AnimDoc *doc, bool owned);

signals:
    void docChanged();
    void frameChanged();
    void layerChanged();
    void layersChanged();
    void hiddenHereChanged();
    void boxesChanged();
    void selectionStateChanged();
    void selectionDirty(const QRect &docRect);   // área do desenho a recompor
    void framesChanged();
    void brushChanged();
    void smoothChanged();
    void colorChanged();
    void swatchesChanged();
    void toolChanged();
    void historyChanged();
    void tabsChanged();
    void playingChanged();
    void onionChanged();
    void animChanged();
    void message(const QString &text);

private:
    QString activeBrushId() const { return m_tool == "eraser" ? "eraser" : m_brush.id; }
    double sizeOf(const QString &id) const;
    void snapshot(const QString &label, const std::function<void()> &mutate);
    void attach(AnimDoc *d);
    void refreshAfterDocChange();
    void saveTabState();

    Project *m_project;
    AnimDoc *m_doc = nullptr;
    bool m_ownsDoc = false;
    int m_frame = 0;
    QString m_layerId = "linha";
    BrushDef m_brush;
    QVector<BrushDef> m_all;
    QHash<QString, double> m_sizes, m_gammas;
    QColor m_color{"#1d1d1f"};
    QStringList m_swatches;
    QString m_tool = "brush";
    int m_fillGap = 3;
    bool m_focus = false;
    bool m_selActive = false, m_selDiscard = false, m_selUniform = true;
    QImage m_selImg, m_selCelBefore;
    QTransform m_selXf, m_selXf0, m_selDragXf;
    QRect m_selSrc;
    QString m_selUid, m_selLayer;
    int m_selKind = 0;
    QPointF m_selStart;
    QRect selDirtyRect() const;
    void selChanged(const QRect &before);
    bool m_fillAll = false;
    QString m_boxKind = "hit";
    int m_selBox = -1;
    QVector<BoxDef> m_boxBefore;
    SmoothingOptions m_smooth;
    PenMonitor m_pen;
    PenConfig m_penCfg;
    bool m_onion = true;
    int m_onionBefore = 2, m_onionAfter = 1;
    int m_lightbox = -1;

    struct Tab { QString charId, animId; int frame = 0; QString layerId; };
    QVector<Tab> m_tabs;
    int m_tab = -1;

    bool m_playing = false;
    QTimer m_playTimer;
    qint64 m_tick = 0;
    QVector<int> m_seq;
};
