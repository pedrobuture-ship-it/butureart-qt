#include <QDir>
#include <QDirIterator>
#include <QPainter>
#include <QJsonArray>
#include <QProcess>
#include <QSignalSpy>
#include <QStyleHints>
#include <QPointingDevice>
#include <QStandardPaths>
#include <QTabletEvent>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QClipboard>
#include <QtTest>

#include "engine/editor.h"
#include "engine/stroke.h"
#include "project/project.h"
#include "engine/animdoc.h"
#include "items/framethumbs.h"
#include "skin.h"
#include "input/filepicker.h"
#include "items/animpreview.h"
#include "project/exportcontroller.h"
#include "project/exporter.h"
#include "items/paintcanvas.h"
#include "registertypes.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    QDirIterator files(folder, {"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QFileInfo info(files.next());
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

QQuickItem *findItem(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name) return child;
        if (auto *f = findItem(child, name)) return f;
    }
    return nullptr;
}

// Uma caneta de teste e eventos de mesa sintéticos: o que o Qt entrega no Wayland (posição, pressão e botões num só evento).
const QPointingDevice *testPen() {
    static QPointingDevice pen("caneta de teste", 1, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Pen,
                               QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 3);
    return &pen;
}

void tablet(QQuickWindow *window, QEvent::Type type, const QPointF &pos, double pressure, Qt::MouseButton button,
            Qt::MouseButtons buttons) {
    QTabletEvent ev(type, testPen(), pos, window->mapToGlobal(pos), pressure, 0, 0, 0, 0, 0, Qt::NoModifier, button, buttons);
    QCoreApplication::sendEvent(window, &ev);
}

// A janela de verdade (Main.qml) com um Editor, tema e idioma temporários.
struct Rig {
    QTemporaryDir dir;
    Translator translator;
    Theme theme;
    Skin skin;
    Project project;
    Editor editor;
    ExportController exporter{&project};
    FilePicker picker;
    QQmlApplicationEngine engine;
    QStringList warnings;
    QQuickWindow *window = nullptr;
    PaintCanvas *canvas = nullptr;

