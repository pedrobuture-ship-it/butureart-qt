#include "project/project.h"

#include <QClipboard>
#include <QDateTime>
#include <QGuiApplication>
#include <QMimeData>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QPainter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QThreadPool>
#include <QtConcurrent>

namespace {

QJsonObject readJson(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

bool writeAtomic(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    f.setDirectWriteFallback(false);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(data);
    return f.commit();
}

QByteArray pretty(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Indented); }

bool isBlank(const QImage &img) {
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(row[x])) return false;
    }
    return true;
}

bool writePng(const QString &path, const QImage &img) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    f.setDirectWriteFallback(false);
    if (!f.open(QIODevice::WriteOnly)) return false;
    img.convertedTo(QImage::Format_ARGB32).save(&f, "PNG");
    return f.commit();
}

// O que o fio de trabalho grava de um quadro (cópias baratas: QImage é compartilhado até alguém escrever).
struct FrameJob {
    QString name;
    QImage composed;
    QHash<QString, QImage> cels;
    QByteArray strokes;
};
struct AnimJob {
    QString dir;
    QByteArray json;
    bool all = false;
    int frameCount = 0;
    QVector<int> indexes;
    QVector<FrameJob> frames;
    QStringList layerIds;
};

QString runJob(const AnimJob &j) {
    if (!writeAtomic(j.dir + "/animacao.json", j.json)) return "não foi possível gravar " + j.dir + "/animacao.json";
    for (const FrameJob &f : j.frames) {
        if (!writePng(j.dir + "/" + f.name + ".png", f.composed)) return "falha ao gravar " + f.name + ".png";
        for (const QString &id : j.layerIds) {
            const QString p = j.dir + "/camadas/" + f.name + "/" + id + ".png";
            const QImage img = f.cels.value(id);
            if (img.isNull() || isBlank(img)) QFile::remove(p);
            else if (!writePng(p, img)) return "falha ao gravar " + p;
        }
        if (!writeAtomic(j.dir + "/tracos/" + f.name + ".json", f.strokes)) return "falha ao gravar traços";
    }
    if (j.all) {   // quadros removidos: apaga os arquivos que sobraram além do último
        for (int i = j.frameCount;; ++i) {
            const QString n = Project::frameName(i);
            if (!QFile::exists(j.dir + "/" + n + ".png") && !QDir(j.dir + "/camadas/" + n).exists()) break;
            QFile::remove(j.dir + "/" + n + ".png");
            QDir(j.dir + "/camadas/" + n).removeRecursively();
            QFile::remove(j.dir + "/tracos/" + n + ".json");
        }
    }
    return {};
}

} // namespace

Project::Project(QObject *parent) : QObject(parent) {
    m_timer.setSingleShot(true);
    m_timer.setInterval(600);
    connect(&m_timer, &QTimer::timeout, this, &Project::doSave);
}

Project::~Project() { closeProject(); }

QString Project::projectsDir() const {
    const QByteArray env = qgetenv("BUTUREART_HOME");
    return env.isEmpty() ? QDir::homePath() + "/ButureArt" : QString::fromLocal8Bit(env);
}

QString Project::slugify(const QString &s) {
    QString n = s.normalized(QString::NormalizationForm_D).toLower();
    QString out;
    for (const QChar c : n) {
        if (c.category() == QChar::Mark_NonSpacing) continue;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
        else if (!out.isEmpty() && !out.endsWith('-')) out += '-';
    }
    while (out.endsWith('-')) out.chop(1);
    return out.isEmpty() ? "sem-nome" : out;
}

QString Project::uniqueSlug(const QString &name, const QStringList &taken) {
    const QString base = slugify(name);
    if (!taken.contains(base)) return base;
    for (int i = 2;; ++i)
        if (!taken.contains(QString("%1-%2").arg(base, QString::number(i)))) return QString("%1-%2").arg(base).arg(i);
}

void Project::setStatus(const QString &s, const QString &err) {
    m_status = s;
    m_error = err;
    emit saveChanged();
}

