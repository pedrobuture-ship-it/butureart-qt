#include <QDir>
#include <QDirIterator>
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
#include <QtTest>

#include "engine/editor.h"
#include "engine/stroke.h"
#include "project/project.h"
#include "engine/animdoc.h"
#include "items/framethumbs.h"
#include "skin.h"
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
    QQmlApplicationEngine engine;
    QStringList warnings;
    QQuickWindow *window = nullptr;
    PaintCanvas *canvas = nullptr;

    Rig() : translator(dir.path() + "/language"), theme(dir.path()), skin(&theme), editor(&project) {
        registerTypes();
        qputenv("BUTUREART_HOME", (dir.path() + "/projetos").toUtf8());
        project.createProject("Teste", 1024, 1024);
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