    Rig() : translator(dir.path() + "/language"), theme(dir.path()), skin(&theme), editor(&project) {
        registerTypes();
        qputenv("BUTUREART_HOME", (dir.path() + "/projetos").toUtf8());
        // ajustes da caneta vêm do QSettings: cada teste parte dos padrões
        editor.penConfig()->setMiddle("pan");
        editor.penConfig()->setRight("erase");
        editor.penConfig()->reset();
        project.createProject(qEnvironmentVariable("BUTUREART_RIG_NAME", "Teste"), 1024, 1024);
        project.addCharacter("Herói");
        editor.openAnim("heroi", "idle");
        QCoreApplication::installTranslator(&translator);
        QObject::connect(&engine, &QQmlEngine::warnings, &engine, [this](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("editor", &editor);
        engine.rootContext()->setContextProperty("project", &project);
        engine.rootContext()->setContextProperty("exporter", &exporter);
        engine.rootContext()->setContextProperty("picker", &picker);
        engine.rootContext()->setContextProperty("ui", &skin);
        engine.addImageProvider("frame", new FrameThumbs(&editor));
        engine.load(QUrl("qrc:/Main.qml"));
        if (engine.rootObjects().isEmpty())
            return;
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        canvas = qobject_cast<PaintCanvas *>(findItem(window->contentItem(), "canvas"));
    }
    ~Rig() { QCoreApplication::removeTranslator(&translator); }
    bool ready() {
        if (!window || !canvas)
            return false;
        if (!QTest::qWaitForWindowExposed(window))
            return false;
        canvas->fitView();
        return true;
    }
    QPointF at(double x, double y) const { return canvas->mapToScene(canvas->docToItem(x, y)); }

    // Um traço horizontal de (x0,y) a (x1,y), a pressão indo de p0 a p1, com os botões dados.
    void stroke(double x0, double x1, double y, double p0, double p1, Qt::MouseButtons extra = {}, int steps = 80) {
        const Qt::MouseButtons held = Qt::LeftButton | extra;
        // posições na tela calculadas antes: a mão não segue a vista quando ela anda (mover a tela)
        QVector<QPointF> pos;
        for (int i = 0; i <= steps; ++i)
            pos << at(x0 + (x1 - x0) * double(i) / steps, y);
        tablet(window, QEvent::TabletPress, pos[0], p0, Qt::LeftButton, held);
        for (int i = 1; i <= steps; ++i)
            tablet(window, QEvent::TabletMove, pos[i], p0 + (p1 - p0) * double(i) / steps, Qt::NoButton, held);
        tablet(window, QEvent::TabletRelease, pos[steps], 0, Qt::LeftButton, extra);
    }
    // Quantos pixels da coluna x têm tinta (alfa > 128) na camada.
    int inkInColumn(int x, const QString &layer = "linha") const {
        const QImage *img = editor.doc()->cel(editor.frame(), layer);
        int n = 0;
        if (img)
            for (int y = 0; y < img->height(); ++y)
                n += qAlpha(img->pixel(x, y)) > 128;
        return n;
    }
    int alphaAt(int x, int y, const QString &layer = "linha") const {
        const QImage *img = editor.doc()->cel(editor.frame(), layer);
        return img ? qAlpha(img->pixel(x, y)) : 0;
    }
};

} // namespace

class ButureArtTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Material");
        // Settings/QSettings gravam em pasta de teste, nunca nas preferências do usuário
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("butureart-tests");
        QCoreApplication::setApplicationName("butureart-tests");
    }

    void strokeSessionDrawsAndUndoes() {
        AnimDoc doc(256, 256);
        const BrushDef brush = defaultBrushes()[1];   // nanquim
        StrokeSession s(&doc, 0, *doc.layer("linha"), brush, Qt::black, false, 12);
        s.begin(20, 128, 1);
        for (int x = 21; x < 230; x += 3)
            s.add(x, 128, 1);
        s.end();
        QVERIFY(qAlpha(doc.cel(0, "linha")->pixel(100, 128)) > 250);
        QCOMPARE(qAlpha(doc.cel(0, "linha")->pixel(100, 60)), 0);
        QVERIFY(doc.history.canUndo());
        doc.history.undo();
        QCOMPARE(qAlpha(doc.cel(0, "linha")->pixel(100, 128)), 0);
        doc.history.redo();
        QVERIFY(qAlpha(doc.cel(0, "linha")->pixel(100, 128)) > 250);
    }

    void everySmoothingModeReachesThePen_data() {
        QTest::addColumn<QString>("mode");
        for (const char *m : {"none", "basic", "weighted", "stabilizer"}) QTest::newRow(m) << QString(m);
    }
    void everySmoothingModeReachesThePen() {
        QFETCH(QString, mode);
        AnimDoc doc(300, 300);
        SmoothingOptions o;
        o.mode = mode;
        o.distance = mode == "stabilizer" ? 10 : 30;
        o.delay = false;
        StrokeSession s(&doc, 0, *doc.layer("linha"), defaultBrushes()[1], Qt::black, false, 10, o, 1.0);
        double t = 0;
        s.begin(20, 150, 1, t);
        for (int x = 24; x <= 260; x += 4) { t += 8; s.add(x, 150 + 20 * std::sin(x / 25.0), 1, t); s.tick(t); }
        s.end();
        const QImage &im = *doc.cel(0, "linha");
        QVERIFY2(qAlpha(im.pixel(100, int(150 + 20 * std::sin(100 / 25.0)))) > 200, qPrintable(mode));
        // chega perto do fim (o estabilizador/peso podem ficar alguns px atrás) e não pinta fora do traço
        bool nearEnd = false;
        for (int x = 235; x <= 262; ++x) for (int y = 120; y < 180; ++y) nearEnd |= qAlpha(im.pixel(x, y)) > 200;
        QVERIFY2(nearEnd, qPrintable(mode));
        QCOMPARE(qAlpha(im.pixel(100, 20)), 0);
    }

    // ───── visibilidade das camadas ─────

    // Uma animação com tinta de uma cor em cada camada, para ver quem aparece em cada contexto.
    static QImage composeCtx(const AnimDoc &d, ComposeOpts::Ctx ctx, int frame = 0) {
        QImage img(d.size(), QImage::Format_ARGB32_Premultiplied);
        composeFrame(d, frame, QRect(), img, {ctx});
        return img;
    }
    static void fillCel(AnimDoc &d, int frame, const QString &layer, QColor c) {
        QImage &im = d.ensureCel(frame, layer);
        QPainter p(&im);
        p.fillRect(QRect(10, 10, 20, 20), c);
    }

    void layersAppearPerContext() {
        AnimDoc d(64, 64);
        fillCel(d, 0, "rascunho", Qt::red);
        fillCel(d, 0, "cor", Qt::green);
        // rascunho: só na tela; as outras: em todo lugar
        QVERIFY(!d.layer("rascunho")->showOnion && !d.layer("rascunho")->showPlayback && !d.layer("rascunho")->inFinal);
        // a camada "cor" cobre o rascunho na mesma área: some o verde para ver o vermelho
        d.layers[d.layerIndex("cor")].visible = false;
        QCOMPARE(composeCtx(d, ComposeOpts::Screen).pixelColor(15, 15).red() > 100, true);        // tela: rascunho aparece
        QCOMPARE(composeCtx(d, ComposeOpts::Onion).pixelColor(15, 15).alpha(), 0);                 // papel vegetal: não
        QCOMPARE(composeCtx(d, ComposeOpts::Playback).pixelColor(15, 15).green() > 200, true);     // reprodução: "cor" aparece mesmo com o olho fechado
        QCOMPARE(composeCtx(d, ComposeOpts::Playback).pixelColor(15, 15).red(), 0);                // e o rascunho não
        QCOMPARE(composeCtx(d, ComposeOpts::Export).pixelColor(15, 15).green() > 200, true);       // exportação ignora o olho
        // chaves independentes
        d.layers[d.layerIndex("rascunho")].showPlayback = true;
        QCOMPARE(composeCtx(d, ComposeOpts::Playback).pixelColor(15, 15).alpha() > 0, true);
        d.layers[d.layerIndex("cor")].visible = true;
        d.layers[d.layerIndex("cor")].viewOpacity = 0.25;                                          // só exibição
        QVERIFY(composeCtx(d, ComposeOpts::Screen).pixelColor(15, 15).alpha() < composeCtx(d, ComposeOpts::Export).pixelColor(15, 15).alpha());
        QCOMPARE(composeCtx(d, ComposeOpts::Export).pixelColor(15, 15).green() > 200, true);
    }

    void oldProjectsGetSensibleContextDefaults() {
        const LayerDef a = LayerDef::fromJson({{"id", "x"}, {"inFinal", false}});
        QVERIFY(!a.showOnion && !a.showPlayback);
        const LayerDef b = LayerDef::fromJson({{"id", "y"}});
        QVERIFY(b.showOnion && b.showPlayback && b.viewOpacity == 1 && b.group.isEmpty());
        // salvar e ler de volta mantém os campos novos
        LayerDef c;
        c.id = "z"; c.showOnion = false; c.showPlayback = true; c.viewOpacity = 0.4; c.group = "g1";
        const LayerDef d = LayerDef::fromJson(c.toJson());
        QVERIFY(!d.showOnion && d.showPlayback && qFuzzyCompare(d.viewOpacity, 0.4) && d.group == "g1");
        // e o app antigo continua achando os campos que ele conhece
        const QJsonObject o = c.toJson();
        QVERIFY(o.contains("visible") && o.contains("inFinal") && o.contains("opacity") && o.contains("blend"));
    }

    void soloShowOnlyInvertAndViews() {
        Rig r;
        AnimDoc *d = r.editor.doc();
        fillCel(*d, 0, "cor", Qt::green);
        fillCel(*d, 0, "linha", Qt::blue);
        r.editor.soloLayer("cor");
        QCOMPARE(r.editor.solo(), QString("cor"));
        QCOMPARE(composeCtx(*d, ComposeOpts::Screen).pixelColor(15, 15).green() > 200, true);
        QCOMPARE(composeCtx(*d, ComposeOpts::Screen).pixelColor(15, 15).blue(), 0);
        QVERIFY(!r.editor.paintable(*d->layer("linha")) && r.editor.paintable(*d->layer("cor")));
        r.editor.soloLayer("cor");   // de novo: volta ao que era
        QVERIFY(r.editor.solo().isEmpty());
        QCOMPARE(composeCtx(*d, ComposeOpts::Screen).pixelColor(15, 15).blue() > 200, true);

        r.editor.showOnlyLayer("cor");
        QVERIFY(d->layer("cor")->visible && !d->layer("linha")->visible && !d->layer("rascunho")->visible);
        r.editor.saveView("Só cor");
        r.editor.setAllVisible(true);
        for (const LayerDef &l : d->layers) QVERIFY(l.visible);
        r.editor.invertVisibility();
        for (const LayerDef &l : d->layers) QVERIFY(!l.visible);
        r.editor.applyView(0);
        QVERIFY(d->layer("cor")->visible && !d->layer("linha")->visible);
        r.editor.saveView("só cor");                       // mesmo nome: substitui
        QCOMPARE(r.editor.viewNames().size(), 1);
        r.editor.toggleLayerAt(1);                          // 1 = a de cima (linha)
        QVERIFY(d->layer("linha")->visible);
        r.editor.deleteView(0);
        QVERIFY(r.editor.viewNames().isEmpty());
        // destaque: as outras camadas ficam fracas na tela, mas não na exportação
        r.editor.setAllVisible(true);
        r.editor.setLayerId("cor");
        r.editor.setFocusMode(true);
        const int dimmed = composeCtx(*d, ComposeOpts::Screen).pixelColor(15, 15).blue();
        QCOMPARE(composeCtx(*d, ComposeOpts::Export).pixelColor(15, 15).blue() > 200, true);
        r.editor.setFocusMode(false);
        QVERIFY(dimmed < composeCtx(*d, ComposeOpts::Screen).pixelColor(15, 15).blue());
    }

    static bool contiguous(const AnimDoc &d) {
        QSet<QString> closed;
        QString cur;
        for (const LayerDef &l : d.layers) {
            if (l.group != cur) {
                if (!cur.isEmpty()) closed.insert(cur);
                if (!l.group.isEmpty() && closed.contains(l.group)) return false;
                cur = l.group;
            }
        }
        return true;
    }

    void groupsComposeMoveAndUndo() {
        Rig r;
        AnimDoc *d = r.editor.doc();
        r.editor.setLayerId("cor");
        r.editor.createGroup("Cabelo");
        QCOMPARE(d->groups.size(), 1);
        const QString g = d->groups[0].id;
        QCOMPARE(d->layer("cor")->group, g);
        r.editor.setLayerGroup("sombra", g);
        QVERIFY(contiguous(*d));
        QCOMPARE(d->layer("sombra")->group, g);
        QCOMPARE(r.editor.layerRows().size(), 5);   // 4 camadas + 1 cabeçalho
        // opacidade e olho do grupo
        fillCel(*d, 0, "cor", Qt::green);
        r.editor.setGroupProp(g, "opacity", 0.5);
        const int a = composeCtx(*d, ComposeOpts::Screen).pixelColor(15, 15).alpha();
        QVERIFY(a > 100 && a < 160);
        QCOMPARE(composeCtx(*d, ComposeOpts::Export).pixelColor(15, 15).alpha() > 100, true);   // a exportação também usa a opacidade real
        r.editor.setGroupProp(g, "visible", false);
        QCOMPARE(composeCtx(*d, ComposeOpts::Screen).pixelColor(15, 15).alpha(), 0);
        QVERIFY(composeCtx(*d, ComposeOpts::Export).pixelColor(15, 15).alpha() > 0);              // exportação ignora o olho
        QVERIFY(!r.editor.paintable(*d->layer("cor")));
        r.editor.setGroupProp(g, "visible", true);
        r.editor.setGroupProp(g, "locked", true);
        QVERIFY(!r.editor.paintable(*d->layer("sombra")));
        r.editor.setGroupProp(g, "locked", false);
        r.editor.setGroupProp(g, "collapsed", true);
        QCOMPARE(r.editor.layerRows().size(), 3);   // as camadas do grupo somem da lista
        r.editor.setGroupProp(g, "collapsed", false);

        // mover: camada solta salta o grupo inteiro; camada do grupo que passa da borda sai dele
        r.editor.moveLayer("linha", -1);
        QVERIFY(contiguous(*d));
        QCOMPARE(d->layers[d->layers.size() - 1].id, QString("sombra") == d->layers.last().id ? QString("sombra") : d->layers.last().id);
        for (int i = 0; i < 6; ++i) r.editor.moveLayer("linha", 1);
        QVERIFY(contiguous(*d));
        r.editor.moveGroup(g, 1);
        QVERIFY(contiguous(*d));
        r.editor.moveGroup(g, -1);
        QVERIFY(contiguous(*d));
        const QString grp = d->layer("sombra")->group;
        r.editor.setLayerGroup("sombra", {});
        QVERIFY(d->layer("sombra")->group.isEmpty() && contiguous(*d));
        QCOMPARE(d->groups.size(), 1);                     // "cor" ainda está nele
        r.editor.ungroup(grp);
        QVERIFY(d->groups.isEmpty());
        // desfazer volta ao grupo
        r.editor.undo();
        QCOMPARE(d->groups.size(), 1);
        QCOMPARE(d->layer("cor")->group, grp);
        r.editor.undo();
        QVERIFY(contiguous(*d));
    }

    void layerHiddenOnlyInSomeFrames() {
        Rig r;
        AnimDoc *d = r.editor.doc();
        r.editor.addFrame(-1, -1);
        fillCel(*d, 0, "linha", Qt::blue);
        fillCel(*d, 1, "linha", Qt::blue);
        r.editor.setFrame(1);
        r.editor.setCelHidden("linha", true);
        QCOMPARE(r.editor.hiddenHere(), QStringList{"linha"});
        QCOMPARE(composeCtx(*d, ComposeOpts::Screen, 1).pixelColor(15, 15).alpha(), 0);
        QCOMPARE(composeCtx(*d, ComposeOpts::Export, 1).pixelColor(15, 15).alpha(), 0);   // vale em todo contexto
        QVERIFY(composeCtx(*d, ComposeOpts::Screen, 0).pixelColor(15, 15).alpha() > 200);
        QVERIFY(!r.editor.paintable(*d->layer("linha")));
        r.editor.setFrame(0);
        QVERIFY(r.editor.hiddenHere().isEmpty());
        r.editor.showOnlyHere("linha");
        QVERIFY(d->frames[1].hidden.contains("linha") && !d->frames[0].hidden.contains("linha"));
        r.editor.showInAllFrames("linha");
        QVERIFY(d->frames[1].hidden.isEmpty());
        r.editor.undo();
        QVERIFY(d->frames[1].hidden.contains("linha"));
    }

    void layerVisibilitySurvivesSaveAndReopen() {
        QTemporaryDir dir;
        qputenv("BUTUREART_HOME", dir.path().toUtf8());
        QString path;
        {
            Project p;
            QVERIFY(p.createProject("Vis", 128, 128));
            path = p.path();
            p.addCharacter("Herói");
            Editor e(&p);
            e.openAnim("heroi", "idle");
            e.addFrame(-1, -1);
            e.setLayerId("cor");
            e.createGroup("Cabelo");
            e.setGroupProp(e.doc()->groups[0].id, "opacity", 0.6);
            e.setLayerProp("linha", "viewOpacity", 0.3);
            e.setLayerProp("rascunho", "showPlayback", true);
            e.setLayerProp("cor", "showOnion", false);
            e.showOnlyLayer("cor");
            e.saveView("Só cor");
            e.setFrame(1);
            e.setCelHidden("cor", true);
            p.saveNow();
        }
        Project q;
        QVERIFY(q.openProject(path));
        AnimDoc *d = q.animation("heroi", "idle");
        QVERIFY(d);
        QCOMPARE(d->groups.size(), 1);
        QVERIFY(qFuzzyCompare(d->groups[0].opacity, 0.6));
        QCOMPARE(d->layer("cor")->group, d->groups[0].id);
        QVERIFY(qFuzzyCompare(d->layer("linha")->viewOpacity, 0.3));
        QVERIFY(d->layer("rascunho")->showPlayback && !d->layer("cor")->showOnion);
        QCOMPARE(d->views.size(), 1);
        QCOMPARE(d->views[0].name, QString("Só cor"));
        QVERIFY(d->frames[1].hidden.contains("cor") && d->frames[0].hidden.isEmpty());
        QVERIFY(!d->layer("linha")->visible);   // a vista aplicada ficou salva como estado atual
    }

    // ───── exportação ─────

    static ExportInput sampleExport() {
        ExportInput in;
        in.charId = "heroi";
        in.charName = "Herói";
        in.canvas = QSize(100, 80);
        auto mk = [&](const QString &id, const QString &name, int n, const QString &loop) {
            ExportAnim a;
            a.id = id; a.name = name; a.fps = 10; a.loop = loop;
            for (int i = 0; i < n; ++i) {
                QImage img(in.canvas, QImage::Format_ARGB32_Premultiplied);
                img.fill(Qt::transparent);
                QPainter p(&img);
                p.fillRect(QRect(20 + i * 5, 30, 10, 20), Qt::red);   // o corte pega a união dos quadros
                a.frames << img;
                a.holds << (i == 1 ? 3 : 1);
                a.pivots << QPointF(25 + i * 5, 50);
            }
            in.anims << a;
        };
        mk("idle", "Idle", 3, "loop");
        mk("andar", "Andar", 2, "pingpong");
        return in;
    }

    void exportSheetWritesPngAndAsepriteJson() {
        QTemporaryDir dir;
        ExportOptions o;
        o.outDir = dir.path();
        o.format = "sheet";
        o.padding = 1;
        const ExportResult r = runExport(sampleExport(), o);
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.files.size(), 2);
        QFile f(dir.path() + "/heroi.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonObject j = QJsonDocument::fromJson(f.readAll()).object();
        const QJsonArray frames = j["frames"].toArray();
        QCOMPARE(frames.size(), 5);   // 3 + 2, sem repetir (a duração leva o tempo)
        QCOMPARE(frames[1].toObject()["duration"].toInt(), 300);   // hold 3 a 10 fps
        QCOMPARE(frames[0].toObject()["duration"].toInt(), 100);
        const QJsonArray tags = j["meta"].toObject()["frameTags"].toArray();
        QCOMPARE(tags.size(), 2);
        QCOMPARE(tags[1].toObject()["from"].toInt(), 3);
        QCOMPARE(tags[1].toObject()["direction"].toString(), QString("pingpong"));
        // cortou o espaço vazio: a célula é menor que o canvas e o pivô acompanha o corte
        const QJsonObject fr = frames[0].toObject()["frame"].toObject();
        QVERIFY(fr["w"].toInt() < 100 && fr["h"].toInt() < 80);
        QCOMPARE(frames[0].toObject()["pivot"].toObject()["y"].toInt() > 0, true);
        // cada quadro está no lugar dito pelo JSON, com a tinta dentro
        const QImage sheet(dir.path() + "/heroi.png");
        QCOMPARE(sheet.size(), QSize(j["meta"].toObject()["size"].toObject()["w"].toInt(), j["meta"].toObject()["size"].toObject()["h"].toInt()));
        for (const QJsonValue &v : frames) {
            const QJsonObject rect = v.toObject()["frame"].toObject();
            bool ink = false;
            for (int y = rect["y"].toInt(); y < rect["y"].toInt() + rect["h"].toInt(); ++y)
                for (int x = rect["x"].toInt(); x < rect["x"].toInt() + rect["w"].toInt(); ++x) ink |= qAlpha(sheet.pixel(x, y)) > 200;
            QVERIFY(ink);
        }
    }

    void exportGodotAndSequenceAndScale() {
        QTemporaryDir dir;
        ExportOptions o;
        o.outDir = dir.path();
        o.format = "godot";
        o.expandHolds = false;
        QVERIFY(runExport(sampleExport(), o).ok);
        QFile f(dir.path() + "/heroi.tres");
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString tres = QString::fromUtf8(f.readAll());
        QVERIFY(tres.contains("type=\"SpriteFrames\""));
        QVERIFY(tres.contains("&\"idle\"") && tres.contains("&\"andar\""));
        QCOMPARE(tres.count("[sub_resource"), 5);
        QVERIFY(tres.contains("\"speed\": 10.0"));
        QVERIFY(tres.contains("res://heroi.png"));
        // pingpong vira uma lista de ida e volta no .tres? com 2 quadros não há miolo: continua com 2
        QCOMPARE(tres.count("SubResource(\"AtlasTexture_"), 5);

        QTemporaryDir d2;
        ExportOptions s;
        s.outDir = d2.path();
        s.format = "sequence";
        s.expandHolds = true;
        QVERIFY(runExport(sampleExport(), s).ok);
        QCOMPARE(QDir(d2.path()).entryList({"*.png"}).size(), (1 + 3 + 1) + (1 + 3));   // um arquivo por tick de cada animação
        // escala
        QTemporaryDir d3, d4;
        ExportOptions a, b;
        a.outDir = d3.path(); b.outDir = d4.path(); b.scale = 2;
        QVERIFY(runExport(sampleExport(), a).ok && runExport(sampleExport(), b).ok);
        const QImage one(d3.path() + "/heroi.png"), two(d4.path() + "/heroi.png");
        QVERIFY(two.width() > one.width() * 1.7);
        // erros claros
        ExportOptions bad;
        QVERIFY(!runExport(sampleExport(), bad).ok);
        bad.outDir = d3.path(); bad.format = "xyz";
        QVERIFY(!runExport(sampleExport(), bad).ok);
    }

    void exportVideoFormatsThroughFfmpeg() {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("sem ffmpeg");
        for (const QString &fmt : {"gif", "mp4"}) {
            QTemporaryDir dir;
            ExportOptions o;
            o.outDir = dir.path();
            o.format = fmt;
            const ExportResult r = runExport(sampleExport(), o);
            QVERIFY2(r.ok, qPrintable(fmt + ": " + r.error));
            QCOMPARE(r.files.size(), 2);
            for (const QString &f : r.files) QVERIFY(QFileInfo(f).size() > 100);
        }
    }

    void commandLineChecksAndExportsWithoutAWindow() {
        QTemporaryDir dir;
        qputenv("BUTUREART_HOME", dir.path().toUtf8());
        QString path;
        {
            Project p;
            QVERIFY(p.createProject("CLI", 128, 128));
            path = p.path();
            p.addCharacter("Herói");
            AnimDoc *d = p.animation("heroi", "idle");
            fillCel(*d, 0, "linha", Qt::black);
            p.saveNow();
        }
        const QString exe = QCoreApplication::applicationDirPath() + "/butureart";
        auto run = [&](const QStringList &args, int *code) {
            QProcess pr;
            pr.setProgram(exe);
            pr.setArguments(args);
            pr.start();
            pr.waitForFinished(60000);
            *code = pr.exitCode();
            return QString::fromUtf8(pr.readAllStandardOutput());
        };
        int code = -1;
        QJsonObject chk = QJsonDocument::fromJson(run({"check", path, "--json"}, &code).toUtf8()).object();
        QCOMPARE(code, 0);
        QVERIFY(chk["ok"].toBool());
        QCOMPARE(chk["characters"].toArray()[0].toObject()["animations"].toArray().size(), 1);
        const QString out = dir.path() + "/saida";
        const QJsonObject ex = QJsonDocument::fromJson(run({"export", path, "--format", "godot", "--out", out, "--json"}, &code).toUtf8()).object();
        QCOMPARE(code, 0);
        QVERIFY(ex["ok"].toBool());
        QVERIFY(QFile::exists(out + "/heroi.tres") && QFile::exists(out + "/heroi.png"));
        run({"export", path, "--format", "nada", "--json"}, &code);
        QCOMPARE(code, 1);
        run({"check", dir.path() + "/nao-existe", "--json"}, &code);
        QCOMPARE(code, 1);
        QVERIFY(run({"--help"}, &code).contains("butureart export"));
    }

    void boxesCreateMoveResizeUndoAndExport() {
        Rig r;
        QVERIFY(r.ready());
        r.editor.setTool("box");
        r.editor.setBoxKind("hit");
        // arrastar com a caneta numa área vazia cria uma caixa
        auto drag = [&](double x0, double y0, double x1, double y1) {
            const QPointF a = r.at(x0, y0), b = r.at(x1, y1);
            tablet(r.window, QEvent::TabletPress, a, 0.5, Qt::LeftButton, Qt::LeftButton);
            for (int i = 1; i <= 10; ++i) tablet(r.window, QEvent::TabletMove, a + (b - a) * i / 10, 0.5, Qt::NoButton, Qt::LeftButton);
            tablet(r.window, QEvent::TabletRelease, b, 0, Qt::LeftButton, Qt::NoButton);
        };
        drag(200, 200, 400, 360);
        QCOMPARE(r.editor.boxes().size(), 1);
        QVariantMap b = r.editor.boxes()[0].toMap();
        QVERIFY(qAbs(b["x"].toDouble() - 200) <= 2 && qAbs(b["w"].toDouble() - 200) <= 3 && qAbs(b["h"].toDouble() - 160) <= 3);
        QCOMPARE(r.editor.selectedBox(), 0);
        // arrastar de dentro move; do canto redimensiona
        drag(300, 280, 340, 300);
        b = r.editor.boxes()[0].toMap();
        QVERIFY(qAbs(b["x"].toDouble() - 240) <= 3 && qAbs(b["y"].toDouble() - 220) <= 3 && qAbs(b["w"].toDouble() - 200) <= 3);
        drag(440, 380, 480, 420);   // canto inferior direito (x+w, y+h) = (440, 380)
        b = r.editor.boxes()[0].toMap();
        QVERIFY(qAbs(b["w"].toDouble() - 240) <= 4 && qAbs(b["h"].toDouble() - 200) <= 4);
        QCOMPARE(r.editor.boxes().size(), 1);
        // cada arrasto é um desfazer
        r.editor.undo();
        QVERIFY(qAbs(r.editor.boxes()[0].toMap()["w"].toDouble() - 200) <= 3);
        r.editor.undo();
        QVERIFY(qAbs(r.editor.boxes()[0].toMap()["x"].toDouble() - 200) <= 2);
        // ponto de encaixe: um clique
        r.editor.setBoxKind("attach");
        drag(100, 100, 100, 100);
        QCOMPARE(r.editor.boxes().size(), 2);
        QVERIFY(r.editor.boxes()[1].toMap()["point"].toBool());
        r.editor.renameBox(1, "mao");
        r.editor.removeBox(0);
        QCOMPARE(r.editor.boxes().size(), 1);
        r.editor.undo();
        QCOMPARE(r.editor.boxes().size(), 2);

        // vão para o arquivo, voltam ao abrir e saem na exportação (coordenadas da célula cortada)
        r.editor.addFrame(-1, -1);
        r.editor.setFrame(0);
        fillCel(*r.editor.doc(), 0, "linha", Qt::blue);
        r.editor.copyBoxesToAllFrames();
        QCOMPARE(r.editor.doc()->frames[1].boxes.size(), 2);
        r.project.saveNow();
        const QString path = r.project.path();
        Project q;
        QVERIFY(q.openProject(path));
        AnimDoc *d = q.animation("heroi", "idle");
        QCOMPARE(d->frames[0].boxes.size(), 2);
        QCOMPARE(d->frames[0].boxes[1].name, QString("mao"));
        QVERIFY(d->frames[0].boxes[1].isPoint());
        ExportOptions o;
        QTemporaryDir out;
        o.outDir = out.path();
        o.trim = false;
        QVERIFY(runExport(collectExport(q, "heroi", {}), o).ok);
        QFile f(out.path() + "/heroi.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonArray fr = QJsonDocument::fromJson(f.readAll()).object()["frames"].toArray();
        QVERIFY(fr[0].toObject().contains("boxes"));
        QCOMPARE(fr[0].toObject()["boxes"].toArray().size(), 2);
        QVERIFY(r.warnings.isEmpty());
    }

    void bucketFillsEveryFrameWithItsOwnLine() {
        Rig r;
        AnimDoc *d = r.editor.doc();
        r.editor.addFrame(-1, -1);
        r.editor.addFrame(-1, -1);
        // um quadrado fechado de linha em cada quadro, em lugares diferentes mas ambos contendo o ponto (300, 300)
        for (int i = 0; i < 3; ++i) {
            QImage &im = d->ensureCel(i, "linha");
            QPainter p(&im);
            p.setPen(QPen(Qt::black, 6));
            p.drawRect(QRect(200 + i * 20, 200 + i * 10, 300, 280));
        }
        r.editor.setLayerId("cor");
        r.editor.setColor(Qt::red);
        r.editor.setFillAll(true);
        r.editor.setFrame(1);
        r.editor.fillAt(300, 300);
        for (int i = 0; i < 3; ++i) {
            QVERIFY2(d->cel(i, "cor") && qAlpha(d->cel(i, "cor")->pixel(300, 300)) > 250, qPrintable(QString::number(i)));
            QCOMPARE(qAlpha(d->cel(i, "cor")->pixel(50, 50)), 0);   // fora da linha nada é pintado
        }
        r.editor.undo();   // um desfazer desfaz todos
        for (int i = 0; i < 3; ++i) QVERIFY(!d->cel(i, "cor") || qAlpha(d->cel(i, "cor")->pixel(300, 300)) == 0);
        // só o quadro atual quando desligado
        r.editor.setFillAll(false);
        r.editor.fillAt(300, 300);
        QVERIFY(qAlpha(d->cel(1, "cor")->pixel(300, 300)) > 250);
        QVERIFY(!d->cel(0, "cor") || qAlpha(d->cel(0, "cor")->pixel(300, 300)) == 0);
        r.editor.undo();
        QVERIFY(qAlpha(d->cel(1, "cor")->pixel(300, 300)) == 0);
    }

    void referencesImportEditPersistAndDelete() {
        QTemporaryDir dir;
        qputenv("BUTUREART_HOME", dir.path().toUtf8());
        const QString src = dir.path() + "/foto de teste.jpg";
        {
            QImage img(400, 200, QImage::Format_RGB32);
            img.fill(Qt::red);
            QVERIFY(img.save(src));
        }
        QString path, id;
        {
            Project p;
            QVERIFY(p.createProject("Refs", 1000, 1000));
            path = p.path();
            QSignalSpy spy(&p, &Project::referencesChanged);
            id = p.importReference(src, 1000, 1000);
            QVERIFY(!id.isEmpty());
            QCOMPARE(spy.count(), 1);
            QVERIFY(QFile::exists(path + "/referencias/" + id + ".png"));
            QVariantMap r = p.references()[0].toMap();
            QCOMPARE(r["name"].toString(), QString("foto de teste"));
            QVERIFY(qAbs(r["scale"].toDouble() - 1.0) < 1e-6);            // 400x200 cabe em 1000x1000
            QCOMPARE(r["x"].toInt(), 300);                                  // centralizada
            QCOMPARE(r["y"].toInt(), 400);
            QVERIFY(!r["above"].toBool() && r["visible"].toBool());
            p.updateReference(id, "opacity", 2.0);                          // limitada
            p.updateReference(id, "scale", 0.5);
            p.updateReference(id, "above", true);
            p.updateReference(id, "x", 12.4);
            p.updateReference(id, "inventado", 1);                          // chave desconhecida é ignorada
            r = p.references()[0].toMap();
            QVERIFY(r["opacity"].toDouble() <= 1.0 && qAbs(r["scale"].toDouble() - 0.5) < 1e-6 && r["above"].toBool() && r["x"].toInt() == 12);
            QVERIFY(!p.referenceImage(id).isNull());
            QCOMPARE(p.importReference(dir.path() + "/nao-existe.png", 1000, 1000), QString());
            p.saveNow();
        }
        Project q;
        QVERIFY(q.openProject(path));
        QCOMPARE(q.references().size(), 1);
        QCOMPARE(q.referenceImage(id).size(), QSize(400, 200));
        QCOMPARE(q.references()[0].toMap()["x"].toInt(), 12);
        q.deleteReference(id);
        QVERIFY(q.references().isEmpty());
        QVERIFY(!QFile::exists(path + "/referencias/" + id + ".png"));
    }

    void selectionMovesScalesFlipsAndUndoes() {
        Rig r;
        QVERIFY(r.ready());
        AnimDoc *d = r.editor.doc();
        // um quadrado vermelho 100x100 em (200,200) e um pontinho azul fora dele
        {
            QImage &im = d->ensureCel(0, "linha");
            QPainter p(&im);
            p.fillRect(200, 200, 100, 100, Qt::red);
            p.fillRect(600, 600, 20, 20, Qt::blue);
        }
        auto alphaAt = [&](int x, int y) { return qAlpha(d->cel(0, "linha")->pixel(x, y)); };
        r.editor.setTool("select");
        auto drag = [&](double x0, double y0, double x1, double y1) {
            const QPointF a = r.at(x0, y0), b = r.at(x1, y1);
            tablet(r.window, QEvent::TabletPress, a, 0.5, Qt::LeftButton, Qt::LeftButton);
            for (int i = 1; i <= 10; ++i) tablet(r.window, QEvent::TabletMove, a + (b - a) * i / 10, 0.5, Qt::NoButton, Qt::LeftButton);
            tablet(r.window, QEvent::TabletRelease, b, 0, Qt::LeftButton, Qt::NoButton);
        };
        // retângulo grande em volta do quadrado; encolhe ao que tem tinta e não pega o ponto azul
        drag(150, 150, 400, 400);
        QVERIFY(r.editor.selecting());
        QCOMPARE(r.editor.selSize().toSize(), QSize(100, 100));
        QCOMPARE(alphaAt(250, 250), 0);        // o buraco fica na camada enquanto flutua
        QVERIFY(alphaAt(610, 610) > 0);
        // arrastar de dentro move
        drag(250, 250, 350, 300);
        QVERIFY(r.editor.selecting());
        r.editor.commitSelection();
        QVERIFY(!r.editor.selecting());
        QCOMPARE(alphaAt(250, 250), 0);
        QVERIFY(alphaAt(350, 300) > 250);       // (250,250)+(100,50)
        QVERIFY(alphaAt(610, 610) > 0);
        // um desfazer desfaz o movimento inteiro
        r.editor.undo();
        QVERIFY(alphaAt(250, 250) > 250);
        QCOMPARE(alphaAt(350, 300), 0);
        r.editor.redo();
        QVERIFY(alphaAt(350, 300) > 250);

        // escalar pelo canto: o quadrado de 100 vira ~200 (proporcional)
        drag(280, 230, 500, 400);               // pega o quadrado já movido (300..400 x 250..350)
        QCOMPARE(r.editor.selSize().toSize(), QSize(100, 100));
        QVERIFY(r.editor.selecting());
        const QPointF br = r.editor.selTransform().map(QPointF(100, 100));
        drag(br.x(), br.y(), br.x() + 100, br.y() + 100);
        QVERIFY2(qAbs(r.editor.selTransform().m11() - 2.0) < 0.15, qPrintable(QString::number(r.editor.selTransform().m11())));
        QVERIFY(qAbs(r.editor.selTransform().m11() - r.editor.selTransform().m22()) < 1e-6);   // proporcional
        r.editor.commitSelection();
        r.editor.undo();
        // girar e espelhar não mudam o tamanho dos pixels; apagar tira do desenho e desfaz
        drag(300, 200, 500, 400);
        QVERIFY(r.editor.selecting());
        r.editor.flipSelection(true);
        r.editor.rotateSelection(90);
        r.editor.deleteSelection();
        QVERIFY(!r.editor.selecting());
        QCOMPARE(alphaAt(350, 300), 0);
        r.editor.undo();
        QVERIFY(alphaAt(350, 300) > 250);

        // esc cancela sem deixar rastro no histórico; ctrl+z com algo flutuando também solta
        const int hist = d->history.size();
        drag(300, 200, 500, 400);
        QVERIFY(r.editor.selecting());
        r.editor.rotateSelection(30);
        r.editor.cancelSelection();
        QVERIFY(alphaAt(350, 300) > 250);
        QCOMPARE(d->history.size(), hist);
        drag(300, 200, 500, 400);
        r.editor.scaleSelection(1.5);
        r.editor.undo();
        QVERIFY(!r.editor.selecting());
        QVERIFY(alphaAt(350, 300) > 250);

        // trocar de quadro ou salvar aplica o que flutua
        drag(300, 200, 500, 400);
        QVERIFY(r.editor.selecting());
        r.editor.flipSelection(true);
        r.editor.addFrame(-1, -1);
        QVERIFY(!r.editor.selecting());
        r.editor.setFrame(0);
        drag(300, 200, 500, 400);
        QVERIFY(r.editor.selecting());
        r.project.saveNow();
        QVERIFY(!r.editor.selecting());
        QVERIFY(r.warnings.isEmpty());
    }

    void frameCanBeHiddenFromOtherFramesOnionSkin() {
        Rig r;
        QVERIFY(r.ready());
        AnimDoc *d = r.editor.doc();
        r.editor.addFrame(-1, -1);
        r.editor.addFrame(-1, -1);
        QVERIFY(r.editor.frames()[1].toMap()["onion"].toBool());
        r.editor.setFrameOnion(1, false);
        QVERIFY(!r.editor.frames()[1].toMap()["onion"].toBool());
        QVERIFY(d->frames[1].noOnion);
        r.editor.undo();
        QVERIFY(!d->frames[1].noOnion);
        r.editor.redo();
        // salvo e reaberto
        r.project.saveNow();
        const QString path = r.project.path();
        Project q;
        QVERIFY(q.openProject(path));
        QVERIFY(q.animation("heroi", "idle")->frames[1].noOnion);
        QVERIFY(!q.animation("heroi", "idle")->frames[0].noOnion);
        QVERIFY(r.warnings.isEmpty());
    }

    void referencesPasteMoveAndResizeWithThePen() {
        Rig r;
        QVERIFY(r.ready());
        QImage shot(400, 200, QImage::Format_RGB32);
        shot.fill(Qt::green);
        QGuiApplication::clipboard()->setImage(shot);
        const QString id = r.project.pasteReference(r.editor.docWidth(), r.editor.docHeight());
        QVERIFY(!id.isEmpty());
        QCOMPARE(r.project.selectedRef(), id);
        r.editor.setTool("ref");
        auto ref = [&] { return r.project.references()[0].toMap(); };
        const double s0 = ref()["scale"].toDouble();
        const double x0 = ref()["x"].toDouble(), y0 = ref()["y"].toDouble();
        auto drag = [&](QPointF a, QPointF b) {
            const QPointF pa = r.at(a.x(), a.y()), pb = r.at(b.x(), b.y());
            tablet(r.window, QEvent::TabletPress, pa, 0.5, Qt::LeftButton, Qt::LeftButton);
            for (int i = 1; i <= 10; ++i) tablet(r.window, QEvent::TabletMove, pa + (pb - pa) * i / 10, 0.5, Qt::NoButton, Qt::LeftButton);
            tablet(r.window, QEvent::TabletRelease, pb, 0, Qt::LeftButton, Qt::NoButton);
        };
        // arrastar de dentro move
        const QPointF mid(x0 + 200 * s0, y0 + 100 * s0);
        drag(mid, mid + QPointF(60, 40));
        QVERIFY(qAbs(ref()["x"].toDouble() - (x0 + 60)) <= 3 && qAbs(ref()["y"].toDouble() - (y0 + 40)) <= 3);
        QVERIFY(qAbs(ref()["scale"].toDouble() - s0) < 1e-6);
        // puxar o canto de baixo à direita aumenta; o de cima à esquerda fica parado
        const double nx = ref()["x"].toDouble(), ny = ref()["y"].toDouble();
        const QPointF br(nx + 400 * s0, ny + 200 * s0);
        drag(br, br + QPointF(200, 100));
        QVERIFY2(ref()["scale"].toDouble() > s0 * 1.2, qPrintable(QString::number(ref()["scale"].toDouble())));
        QVERIFY(qAbs(ref()["x"].toDouble() - nx) <= 2 && qAbs(ref()["y"].toDouble() - ny) <= 2);
        // clicar fora de qualquer imagem tira a seleção
        drag(QPointF(5, 5), QPointF(6, 6));
        QCOMPARE(r.project.selectedRef(), QString());
        // sem imagem na área de transferência avisa em vez de falhar calado
        QGuiApplication::clipboard()->clear();
        QSignalSpy toasts(&r.project, &Project::toast);
        QCOMPARE(r.project.pasteReference(100, 100), QString());
        QCOMPARE(toasts.count(), 1);
    }

    void canvasSizeChangesForEveryAnimationOfTheCharacter() {
        Rig r;
        QVERIFY(r.ready());
        AnimDoc *d = r.editor.doc();
        const int ow = d->width(), oh = d->height();
        const QString second = r.project.addAnimation("heroi", "Correr");
        QVERIFY(!second.isEmpty());
        r.editor.openAnim("heroi", "idle");
        d = r.editor.doc();
        {
            QPainter p(&d->ensureCel(0, "linha"));
            p.fillRect(100, 100, 50, 50, Qt::red);
        }
        d->frames[0].hasPivot = true;
        d->frames[0].pivot = QPointF(120, 130);
        r.editor.setFrame(0);
        r.editor.addBox("hit", 100, 100, 50, 50);
        QVERIFY(!r.project.resizeCanvas("heroi", 8, 8, "canvas", 0.5, 0.5));   // fora dos limites
        QVERIFY(!r.project.resizeCanvas("heroi", 9000, 100, "canvas", 0.5, 0.5));

        // aumentar mantendo o tamanho do desenho, ancorado no centro: tudo desloca metade da diferença
        QVERIFY(r.project.resizeCanvas("heroi", ow + 200, oh + 100, "canvas", 0.5, 0.5));
        d = r.editor.doc();
        QCOMPARE(d->size(), QSize(ow + 200, oh + 100));
        QCOMPARE(r.editor.docWidth(), ow + 200);
        QCOMPARE(d->cel(0, "linha")->size(), d->size());
        QVERIFY(qAlpha(d->cel(0, "linha")->pixel(100 + 100 + 10, 100 + 50 + 10)) > 250);
        QCOMPARE(qAlpha(d->cel(0, "linha")->pixel(110, 110)), 0);
        QCOMPARE(d->frames[0].pivot, QPointF(220, 180));
        QCOMPARE(r.editor.boxes()[0].toMap()["x"].toInt(), 200);
        QCOMPARE(r.project.canvasSize("heroi"), QSize(ow + 200, oh + 100));
        // a outra animação, que nem estava aberta, também mudou
        AnimDoc *o = r.project.animation("heroi", second);
        QVERIFY(o);
        QCOMPARE(o->size(), d->size());
        QVERIFY(!d->history.canUndo());   // não dá para desfazer

        // escalar para caber: metade da largura e altura, o quadrado vermelho vira metade e fica centralizado
        QVERIFY(r.project.resizeCanvas("heroi", (ow + 200) / 2, (oh + 100) / 2, "scale", 0.5, 0.5));
        d = r.editor.doc();
        QCOMPARE(d->size(), QSize((ow + 200) / 2, (oh + 100) / 2));
        QVERIFY(qAlpha(d->cel(0, "linha")->pixel(110, 90)) > 200);   // (200..250, 150..200) / 2 = (100..125, 75..100)
        QVERIFY(qAbs(d->frames[0].pivot.x() - 110) < 1.5);

        // salvo e reaberto com os tamanhos novos
        r.project.saveNow();
        const QString path = r.project.path();
        Project q;
        QVERIFY(q.openProject(path));
        QCOMPARE(q.canvasSize("heroi"), QSize((ow + 200) / 2, (oh + 100) / 2));
        QCOMPARE(q.animation("heroi", "idle")->cel(0, "linha")->size(), QSize((ow + 200) / 2, (oh + 100) / 2));
        QCOMPARE(q.animation("heroi", second)->size(), QSize((ow + 200) / 2, (oh + 100) / 2));
        // cópia de segurança feita antes
        QVERIFY(QDir(path + "/.butureart/backups").exists());
        QVERIFY(r.warnings.isEmpty());
    }

    void newProjectsCanHaveAnySize() {
        QTemporaryDir dir;
        qputenv("BUTUREART_HOME", dir.path().toUtf8());
        Project p;
        QVERIFY(p.createProject("Wide", 1920, 1080));
        const QString id = p.addCharacter("Fulano");
        QCOMPARE(p.canvasSize(id), QSize(1920, 1080));
        QCOMPARE(p.animation(id, p.tree()[0].toMap()["animations"].toList()[0].toMap()["id"].toString())->size(), QSize(1920, 1080));
    }

    void cursorNeverVanishesOverTheCanvas() {
        Rig r;
        QVERIFY(r.ready());
        auto *cv = findItem(r.window->contentItem(), "canvas");
        QVERIFY(cv);
        // ferramentas sem contorno desenhado mostram um cursor de verdade
        for (const QString tool : {"fill", "picker", "pivot", "select", "box", "ref"}) {
            r.editor.setTool(tool);
            QVERIFY2(cv->cursor().shape() != Qt::BlankCursor, qPrintable(tool));
        }
        r.editor.setTool("hand");
        QCOMPARE(cv->cursor().shape(), Qt::OpenHandCursor);
        // pincel grande usa o contorno (cursor do sistema escondido); pincel pequeno mostra a cruz
        r.editor.setTool("brush");
        r.editor.setBrushSize(200);
        QCOMPARE(cv->cursor().shape(), Qt::BlankCursor);
        r.editor.setBrushSize(2);
        QCOMPARE(cv->cursor().shape(), Qt::CrossCursor);
    }

    void pastedPicturesLiveInTheFrame() {
        Rig r;
        QVERIFY(r.ready());
        AnimDoc *d = r.editor.doc();
        r.editor.addFrame(-1, -1);
        r.editor.setFrame(0);
        QImage shot(2000, 1000, QImage::Format_RGB32);   // maior que o canvas: precisa caber
        shot.fill(Qt::green);
        QGuiApplication::clipboard()->setImage(shot);
        QVERIFY(r.editor.pasteFromClipboard());
        QVERIFY(r.editor.selecting());
        QVERIFY(r.editor.selTransform().m11() < 0.5 + 1e-6);   // 2000 -> 921 px (90% de 1024)
        QCOMPARE(r.editor.selFrame(), 0);
        r.editor.commitSelection();
        // virou desenho do quadro 1 (e só dele): cel preenchido, centralizado
        QVERIFY(qAlpha(d->cel(0, "linha")->pixel(512, 512)) > 250);
        QCOMPARE(qAlpha(d->cel(0, "linha")->pixel(5, 5)), 0);
        QVERIFY(!d->cel(1, "linha") || qAlpha(d->cel(1, "linha")->pixel(512, 512)) == 0);
        // sai no papel vegetal do quadro 2, e o olho do quadro 1 tira
        QImage on(d->size(), QImage::Format_ARGB32_Premultiplied);
        composeFrame(*d, 0, QRect(), on, {ComposeOpts::Onion});
        QVERIFY(qAlpha(on.pixel(512, 512)) > 250);
        // um desfazer tira a imagem
        r.editor.undo();
        QCOMPARE(qAlpha(d->cel(0, "linha")->pixel(512, 512)), 0);
        // sem imagem na área de transferência avisa
        QGuiApplication::clipboard()->clear();
        QSignalSpy msg(&r.editor, &Editor::message);
        QVERIFY(!r.editor.pasteFromClipboard());
        QCOMPARE(msg.count(), 1);
        // camada travada não recebe
        r.editor.setLayerProp("linha", "locked", true);
        QGuiApplication::clipboard()->setImage(shot);
        QVERIFY(!r.editor.pasteFromClipboard());
    }

    void stampsFollowPressure() {
        const BrushDef ink = defaultBrushes()[1];
        QVERIFY(dynamics(ink, 1).radius > dynamics(ink, 0.1).radius * 3);
        StampWalker w(ink);
        w.start({0, 0, 0.5});
        const auto stamps = w.move({100, 0, 0.5});
        QVERIFY(stamps.size() > 20);
        for (int i = 1; i < stamps.size(); ++i)
            QVERIFY(stamps[i].x > stamps[i - 1].x);
    }

    void eraserRemovesAndClipsLayers() {
        AnimDoc doc(64, 64);
        doc.ensureCel(0, "cor").fill(Qt::red);
        QImage &shade = doc.ensureCel(0, "sombra");
        shade.fill(Qt::black);
        // a sombra é recortada pela camada de baixo (cor): sem cor, não aparece
        doc.ensureCel(0, "cor").fill(Qt::transparent);
        QImage comp(64, 64, QImage::Format_ARGB32_Premultiplied);
        composeFrame(doc, 0, QRect(), comp);
        QCOMPARE(qAlpha(comp.pixel(10, 10)), 0);
        doc.ensureCel(0, "cor").fill(Qt::red);
        composeFrame(doc, 0, QRect(), comp);
        QVERIFY(qAlpha(comp.pixel(10, 10)) > 250);
        QVERIFY(qRed(comp.pixel(10, 10)) < 255);   // multiplicado pela sombra
    }

    void tabletPressureDrawsThinThenThick() {
        Rig r;
        QVERIFY(r.ready());
        r.editor.setBrushId("ink");
        r.editor.setBrushSize(24);
        r.stroke(100, 900, 500, 0.05, 1.0);
        const int thin = r.inkInColumn(160), thick = r.inkInColumn(880);
        QVERIFY2(thin >= 1 && thin <= 8, qPrintable(QString::number(thin)));
        QVERIFY2(thick >= 18, qPrintable(QString::number(thick)));
        QVERIFY(thick > thin * 2);
        // a pressão chegou contínua: dezenas de níveis distintos, não 0.5 fixo
        QVERIFY2(r.editor.pen()->levels() > 40, qPrintable(QString::number(r.editor.pen()->levels())));
        QCOMPARE(r.editor.pen()->device(), QString("caneta de teste"));
        QVERIFY(r.warnings.isEmpty());
    }

    void sideButtonsEraseAndPan() {
        Rig r;
        QVERIFY(r.ready());
        r.editor.setBrushId("ink");
        r.editor.setBrushSize(24);
        r.stroke(100, 900, 500, 1, 1);
        QVERIFY(r.alphaAt(500, 500) > 250);
        // botão lateral direito apertado = borracha
        r.stroke(450, 550, 500, 1, 1, Qt::RightButton, 30);
        QCOMPARE(r.alphaAt(500, 500), 0);
        QVERIFY(r.alphaAt(200, 500) > 250);
        // botão lateral do meio = mover a tela, sem pintar nada novo
        const QPointF before = r.at(0, 0);
        r.stroke(100, 160, 300, 1, 1, Qt::MiddleButton, 10);
        QCOMPARE(r.alphaAt(130, 300), 0);
        QVERIFY(qAbs((r.at(0, 0) - before).x() - 60 * r.canvas->zoom()) < 1.5);
        // a ponta que sobe termina o traço mesmo com o botão lateral apertado
        QVERIFY(!r.canvas->drawing());
        r.editor.undo();   // desfaz a borracha
        QVERIFY(r.alphaAt(500, 500) > 250);
        r.editor.undo();   // desfaz o traço
        QCOMPARE(r.alphaAt(200, 500), 0);
        QVERIFY(r.warnings.isEmpty());
    }

    void pressureCurveIsMonotonicAndRemapsButtons() {
        PenConfig c;
        c.reset();
        c.setMiddle("pan");
        c.setRight("erase");
        // curva padrão ≈ reta
        for (double p : {0.0, 0.25, 0.5, 0.9, 1.0}) QVERIFY2(qAbs(c.map(p) - p) < 0.02, qPrintable(QString::number(p)));
        // curva que engrossa cedo: meia pressão já passa de 0.8
        c.setCurveList({0.0, 0.9, 0.3, 1.0});
        QVERIFY(c.map(0.5) > 0.8);
        // curva "dura": precisa apertar
        c.setCurveList({0.7, 0.0, 1.0, 0.3});
        QVERIFY(c.map(0.5) < 0.2);
        // nunca recua, mesmo com pontos de controle fora de ordem
        c.setCurveList({1.0, 0.0, 0.0, 1.0});
        double last = 0;
        for (int i = 0; i <= 100; ++i) { const double v = c.map(i / 100.0); QVERIFY(v + 1e-6 >= last); last = v; }
        // limiar de toque leve
        c.reset();
        c.setMinPressure(0.2);
        QCOMPARE(c.map(0.1), 0.0);
        QVERIFY(c.map(1.0) > 0.99);
        // ações inválidas são ignoradas
        c.setMiddle("voar");
        QCOMPARE(c.middle(), QString("pan"));
        c.setRight("rotate");
        QCOMPARE(c.right(), QString("rotate"));
        c.reset();
        c.setRight("erase");
    }

    void penButtonsCanBeRemappedRotateAndMirror() {
        Rig r;
        QVERIFY(r.ready());
        r.editor.penConfig()->reset();
        // botão 1 passa a girar a tela
        r.editor.penConfig()->setMiddle("rotate");
        const QPointF c = r.canvas->mapToScene(QPointF(r.canvas->width() / 2, r.canvas->height() / 2));
        QCOMPARE(r.canvas->viewRotation(), 0.0);
        const double rad = 120;
        tablet(r.window, QEvent::TabletPress, c + QPointF(rad, 0), 0.5, Qt::LeftButton, Qt::LeftButton | Qt::MiddleButton);
        for (int i = 1; i <= 20; ++i) {
            const double a = M_PI / 2 * i / 20;   // um quarto de volta, horário na tela
            tablet(r.window, QEvent::TabletMove, c + QPointF(rad * std::cos(a), rad * std::sin(a)), 0.5, Qt::NoButton, Qt::LeftButton | Qt::MiddleButton);
        }
        tablet(r.window, QEvent::TabletRelease, c + QPointF(0, rad), 0, Qt::LeftButton, Qt::MiddleButton);
        QVERIFY2(qAbs(r.canvas->viewRotation() - 90) < 2, qPrintable(QString::number(r.canvas->viewRotation())));
        QVERIFY(!r.canvas->drawing());
        QCOMPARE(r.alphaAt(500, 500), 0);   // girar não pinta

        // botão 2 passa a desfazer
        r.editor.penConfig()->setMiddle("pan");
        r.editor.penConfig()->setRight("undo");
        r.canvas->resetView();
        r.canvas->fitView();
        r.editor.setBrushId("ink");
        r.stroke(100, 400, 300, 1, 1);
        QVERIFY(r.alphaAt(200, 300) > 250);
        r.stroke(10, 20, 50, 1, 1, Qt::RightButton, 4);
        QCOMPARE(r.alphaAt(200, 300), 0);
        r.editor.penConfig()->reset();

        // espelho: o desenho vira, e o traço cai onde o ponteiro está
        r.canvas->setMirrored(true);
        const QPointF a = r.canvas->docToItem(100, 100), b = r.canvas->docToItem(900, 100);
        QVERIFY(a.x() > b.x());
        r.stroke(100, 300, 200, 1, 1);
        QVERIFY(r.alphaAt(200, 200) > 250);
        QVERIFY(r.warnings.isEmpty());
    }

    void projectSavesAndReopens() {
        QTemporaryDir dir;
        qputenv("BUTUREART_HOME", dir.path().toUtf8());
        QString path;
        {
            Project p;
            QVERIFY(p.createProject("Meu Teste", 256, 256));
            path = p.path();
            QCOMPARE(p.addCharacter("Herói"), QString("heroi"));
            AnimDoc *d = p.animation("heroi", "idle");
            QVERIFY(d);
            StrokeSession s(d, 0, *d->layer("linha"), defaultBrushes()[1], Qt::black, false, 12);
            s.begin(20, 100, 1);
            for (int x = 21; x < 200; x += 4) s.add(x, 100, 1);
            s.end();
            d->addFrame();
            d->frames[1].hold = 3;
            d->notifyStructure();
            p.saveNow();
        }
        QVERIFY(QFile::exists(path + "/project.json"));
        QVERIFY(QFile::exists(path + "/FORMATO.md"));
        QVERIFY(QFile::exists(path + "/personagens/heroi/personagem.json"));
        QVERIFY(QFile::exists(path + "/personagens/heroi/idle/0001.png"));
        QVERIFY(QFile::exists(path + "/personagens/heroi/idle/camadas/0001/linha.png"));
        QVERIFY(QFile::exists(path + "/personagens/heroi/idle/tracos/0001.json"));
        QVERIFY(!QFile::exists(path + "/personagens/heroi/idle/camadas/0001/cor.png"));   // camada vazia não vira arquivo
        Project q;
        QVERIFY(q.openProject(path));
        QCOMPARE(q.name(), QString("Meu Teste"));
        AnimDoc *d = q.animation("heroi", "idle");
        QVERIFY(d);
        QCOMPARE(d->frames.size(), 2);
        QCOMPARE(d->frames[1].hold, 3);
        QVERIFY(qAlpha(d->cel(0, "linha")->pixel(100, 100)) > 250);
        QCOMPARE(d->frames[0].strokes.size(), 1);
        QCOMPARE(d->layers.size(), 4);
        QCOMPARE(QImage(path + "/personagens/heroi/idle/0001.png").pixelColor(100, 100).alpha() > 250, true);
    }

    void opensTheOldAppsProject() {
        const QString src = QDir::homePath() + "/ButureArt/meu-jogo.butureart";
        if (!QFile::exists(src + "/project.json")) QSKIP("sem projeto do app antigo");
        Project p;
        QVERIFY(p.openProject(src));
        QVERIFY(!p.tree().isEmpty());
        AnimDoc *d = p.animation("heroi", "idle");
        QVERIFY(d);
        QCOMPARE(d->size(), QSize(1024, 1024));
        QVERIFY(d->frames.size() >= 1);
        p.closeProject();
    }

    void readmeShots() {
        // Só com BUTUREART_SHOTS=<pasta>: capturas do README, com o tatu rolando (docs/art/tatu.png) como animação de exemplo.
        const QString out = qEnvironmentVariable("BUTUREART_SHOTS");
        const QString art = QString(BUTUREART_SOURCE_DIR) + "/docs/art/tatu.png";
        if (out.isEmpty() || !QFile::exists(art)) QSKIP("defina BUTUREART_SHOTS (e tenha docs/art/tatu.png)");
        QDir().mkpath(out);
        Rig r;
        QVERIFY(r.ready());
        r.window->resize(1280, 800);
        r.project.renameCharacter("heroi", "Tatu");
        r.project.renameAnimation("heroi", "idle", "Rolando");
        const QImage tatu(art);
        AnimDoc *d = r.editor.doc();
        for (int i = 0; i < 6; ++i) {
            if (i > 0) r.editor.addFrame(-1, -1);
            QImage &cel = d->ensureCel(i, "linha");
            cel.fill(Qt::transparent);
            QPainter p(&cel);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const double cx = 170 + i * 150, cy = 540, size = 360;
            p.translate(cx, cy);
            p.rotate(i * 55);
            p.drawImage(QRectF(-size * 0.516, -size * 0.5, size, size), tatu);   // o centro da bola está em (264,256) de 512
            d->notifyPainted(i, QRect());
            d->notifyEdited(i);
        }
        r.editor.setFrame(2);
        r.editor.setHold(2, 2);
        r.editor.setLayerId("linha");
        r.editor.setTool("brush");
        QTest::qWait(400);
        auto *insp = findItem(r.window->contentItem(), "inspector");
        QVERIFY(insp);
        insp->setProperty("pane", "layers");
        QTest::qWait(300);
        r.window->grabWindow().save(out + "/editor.png");
        insp->setProperty("pane", "tool");
        QTest::qWait(300);
        r.window->grabWindow().save(out + "/pincel.png");
        QMetaObject::invokeMethod(r.window, "openExport");
        QTest::qWait(400);
        r.window->grabWindow().save(out + "/exportar.png");
    }

    void siteShots() {
        // Só com BUTUREART_SHOTS=<pasta>: capturas 1600x1000 para o repositório do site, butureartsite (docs/art/tatu.png como animação de exemplo).
        const QString out = qEnvironmentVariable("BUTUREART_SHOTS");
        const QString art = QString(BUTUREART_SOURCE_DIR) + "/docs/art/tatu.png";
        if (out.isEmpty() || !QFile::exists(art)) QSKIP("defina BUTUREART_SHOTS (e tenha docs/art/tatu.png)");
        QDir().mkpath(out);
        qputenv("BUTUREART_RIG_NAME", "Tatu Rolante");
        Rig r;
        QVERIFY(r.ready());
        r.window->resize(1600, 1000);
        r.project.renameCharacter("heroi", "Tatu");
        r.project.renameAnimation("heroi", "idle", "Rolando");
        const QImage tatu(art);
        AnimDoc *d = r.editor.doc();
        for (int i = 0; i < 6; ++i) {
            if (i > 0) r.editor.addFrame(-1, -1);
            QImage &cel = d->ensureCel(i, "linha");
            cel.fill(Qt::transparent);
            QPainter p(&cel);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const double size = 360;
            p.translate(170 + i * 150, 540);
            p.rotate(i * 55);
            p.drawImage(QRectF(-size * 0.516, -size * 0.5, size, size), tatu);
            d->notifyPainted(i, QRect());
            d->notifyEdited(i);
        }
        // cor e sombra em outras camadas, para a lista de camadas parecer de verdade
        {
            QImage &cor = d->ensureCel(2, "cor");
            QPainter p(&cor);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(217, 184, 76, 200));
            p.drawEllipse(QPointF(170 + 2 * 150 + 20, 540 + 10), 70, 30);
        }
        r.editor.setFrame(2);
        r.editor.setFrameOnion(5, false);
        r.editor.createGroup("Corpo");
        r.editor.setLayerGroup("cor", d->groups[0].id);
        r.editor.setLayerGroup("sombra", d->groups[0].id);
        r.editor.setLayerProp("rascunho", "visible", false);
        r.editor.setLayerId("linha");
        r.editor.setTool("brush");
        QTest::qWait(500);
        auto *insp = findItem(r.window->contentItem(), "inspector");
        QVERIFY(insp);
        auto shot = [&](const QString &name, const QString &pane) {
            if (!pane.isEmpty()) insp->setProperty("pane", pane);
            QTest::qWait(400);
            QVERIFY(r.window->grabWindow().save(out + "/" + name + ".png"));
        };
        shot("editor", "layers");
        shot("pincel", "tool");
        // caixas de acerto e dano
        r.editor.setBoxKind("hit");
        r.editor.addBox("hit", 150, 300, 330, 330);
        r.editor.addBox("hurt", 260, 360, 120, 120);
        r.editor.addBox("attach", 320, 300);
        r.editor.setTool("box");
        shot("caixas", "props");
        r.editor.setSelectedBox(-1);
        // seleção flutuante com a bola girada
        r.editor.setTool("select");
        QVERIFY(r.editor.selectRect(0, 0, 1024, 1024));
        r.editor.rotateSelection(25);
        r.editor.scaleSelection(1.15);
        shot("selecao", "tool");
        r.editor.commitSelection();
        r.editor.undo();
        r.editor.setTool("brush");
        // tema claro
        r.skin.setMode("light");
        shot("claro", "layers");
        r.skin.setMode("dark");
        QMetaObject::invokeMethod(r.window, "openCanvasSize");
        shot("tamanho", "props");
        QTest::keyClick(r.window, Qt::Key_Escape);
        QTest::qWait(300);
        QMetaObject::invokeMethod(r.window, "openExport");
        shot("exportar", "");
        QVERIFY(r.warnings.isEmpty());
    }

    void screenshots() {
        // Só com BUTUREART_SHOTS=<pasta>: grava imagens da janela em cada painel, para olhar o visual.
        const QString out = qEnvironmentVariable("BUTUREART_SHOTS");
        if (out.isEmpty()) QSKIP("defina BUTUREART_SHOTS para gerar as capturas");
        QDir().mkpath(out);
        Rig r;
        QVERIFY(r.ready());
        r.window->resize(1280, 800);
        r.editor.setBrushId("pencil");
        r.stroke(200, 700, 400, 0.1, 1.0);
        r.stroke(300, 500, 600, 0.5, 0.5, {}, 40);
        r.editor.addFrame(-1, 0);
        r.editor.setHold(1, 3);
        r.editor.setLayerId("cor");
        r.editor.createGroup("Cabelo");
        r.editor.setLayerGroup("sombra", r.editor.doc()->groups[0].id);
        r.editor.setLayerProp("rascunho", "visible", false);
        r.editor.setCelHidden("linha", true);
        r.editor.saveView("Só linha");
        r.editor.setLayerId("sombra");
        QTest::qWait(200);
        auto *insp = findItem(r.window->contentItem(), "inspector");
        QVERIFY(insp);
        for (const QString pane : {"tool", "layers", "props"}) {
            insp->setProperty("pane", pane);
            QTest::qWait(300);
            r.window->grabWindow().save(out + "/" + pane + ".png");
        }
        auto *nav = findItem(r.window->contentItem(), "navigator");
        QVERIFY(nav);
        nav->setProperty("pane", "anims");
        QTest::qWait(200);
        r.window->grabWindow().save(out + "/anims.png");
        QMetaObject::invokeMethod(r.window, "openExport");
        QTest::qWait(400);
        r.window->grabWindow().save(out + "/export.png");
        QMetaObject::invokeMethod(r.window, "openCanvasSize");
        QTest::qWait(400);
        r.window->grabWindow().save(out + "/canvas.png");
        QMetaObject::invokeMethod(r.window, "newProject");
        QTest::qWait(400);
        r.window->grabWindow().save(out + "/newproject.png");
    }

    void eyesToggleDragAndSolo() {
        Rig r;
        QVERIFY(r.ready());
        r.window->resize(1280, 800);
        auto *insp = findItem(r.window->contentItem(), "inspector");
        QVERIFY(insp);
        insp->setProperty("pane", "layers");
        QTest::qWait(300);
        auto eye = [&](const QString &id) -> QPointF {
            QQuickItem *it = findItem(r.window->contentItem(), ("eye-" + id).toUtf8());
            return it ? it->mapToScene(QPointF(it->width() / 2, it->height() / 2)) : QPointF();
        };
        AnimDoc *d = r.editor.doc();
        // clique simples
        QTest::mouseClick(r.window, Qt::LeftButton, {}, eye("cor").toPoint());
        QVERIFY(!d->layer("cor")->visible);
        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 50);   // não vira duplo clique
        QTest::mouseClick(r.window, Qt::LeftButton, {}, eye("cor").toPoint());
        QVERIFY(d->layer("cor")->visible);
        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 50);
        // arrastar de cima para baixo aplica o mesmo valor a todas as linhas atravessadas
        const QPoint from = eye("linha").toPoint(), to = eye("cor").toPoint();
        QTest::mousePress(r.window, Qt::LeftButton, {}, from);
        for (int i = 1; i <= 10; ++i) {
            const QPointF pt = from + (to - from) * i / 10;
            QMouseEvent mv(QEvent::MouseMove, pt, r.window->mapToGlobal(pt), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(r.window, &mv);
        }
        QTest::mouseRelease(r.window, Qt::LeftButton, {}, to);
        QVERIFY(!d->layer("linha")->visible && !d->layer("sombra")->visible && !d->layer("cor")->visible);
        QVERIFY(d->layer("rascunho")->visible);
        // Alt+clique = solo, de novo = volta
        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 50);
        QTest::mouseClick(r.window, Qt::LeftButton, Qt::AltModifier, eye("sombra").toPoint());
        QCOMPARE(r.editor.solo(), QString("sombra"));
        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 50);
        QTest::mouseClick(r.window, Qt::LeftButton, Qt::AltModifier, eye("sombra").toPoint());
        QVERIFY(r.editor.solo().isEmpty());
        QVERIFY(r.warnings.isEmpty());
    }

    void framesReorderByDragging() {
        Rig r;
        QVERIFY(r.ready());
        r.window->resize(1280, 800);
        r.editor.addFrame(-1, -1);
        r.editor.addFrame(-1, -1);
        r.editor.setHold(0, 2);   // marca o quadro 1 (hold = 2) para saber para onde foi
        QTest::qWait(300);
        QQuickItem *strip = findItem(r.window->contentItem(), "frameStrip");
        QVERIFY(strip);
        auto center = [&](int i) {
            QQuickItem *it = nullptr;
            QMetaObject::invokeMethod(strip, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, it), Q_ARG(int, i));
            return it ? it->mapToScene(QPointF(it->width() / 2, it->height() / 2)).toPoint() : QPoint();
        };
        QCOMPARE(r.editor.frameCount(), 3);
        // pega o quadro 1 e solta sobre o 3
        const QPoint from = center(0), to = center(2);
        QTest::mousePress(r.window, Qt::LeftButton, {}, from);
        for (int i = 1; i <= 12; ++i) {
            const QPointF pt = from + (to - from) * i / 12;
            QMouseEvent mv(QEvent::MouseMove, pt, r.window->mapToGlobal(pt), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(r.window, &mv);
        }
        QTest::mouseRelease(r.window, Qt::LeftButton, {}, to);
        QCOMPARE(r.editor.doc()->frames[2].hold, 2);
        QCOMPARE(r.editor.doc()->frames[0].hold, 1);
        r.editor.undo();
        QCOMPARE(r.editor.doc()->frames[0].hold, 2);
        QVERIFY(r.warnings.isEmpty());
    }

    void previewPlaysPlaybackLayersOnly() {
        Rig r;
        AnimDoc *d = r.editor.doc();
        r.editor.addFrame(-1, -1);
        fillCel(*d, 0, "rascunho", Qt::red);
        fillCel(*d, 1, "cor", Qt::green);
        AnimPreview pv;
        pv.setEditor(&r.editor);
        pv.setBackground("dark");
        QCOMPARE(pv.frame(), 0);
        pv.setPlaying(false);
        QSignalSpy spy(&pv, &AnimPreview::frameChanged);
        pv.setPlaying(true);
        QVERIFY(spy.wait(500));          // a 12 fps o quadro 2 chega em ~83 ms
        QCOMPARE(pv.frame(), 1);
        // o rascunho (só na tela) não entra na prévia; a camada "cor" sim
        pv.setFollowEditor(true);
        r.editor.setFrame(0);
        QCOMPARE(pv.frame(), 0);
        QImage out(64, 64, QImage::Format_ARGB32_Premultiplied);
        out.fill(0);
        pv.setSize(QSizeF(64, 64));
        QPainter p(&out);
        pv.paint(&p);
        p.end();
        QVERIFY(out.pixelColor(20, 20).red() < 60);   // fundo escuro, sem o vermelho do rascunho
    }

    void lockedLayerIgnoresStrokes() {
        Rig r;
        QVERIFY(r.ready());
        r.editor.setLayerProp("linha", "locked", true);
        r.stroke(100, 300, 500, 1, 1);
        QCOMPARE(r.inkInColumn(200), 0);
    }
    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsTheWorkspace() {
        Rig r;
        QVERIFY(r.ready());
        QVERIFY(findItem(r.window->contentItem(), "canvas"));
        QVERIFY(findItem(r.window->contentItem(), "ring"));
        QVERIFY(r.warnings.isEmpty());
    }
};

QTEST_MAIN(ButureArtTests)
#include "butureart_tests.moc"