QString Project::animDir(const QString &c, const QString &a) const { return m_path + "/personagens/" + c + "/" + a; }

// ───────── abrir / criar / fechar ─────────

bool Project::openProject(const QString &path) {
    closeProject();
    const QString p = QDir(path).absolutePath();
    if (!QFile::exists(p + "/project.json")) return false;
    m_path = p;
    m_json = readJson(p + "/project.json");
    m_refImages.clear();
    load();
    pushRecent();
    setStatus("idle");
    emit changed();
    return true;
}

void Project::load() {
    m_chars.clear();
    m_charOrder.clear();
    for (const QJsonValue &v : m_json.value("characters").toArray()) {
        const QString id = v.toString();
        const QJsonObject o = readJson(m_path + "/personagens/" + id + "/personagem.json");
        Character c;
        c.id = id;
        c.name = o.value("name").toString(id);
        c.w = o.value("canvas").toObject().value("w").toInt(m_json.value("canvas").toObject().value("w").toInt(1024));
        c.h = o.value("canvas").toObject().value("h").toInt(m_json.value("canvas").toObject().value("h").toInt(1024));
        c.pivot = QPointF(o.value("pivot").toObject().value("x").toDouble(c.w / 2.0), o.value("pivot").toObject().value("y").toDouble(c.h * 0.9));
        for (const QJsonValue &l : o.value("layers").toArray()) c.layers.push_back(LayerDef::fromJson(l.toObject()));
        for (const QJsonValue &g : o.value("groups").toArray()) c.groups.push_back(GroupDef::fromJson(g.toObject()));
        for (const QJsonValue &v : o.value("views").toArray()) c.views.push_back(ViewDef::fromJson(v.toObject()));
        if (c.layers.isEmpty()) c.layers = defaultLayers();
        for (const QJsonValue &a : o.value("animations").toArray()) {
            c.animations << a.toString();
            c.animNames[a.toString()] = readJson(animDir(id, a.toString()) + "/animacao.json").value("name").toString(a.toString());
        }
        c.rig = o.value("rig");
        m_chars[id] = c;
        m_charOrder << id;
    }
}

bool Project::createProject(const QString &name, int w, int h) {
    closeProject();
    QDir().mkpath(projectsDir());
    QStringList taken;
    for (const QString &d : QDir(projectsDir()).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) taken << QString(d).remove(".butureart");
    const QString slug = uniqueSlug(name, taken);
    m_path = projectsDir() + "/" + slug + ".butureart";
    QDir().mkpath(m_path);
    m_json = QJsonObject{{"app", "butureart"}, {"version", 1}, {"name", name}, {"createdAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
                         {"fps", 12}, {"canvas", QJsonObject{{"w", w}, {"h", h}}}, {"characters", QJsonArray()},
                         {"maps", QJsonArray()}, {"tilesets", QJsonArray()}, {"references", QJsonArray()}};
    writeProjectJson();
    QFile::copy(":/FORMATO.md", m_path + "/FORMATO.md");
    load();
    pushRecent();
    setStatus("idle");
    emit changed();
    return true;
}

void Project::closeProject() {
    if (m_path.isEmpty()) return;
    emit closing();
    m_timer.stop();
    doSave();
    QThreadPool::globalInstance()->waitForDone();
    for (auto &c : m_chars) qDeleteAll(c.docs);
    m_chars.clear();
    m_charOrder.clear();
    m_refImages.clear();
    m_dirtyDocs.clear();
    m_structDocs.clear();
    m_dirtyChars.clear();
    m_path.clear();
    m_json = {};
    emit changed();
}

void Project::pushRecent() {
    QSettings s;
    QStringList r = s.value("recent").toStringList();
    r.removeAll(m_path);
    r.prepend(m_path);
    while (r.size() > 12) r.removeLast();
    s.setValue("recent", r);
    emit recentChanged();
}

QVariantList Project::listProjects() const {
    QVariantList out;
    for (const QFileInfo &d : QDir(projectsDir()).entryInfoList({"*.butureart"}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        if (QFile::exists(d.filePath() + "/project.json"))
            out << QVariantMap{{"path", d.filePath()}, {"name", readJson(d.filePath() + "/project.json").value("name").toString(d.baseName())}};
    return out;
}

QVariantList Project::recent() const {
    QVariantList out;
    for (const QString &p : QSettings().value("recent").toStringList())
        if (QFile::exists(p + "/project.json"))
            out << QVariantMap{{"path", p}, {"name", readJson(p + "/project.json").value("name").toString(QFileInfo(p).baseName())}};
    return out;
}

// ───────── referências ─────────

QVariantList Project::references() const {
    QVariantList l;
    for (const QJsonValue &v : m_json.value("references").toArray()) {
        QVariantMap m = v.toObject().toVariantMap();
        const QImage img = const_cast<Project *>(this)->referenceImage(m["id"].toString());
        m["w"] = img.width();
        m["h"] = img.height();
        l << m;
    }
    return l;
}

QImage Project::referenceImage(const QString &id) {
    if (m_refImages.contains(id)) return m_refImages[id];
    for (const QJsonValue &v : m_json.value("references").toArray()) {
        const QJsonObject o = v.toObject();
        if (o["id"].toString() != id) continue;
        QImage img(m_path + "/referencias/" + o["file"].toString());
        if (!img.isNull()) img = img.convertedTo(QImage::Format_ARGB32_Premultiplied);
        m_refImages[id] = img;
        return img;
    }
    return {};
}

// Copia a imagem para referencias/ (como PNG), centraliza e ajusta ao canvas.
QString Project::importReference(const QString &pathOrUrl, int fitW, int fitH) {
    if (!isOpen()) return {};
    const QString path = pathOrUrl.startsWith("file:") ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
    QImage img(path);
    if (img.isNull()) { emit toast(tr("Não foi possível ler a imagem.")); return {}; }
    return importReferenceImage(img, QFileInfo(path).completeBaseName(), fitW, fitH);
}

QString Project::pasteReference(int fitW, int fitH) {
    if (!isOpen()) return {};
    const QMimeData *md = QGuiApplication::clipboard()->mimeData();
    QImage img;
    if (md && md->hasImage()) img = qvariant_cast<QImage>(md->imageData());
    if (img.isNull() && md && md->hasUrls())
        for (const QUrl &u : md->urls())
            if (u.isLocalFile() && !QImage(u.toLocalFile()).isNull()) return importReference(u.toLocalFile(), fitW, fitH);
    if (img.isNull()) { emit toast(tr("A área de transferência não tem imagem.")); return {}; }
    return importReferenceImage(img, tr("colada"), fitW, fitH);
}

QString Project::importReferenceImage(QImage img, const QString &baseName, int fitW, int fitH) {
    img = img.convertedTo(QImage::Format_ARGB32_Premultiplied);
    QJsonArray refs = m_json.value("references").toArray();
    QStringList taken;
    for (const QJsonValue &v : refs) taken << v.toObject()["id"].toString();
    const QString base = baseName.isEmpty() ? QStringLiteral("referencia") : baseName;
    const QString id = uniqueSlug(base, taken);
    QDir().mkpath(m_path + "/referencias");
    if (!img.save(m_path + "/referencias/" + id + ".png")) { emit toast(tr("Não foi possível gravar a referência.")); return {}; }
    const double scale = std::min({1.0, fitW * 0.9 / img.width(), fitH * 0.9 / img.height()});
    refs.append(QJsonObject{{"id", id}, {"name", base}, {"file", id + ".png"}, {"x", int(std::lround((fitW - img.width() * scale) / 2))},
                            {"y", int(std::lround((fitH - img.height() * scale) / 2))}, {"scale", scale}, {"opacity", 0.5}, {"visible", true}, {"above", false}});
    m_json["references"] = refs;
    m_refImages[id] = img;
    m_selRef = id;
    m_dirtyProject = true;
    setStatus("saving");
    m_timer.start();
    emit referencesChanged();
    return id;
}

// Qual referência (e qual parte dela) está sob o ponto: a selecionada tem prioridade, depois a de cima.
QVariantMap Project::refHit(double x, double y, double tol) const {
    QVariantList l = references();
    struct R { QString id; QRectF r; };
    QList<R> rs;
    for (const QVariant &v : l) {
        const QVariantMap m = v.toMap();
        if (!m.value("visible", true).toBool()) continue;
        const double s = m.value("scale", 1).toDouble();
        rs.append({m["id"].toString(), QRectF(m["x"].toDouble(), m["y"].toDouble(), m.value("w").toDouble() * s, m.value("h").toDouble() * s)});
    }
    std::stable_sort(rs.begin(), rs.end(), [&](const R &a, const R &b) { return (a.id == m_selRef) > (b.id == m_selRef); });
    for (int pass = 0; pass < 2; ++pass)
        for (const R &r : std::as_const(rs)) {
            const QPointF c[4] = {r.r.topLeft(), r.r.topRight(), r.r.bottomRight(), r.r.bottomLeft()};
            if (pass == 0) {
                if (r.id != m_selRef) continue;
                for (int i = 0; i < 4; ++i)
                    if (std::hypot(c[i].x() - x, c[i].y() - y) <= tol * 1.6) return {{"id", r.id}, {"kind", 2 + i}};
            }
            if (r.r.contains(x, y)) return {{"id", r.id}, {"kind", 1}};
        }
    return {};
}

// Escala uniforme arrastando um canto; o canto oposto fica parado.
void Project::scaleReferenceFromCorner(const QString &id, int corner, double x0, double y0, double ox, double oy, double oscale, double x, double y) {
    Q_UNUSED(x0) Q_UNUSED(y0)
    const QImage img = referenceImage(id);
    if (img.isNull() || oscale <= 0) return;
    const QRectF r(ox, oy, img.width() * oscale, img.height() * oscale);
    const QPointF c[4] = {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()};
    const QPointF fix = c[(corner - 2 + 2) % 4], moving = c[corner - 2];
    const QPointF v = moving - fix, q = QPointF(x, y) - fix;
    const double ratio = std::clamp((q.x() * v.x() + q.y() * v.y()) / (v.x() * v.x() + v.y() * v.y()), 0.03, 20.0);
    const QPointF tl = fix + (r.topLeft() - fix) * ratio;
    setReferenceGeometry(id, tl.x(), tl.y(), oscale * ratio);
}

// Posição e escala de uma vez só (um redesenho por movimento do arrasto).
void Project::setReferenceGeometry(const QString &id, double x, double y, double scale) {
    QJsonArray refs = m_json.value("references").toArray();
    for (int i = 0; i < refs.size(); ++i) {
        QJsonObject o = refs[i].toObject();
        if (o["id"].toString() != id) continue;
        o["x"] = int(std::lround(x));
        o["y"] = int(std::lround(y));
        o["scale"] = std::clamp(scale, 0.02, 8.0);
        refs[i] = o;
        m_json["references"] = refs;
        m_dirtyProject = true;
        setStatus("saving");
        m_timer.start();
        emit referencesChanged();
        return;
    }
}

void Project::updateReference(const QString &id, const QString &key, const QVariant &value) {
    QJsonArray refs = m_json.value("references").toArray();
    for (int i = 0; i < refs.size(); ++i) {
        QJsonObject o = refs[i].toObject();
        if (o["id"].toString() != id) continue;
        if (key == "opacity") o[key] = std::clamp(value.toDouble(), 0.0, 1.0);
        else if (key == "scale") o[key] = std::clamp(value.toDouble(), 0.02, 8.0);
        else if (key == "x" || key == "y") o[key] = int(std::lround(value.toDouble()));
        else if (key == "visible" || key == "above") o[key] = value.toBool();
        else if (key == "name") o[key] = value.toString();
        else return;
        refs[i] = o;
        m_json["references"] = refs;
        m_dirtyProject = true;
        setStatus("saving");
        m_timer.start();
        emit referencesChanged();
        return;
    }
}

void Project::deleteReference(const QString &id) {
    QJsonArray refs = m_json.value("references").toArray(), keep;
    QString file;
    for (const QJsonValue &v : refs) {
        if (v.toObject()["id"].toString() == id) file = v.toObject()["file"].toString();
        else keep.append(v);
    }
    if (file.isEmpty()) return;
    m_json["references"] = keep;
    m_refImages.remove(id);
    if (m_selRef == id) m_selRef.clear();
    QFile::remove(m_path + "/referencias/" + file);
    m_dirtyProject = true;
    setStatus("saving");
    m_timer.start();
    emit referencesChanged();
}

QSize Project::canvasSize(const QString &charId) const {
    const auto it = m_chars.constFind(charId);
    return it == m_chars.constEnd() ? QSize() : QSize(it->w, it->h);
}

bool Project::resizeCanvas(const QString &charId, int w, int h, const QString &mode, double ax, double ay) {
    if (!isOpen() || !m_chars.contains(charId)) return false;
    if (w < 16 || h < 16 || w > 8192 || h > 8192) { emit toast(tr("O tamanho precisa ficar entre 16 e 8192 px.")); return false; }
    Character &c = m_chars[charId];
    if (w == c.w && h == c.h) return true;
    emit aboutToSave();   // aplica o que estiver flutuando e grava o que falta antes da cópia de segurança
    doSave();
    backup();
    const QStringList anims = c.animations;
    QTransform t;
    bool first = true;
    for (const QString &aid : anims) {
        AnimDoc *d = animation(charId, aid);
        if (!d) continue;
        const QTransform ti = d->resizeCanvas(w, h, mode, std::clamp(ax, 0.0, 1.0), std::clamp(ay, 0.0, 1.0));
        if (first) { t = ti; first = false; }
        m_structDocs.insert(d);
        touch(d);
    }
    c.pivot = t.map(c.pivot);
    c.w = w;
    c.h = h;
    m_dirtyChars.insert(charId);
    m_timer.start();
    setStatus("saving");
    emit changed();
    return true;
}

// ───────── árvore ─────────

QVariantList Project::tree() const {
    QVariantList out;
    for (const QString &cid : m_charOrder) {
        const Character &c = m_chars[cid];
        QVariantList anims;
        for (const QString &a : c.animations) anims << QVariantMap{{"id", a}, {"name", c.animNames.value(a, a)}};
        out << QVariantMap{{"id", cid}, {"name", c.name}, {"animations", anims}};
    }
    return out;
}

QString Project::charName(const QString &id) const { return m_chars.contains(id) ? m_chars[id].name : id; }
QString Project::animName(const QString &c, const QString &a) const { return m_chars.contains(c) ? m_chars[c].animNames.value(a, a) : a; }

// ───────── animações ─────────

AnimDoc *Project::animation(const QString &charId, const QString &animId) {
    if (!m_chars.contains(charId)) return nullptr;
    Character &c = m_chars[charId];
    if (AnimDoc *d = c.docs.value(animId)) return d;
    if (!c.animations.contains(animId)) return nullptr;
    return loadAnim(c, animId);
}

AnimDoc *Project::loadAnim(Character &c, const QString &animId) {
    const QString dir = animDir(c.id, animId);
    const QJsonObject o = readJson(dir + "/animacao.json");
    auto *doc = new AnimDoc(c.w, c.h);
    doc->layers = c.layers;
    doc->groups = c.groups;
    doc->views = c.views;
    doc->frames.clear();
    doc->name = o.value("name").toString(animId);
    doc->fps = std::clamp(o.value("fps").toInt(12), 1, 60);
    doc->loop = o.value("loop").toString("loop");
    for (const QJsonValue &t : o.value("tags").toArray()) doc->tags << t.toString();
    const QJsonArray frames = o.value("frames").toArray();
    for (int i = 0; i < frames.size(); ++i) {
        const QJsonObject fo = frames[i].toObject();
        Frame f;
        f.uid = doc->newUid();
        f.hold = std::max(1, fo.value("hold").toInt(1));
        if (fo.value("pivot").isObject()) {
            f.hasPivot = true;
            f.pivot = QPointF(fo.value("pivot").toObject().value("x").toDouble(), fo.value("pivot").toObject().value("y").toDouble());
        }
        for (const QJsonValue &h : fo.value("hidden").toArray()) f.hidden.insert(h.toString());
        f.noOnion = fo.value("noOnion").toBool();
        for (const QJsonValue &b : fo.value("boxes").toArray()) f.boxes.push_back(BoxDef::fromJson(b.toObject()));
        const QString n = frameName(i);
        for (const LayerDef &l : c.layers) {
            QImage img(dir + "/camadas/" + n + "/" + l.id + ".png");
            if (img.isNull()) continue;
            if (img.size() != doc->size()) {
                QImage fixed(doc->size(), QImage::Format_ARGB32_Premultiplied);
                fixed.fill(Qt::transparent);
                QPainter p(&fixed);
                p.drawImage(0, 0, img);
                img = fixed;
            }
            f.cels[l.id] = img.convertedTo(QImage::Format_ARGB32_Premultiplied);
        }
        for (const QJsonValue &s : readJson(dir + "/tracos/" + n + ".json").value("strokes").toArray()) f.strokes.push_back(StrokeRec::fromJson(s.toObject()));
        doc->frames.push_back(std::move(f));
    }
    if (doc->frames.isEmpty()) doc->addFrame();
    doc->clearDirty();
    doc->history.clear();
    c.docs[animId] = doc;
    connect(doc, &AnimDoc::painted, this, [this, doc] { touch(doc); });
    connect(doc, &AnimDoc::edited, this, [this, doc] { touch(doc); });
    connect(doc, &AnimDoc::structureChanged, this, [this, doc] { m_structDocs.insert(doc); touch(doc); });
    connect(doc, &AnimDoc::layersChanged, this, [this, doc] { syncLayers(doc); });
    return doc;
}

QString Project::docChar(const AnimDoc *d) const {
    for (const Character &c : m_chars)
        for (const AnimDoc *x : c.docs)
            if (x == d) return c.id;
    return {};
}

QString Project::docAnim(const AnimDoc *d) const {
    for (const Character &c : m_chars)
        for (auto it = c.docs.begin(); it != c.docs.end(); ++it)
            if (it.value() == d) return it.key();
    return {};
}

void Project::syncLayers(AnimDoc *from) {
    const QString cid = docChar(from);
    if (cid.isEmpty()) return;
    Character &c = m_chars[cid];
    c.layers = from->layers;
    c.groups = from->groups;
    c.views = from->views;
    for (AnimDoc *d : c.docs)
        if (d != from) {
            d->layers = c.layers;
            d->groups = c.groups;
            d->views = c.views;
            d->notifyStructure();
        }
    m_dirtyChars.insert(cid);
    touch(from);
}

void Project::touch(AnimDoc *doc) {
    if (doc) m_dirtyDocs.insert(doc);
    setStatus("saving");
    m_timer.start();
}

QString Project::addCharacter(const QString &name) {
    if (!isOpen()) return {};
    const QString id = uniqueSlug(name, m_charOrder);
    Character c;
    c.id = id;
    c.name = name;
    c.w = m_json.value("canvas").toObject().value("w").toInt(1024);
    c.h = m_json.value("canvas").toObject().value("h").toInt(1024);
    c.pivot = QPointF(c.w / 2.0, c.h * 0.9);
    c.layers = defaultLayers();
    m_chars[id] = c;
    m_charOrder << id;
    QJsonArray arr;
    for (const QString &s : m_charOrder) arr << s;
    m_json["characters"] = arr;
    m_dirtyProject = true;
    m_dirtyChars.insert(id);
    addAnimation(id, "Idle");
    emit changed();
    return id;
}

QString Project::addAnimation(const QString &charId, const QString &name) {
    if (!m_chars.contains(charId)) return {};
    Character &c = m_chars[charId];
    const QString id = uniqueSlug(name, c.animations);
    c.animations << id;
    c.animNames[id] = name;
    m_dirtyChars.insert(charId);
    // cria o documento vazio e já agenda a gravação (cria a pasta e o animacao.json)
    AnimDoc *doc = new AnimDoc(c.w, c.h);
    doc->layers = c.layers;
    doc->groups = c.groups;
    doc->views = c.views;
    doc->name = name;
    doc->fps = m_json.value("fps").toInt(12);
    c.docs[id] = doc;
    connect(doc, &AnimDoc::painted, this, [this, doc] { touch(doc); });
    connect(doc, &AnimDoc::edited, this, [this, doc] { touch(doc); });
    connect(doc, &AnimDoc::structureChanged, this, [this, doc] { m_structDocs.insert(doc); touch(doc); });
    connect(doc, &AnimDoc::layersChanged, this, [this, doc] { syncLayers(doc); });
    m_structDocs.insert(doc);
    touch(doc);
    emit changed();
    return id;
}

void Project::renameAnimation(const QString &charId, const QString &animId, const QString &name) {
    if (!m_chars.contains(charId)) return;
    Character &c = m_chars[charId];
    c.animNames[animId] = name;
    if (AnimDoc *d = c.docs.value(animId)) { d->name = name; m_structDocs.insert(d); touch(d); }
    else {   // não carregada: carrega só para regravar o nome
        if (AnimDoc *d2 = animation(charId, animId)) { d2->name = name; m_structDocs.insert(d2); touch(d2); }
    }
    emit changed();
}

void Project::renameCharacter(const QString &charId, const QString &name) {
    if (!m_chars.contains(charId)) return;
    m_chars[charId].name = name;
    m_dirtyChars.insert(charId);
    setStatus("saving");
    m_timer.start();
    emit changed();
}

void Project::deleteAnimation(const QString &charId, const QString &animId) {
    if (!m_chars.contains(charId)) return;
    Character &c = m_chars[charId];
    c.animations.removeAll(animId);
    c.animNames.remove(animId);
    if (AnimDoc *d = c.docs.take(animId)) { m_dirtyDocs.remove(d); m_structDocs.remove(d); d->deleteLater(); }
    QDir(animDir(charId, animId)).removeRecursively();
    m_dirtyChars.insert(charId);
    setStatus("saving");
    m_timer.start();
    emit changed();
}

// ───────── salvar ─────────

void Project::writeProjectJson() { writeAtomic(m_path + "/project.json", pretty(m_json)); }

void Project::writeCharacter(const Character &c) {
    QJsonArray layers, anims, groups, views;
    for (const LayerDef &l : c.layers) layers << l.toJson();
    for (const GroupDef &g : c.groups) groups << g.toJson();
    for (const ViewDef &v : c.views) views << v.toJson();
    for (const QString &a : c.animations) anims << a;
    QJsonObject o{{"version", 1}, {"name", c.name}, {"canvas", QJsonObject{{"w", c.w}, {"h", c.h}}},
                  {"pivot", QJsonObject{{"x", c.pivot.x()}, {"y", c.pivot.y()}}}, {"layers", layers}, {"animations", anims}};
    if (!groups.isEmpty()) o["groups"] = groups;
    if (!views.isEmpty()) o["views"] = views;
    o["rig"] = c.rig.isUndefined() ? QJsonValue(QJsonValue::Null) : c.rig;
    writeAtomic(m_path + "/personagens/" + c.id + "/personagem.json", pretty(o));
}

void Project::saveNow() {
    m_timer.stop();
    doSave();
    QThreadPool::globalInstance()->waitForDone();
}

void Project::doSave() {
    if (!isOpen()) return;
    emit aboutToSave();
    if (m_dirtyProject) { writeProjectJson(); m_dirtyProject = false; }
    for (const QString &id : std::as_const(m_dirtyChars))
        if (m_chars.contains(id)) writeCharacter(m_chars[id]);
    m_dirtyChars.clear();

    QVector<AnimJob> jobs;
    for (AnimDoc *doc : std::as_const(m_dirtyDocs)) {
        const QString cid = docChar(doc), aid = docAnim(doc);
        if (cid.isEmpty()) continue;
        AnimJob j;
        j.dir = animDir(cid, aid);
        j.all = m_structDocs.contains(doc);
        j.frameCount = doc->frames.size();
        QJsonArray fr;
        for (int i = 0; i < doc->frames.size(); ++i) {
            const Frame &f = doc->frames[i];
            QJsonObject fo{{"file", frameName(i)}, {"hold", f.hold}};
            if (!f.hidden.isEmpty()) {
                QStringList hs(f.hidden.begin(), f.hidden.end());
                hs.sort();
                fo["hidden"] = QJsonArray::fromStringList(hs);
            }
            if (f.noOnion) fo["noOnion"] = true;
            if (!f.boxes.isEmpty()) {
                QJsonArray bs;
                for (const BoxDef &b : f.boxes) bs << b.toJson();
                fo["boxes"] = bs;
            }
            fo["pivot"] = f.hasPivot ? QJsonValue(QJsonObject{{"x", f.pivot.x()}, {"y", f.pivot.y()}}) : QJsonValue(QJsonValue::Null);
            fr << fo;
            if (j.all || doc->dirty().contains(f.uid)) {
                FrameJob fj;
                fj.name = frameName(i);
                fj.composed = QImage(doc->size(), QImage::Format_ARGB32_Premultiplied);
                composeFrame(*doc, i, QRect(), fj.composed, {ComposeOpts::Export});
                fj.cels = f.cels;
                QJsonArray ss;
                for (const StrokeRec &s : f.strokes) ss << s.toJson();
                fj.strokes = pretty(QJsonObject{{"version", 1}, {"strokes", ss}});
                j.frames.push_back(std::move(fj));
            }
        }
        for (const LayerDef &l : doc->layers) j.layerIds << l.id;
        QJsonArray tags;
        for (const QString &t : doc->tags) tags << t;
        j.json = pretty(QJsonObject{{"version", 1}, {"name", doc->name}, {"fps", doc->fps}, {"loop", doc->loop}, {"tags", tags}, {"frames", fr}});
        doc->clearDirty();
        jobs << std::move(j);
    }
    m_dirtyDocs.clear();
    m_structDocs.clear();
    if (jobs.isEmpty()) { setStatus(m_error.isEmpty() ? "saved" : "error", m_error); return; }
    setStatus("saving");
    // O fio de trabalho grava (PNG é lento); o resultado volta pelo laço de eventos.
    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher] {
        const QString err = watcher->result();
        if (m_dirtyDocs.isEmpty() || !m_timer.isActive()) setStatus(err.isEmpty() ? "saved" : "error", err);
        else if (!err.isEmpty()) setStatus("error", err);
        watcher->deleteLater();
        if (err.isEmpty() && QDateTime::currentSecsSinceEpoch() - m_lastBackup > 300) backup();
    });
    watcher->setFuture(QtConcurrent::run([jobs] {
        for (const AnimJob &j : jobs) {
            const QString e = runJob(j);
            if (!e.isEmpty()) return e;
        }
        return QString();
    }));
}

void Project::backup() {
    m_lastBackup = QDateTime::currentSecsSinceEpoch();
    const QString root = m_path + "/.butureart/backups";
    const QString dir = root + "/" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    QDir().mkpath(dir);
    QFile::copy(m_path + "/project.json", dir + "/project.json");
    for (const Character &c : m_chars) {
        QDir().mkpath(dir + "/personagens/" + c.id);
        QFile::copy(m_path + "/personagens/" + c.id + "/personagem.json", dir + "/personagens/" + c.id + "/personagem.json");
        for (const QString &a : c.animations) {
            QDir().mkpath(dir + "/personagens/" + c.id + "/" + a);
            QFile::copy(animDir(c.id, a) + "/animacao.json", dir + "/personagens/" + c.id + "/" + a + "/animacao.json");
        }
    }
    QStringList all = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    while (all.size() > 10) QDir(root + "/" + all.takeFirst()).removeRecursively();
}
