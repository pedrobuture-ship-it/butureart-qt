#include "project/exporter.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <algorithm>
#include <cmath>

#include "engine/animdoc.h"
#include "engine/playback.h"
#include "project/project.h"

QStringList exportFormats() { return {"sheet", "godot", "sequence", "gif", "apng", "webp", "mp4", "webm"}; }

ExportInput collectExport(Project &project, const QString &charId, const QStringList &animIds) {
    ExportInput in;
    Character *c = project.character(charId);
    if (!c) return in;
    in.charId = charId;
    in.charName = c->name;
    in.canvas = QSize(c->w, c->h);
    const QStringList ids = animIds.isEmpty() ? c->animations : animIds;
    for (const QString &aid : ids) {
        AnimDoc *d = project.animation(charId, aid);
        if (!d) continue;
        ExportAnim a;
        a.id = aid;
        a.name = d->name;
        a.fps = d->fps;
        a.loop = d->loop;
        for (int i = 0; i < d->frames.size(); ++i) {
            QImage img(d->size(), QImage::Format_ARGB32_Premultiplied);
            composeFrame(*d, i, QRect(), img, {ComposeOpts::Export});
            a.frames << img;
            a.holds << d->frames[i].hold;
            a.pivots << (d->frames[i].hasPivot ? d->frames[i].pivot : c->pivot);
            a.boxes << d->frames[i].boxes;
        }
        in.anims << a;
    }
    return in;
}

namespace {

QRect contentRect(const QImage &img) {
    int x0 = img.width(), y0 = img.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(row[x])) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    }
    return x1 < 0 ? QRect() : QRect(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}

struct Cell {
    QString anim;
    int index = 0;        // posição do quadro na animação
    QImage img;
    QPointF pivot;
    int durationMs = 0;
    int hold = 1;
    QVector<BoxDef> boxes;   // já no sistema da célula (cortado e escalado)
};

struct Prepared {
    QSize cellSize;
    QVector<QVector<Cell>> perAnim;
};

// Aplica corte e escala. O corte é o mesmo para todos os quadros de todas as animações.
Prepared prepare(const ExportInput &in, const ExportOptions &o) {
    Prepared p;
    QRect crop(QPoint(0, 0), in.canvas);
    if (o.trim) {
        QRect u;
        for (const ExportAnim &a : in.anims)
            for (const QImage &f : a.frames) u = u.united(contentRect(f));
        if (u.isValid()) crop = u.adjusted(-1, -1, 1, 1).intersected(QRect(QPoint(0, 0), in.canvas));
    }
    const double s = std::clamp(o.scale, 0.05, 16.0);
    const QSize sz(std::max(1, int(std::lround(crop.width() * s))), std::max(1, int(std::lround(crop.height() * s))));
    p.cellSize = sz;
    for (const ExportAnim &a : in.anims) {
        QVector<Cell> cells;
        for (int i = 0; i < a.frames.size(); ++i) {
            Cell c;
            c.anim = a.name;
            c.index = i;
            c.hold = a.holds.value(i, 1);
            c.durationMs = int(std::lround(c.hold * 1000.0 / std::max(1, a.fps)));
            QImage img = a.frames[i].copy(crop);
            if (s != 1) img = img.scaled(sz, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            c.img = img.convertedTo(QImage::Format_ARGB32_Premultiplied);
            c.pivot = (a.pivots.value(i) - crop.topLeft()) * s;
            for (BoxDef b : a.boxes.value(i)) {
                b.x = (b.x - crop.x()) * s;
                b.y = (b.y - crop.y()) * s;
                b.w *= s;
                b.h *= s;
                c.boxes << b;
            }
            cells << c;
        }
        p.perAnim << cells;
    }
    return p;
}

QString safe(const QString &s) { return Project::slugify(s).isEmpty() ? "anim" : Project::slugify(s); }

bool writeText(const QString &path, const QByteArray &data, QString &err) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) { err = QObject::tr("Não foi possível gravar %1").arg(path); return false; }
    f.write(data);
    return true;
}

// Quadros de uma animação, um por "tick" (respeita duração e repetição): para sequência e vídeo.
QVector<int> ticks(const ExportAnim &a) {
    QVector<Frame> fr(a.frames.size());
    for (int i = 0; i < fr.size(); ++i) fr[i].hold = a.holds.value(i, 1);
    QVector<int> seq = playbackSequence(fr, a.loop);
    if (seq.isEmpty()) for (int i = 0; i < a.frames.size(); ++i) seq << i;
    return seq;
}

struct Sheet {
    QImage image;
    struct Entry { int anim, cell; QRect rect; };
    QVector<Entry> entries;   // na ordem das animações e quadros
};

Sheet packSheet(const Prepared &p, const ExportOptions &o) {
    Sheet s;
    const int pad = std::max(0, o.padding);
    const int cw = p.cellSize.width() + pad * 2, ch = p.cellSize.height() + pad * 2;
    int row = 0, maxCols = 0;
    struct Placed { int anim, cell, col, row; };
    QVector<Placed> placed;
    for (int a = 0; a < p.perAnim.size(); ++a) {
        int col = 0;
        QVector<int> order;   // quais quadros viram células (repete se expandHolds)
        for (int i = 0; i < p.perAnim[a].size(); ++i)
            for (int k = 0; k < (o.expandHolds ? p.perAnim[a][i].hold : 1); ++k) order << i;
        for (int i : order) {
            if (o.columns > 0 && col >= o.columns) { col = 0; ++row; }
            placed.push_back({a, i, col, row});
            ++col;
            maxCols = std::max(maxCols, col);
        }
        ++row;
    }
    s.image = QImage(std::max(1, maxCols) * cw, std::max(1, row) * ch, QImage::Format_ARGB32_Premultiplied);
    s.image.fill(Qt::transparent);
    QPainter pt(&s.image);
    for (const Placed &pl : placed) {
        const QRect r(pl.col * cw + pad, pl.row * ch + pad, p.cellSize.width(), p.cellSize.height());
        pt.drawImage(r.topLeft(), p.perAnim[pl.anim][pl.cell].img);
        s.entries.push_back({pl.anim, pl.cell, r});
    }
    return s;
}

QString godotPath(const QString &outDir, const QString &file, const QString &override_) {
    if (!override_.isEmpty()) return override_ + (override_.endsWith('/') ? "" : "/") + file;
    // procura o project.godot subindo as pastas
    QDir d(outDir);
    QString rel;
    for (int i = 0; i < 12; ++i) {
        if (d.exists("project.godot")) return "res://" + (rel.isEmpty() ? "" : rel + "/") + file;
        rel = rel.isEmpty() ? d.dirName() : d.dirName() + "/" + rel;
        if (!d.cdUp()) break;
    }
    return "res://" + file;
}

ExportResult exportSheet(const ExportInput &in, const ExportOptions &o, bool godot) {
    ExportResult r;
    const Prepared p = prepare(in, o);
    if (p.perAnim.isEmpty()) { r.error = QObject::tr("Nada para exportar."); return r; }
    const Sheet sh = packSheet(p, o);
    const QString base = o.baseName.isEmpty() ? safe(in.charName) : o.baseName;
    QDir().mkpath(o.outDir);
    const QString pngPath = o.outDir + "/" + base + ".png";
    if (!sh.image.save(pngPath)) { r.error = QObject::tr("Não foi possível gravar %1").arg(pngPath); return r; }
    r.files << pngPath;

    if (!godot) {
        QJsonArray frames, anims, tags;
        for (int i = 0; i < sh.entries.size(); ++i) {
            const auto &e = sh.entries[i];
            const Cell &c = p.perAnim[e.anim][e.cell];
            const QRect fr = e.rect;
            QJsonObject fo{
                {"filename", QString("%1 %2").arg(c.anim).arg(e.cell + 1)},
                {"frame", QJsonObject{{"x", fr.x()}, {"y", fr.y()}, {"w", fr.width()}, {"h", fr.height()}}},
                {"rotated", false}, {"trimmed", false},
                {"spriteSourceSize", QJsonObject{{"x", 0}, {"y", 0}, {"w", fr.width()}, {"h", fr.height()}}},
                {"sourceSize", QJsonObject{{"w", fr.width()}, {"h", fr.height()}}},
                {"duration", o.expandHolds ? int(std::lround(1000.0 / std::max(1, in.anims[e.anim].fps))) : c.durationMs},
                {"pivot", QJsonObject{{"x", std::round(c.pivot.x() * 100) / 100}, {"y", std::round(c.pivot.y() * 100) / 100}}},
                {"animation", c.anim}};
            if (!c.boxes.isEmpty()) {
                QJsonArray bs;
                for (const BoxDef &b : c.boxes) {
                    QJsonObject o = b.toJson();
                    for (const char *k : {"x", "y", "w", "h"}) if (o.contains(k)) o[k] = std::round(o[k].toDouble() * 100) / 100;
                    bs << o;
                }
                fo["boxes"] = bs;
            }
            frames << fo;
        }
        // faixas por animação (frameTags do Aseprite) e a lista de quadros de cada uma
        int idx = 0;
        for (int a = 0; a < p.perAnim.size(); ++a) {
            int n = 0;
            for (const auto &e : sh.entries) if (e.anim == a) ++n;
            const QString dir = in.anims[a].loop == "pingpong" ? "pingpong" : "forward";
            tags << QJsonObject{{"name", in.anims[a].name}, {"from", idx}, {"to", idx + n - 1}, {"direction", dir}};
            anims << QJsonObject{{"id", in.anims[a].id}, {"name", in.anims[a].name}, {"fps", in.anims[a].fps},
                                 {"loop", in.anims[a].loop}, {"from", idx}, {"to", idx + n - 1}};
            idx += n;
        }
        const QJsonObject meta{{"app", "ButureArt"}, {"version", "1.0"}, {"image", base + ".png"}, {"format", "RGBA8888"},
                               {"size", QJsonObject{{"w", sh.image.width()}, {"h", sh.image.height()}}}, {"scale", QString::number(o.scale)},
                               {"frameTags", tags}, {"animations", anims}};
        const QByteArray js = QJsonDocument(QJsonObject{{"frames", frames}, {"meta", meta}}).toJson(QJsonDocument::Indented);
        if (!writeText(o.outDir + "/" + base + ".json", js, r.error)) return r;
        r.files << o.outDir + "/" + base + ".json";
        r.ok = true;
        return r;
    }

    // Godot 4: SpriteFrames com AtlasTexture por quadro
    QString tres;
    const int subCount = sh.entries.size();
    tres += QString("[gd_resource type=\"SpriteFrames\" load_steps=%1 format=3]\n\n").arg(subCount + 2);
    tres += QString("[ext_resource type=\"Texture2D\" path=\"%1\" id=\"1\"]\n\n").arg(godotPath(o.outDir, base + ".png", o.godotRes));
    for (int i = 0; i < subCount; ++i)
        tres += QString("[sub_resource type=\"AtlasTexture\" id=\"AtlasTexture_%1\"]\natlas = ExtResource(\"1\")\nregion = Rect2(%2, %3, %4, %5)\n\n")
                    .arg(i).arg(sh.entries[i].rect.x()).arg(sh.entries[i].rect.y()).arg(sh.entries[i].rect.width()).arg(sh.entries[i].rect.height());
    QStringList animBlocks;
    for (int a = 0; a < p.perAnim.size(); ++a) {
        QVector<int> ids;   // índices das entradas desta animação
        for (int i = 0; i < sh.entries.size(); ++i) if (sh.entries[i].anim == a) ids << i;
        if (in.anims[a].loop == "pingpong" && ids.size() > 2) for (int i = ids.size() - 2; i >= 1; --i) ids << ids[i];
        QStringList fr;
        for (int id : ids) {
            const Cell &c = p.perAnim[a][sh.entries[id].cell];
            fr << QString("{\n\"duration\": %1,\n\"texture\": SubResource(\"AtlasTexture_%2\")\n}").arg(o.expandHolds ? 1 : c.hold).arg(id);
        }
        animBlocks << QString("{\n\"frames\": [%1],\n\"loop\": %2,\n\"name\": &\"%3\",\n\"speed\": %4\n}")
                          .arg(fr.join(", ")).arg(in.anims[a].loop == "once" ? "false" : "true").arg(safe(in.anims[a].name)).arg(double(in.anims[a].fps), 0, 'f', 1);
    }
    tres += QString("[resource]\nanimations = [%1]\n").arg(animBlocks.join(", "));
    if (!writeText(o.outDir + "/" + base + ".tres", tres.toUtf8(), r.error)) return r;
    r.files << o.outDir + "/" + base + ".tres";
    r.ok = true;
    return r;
}

ExportResult exportSequence(const ExportInput &in, const ExportOptions &o) {
    ExportResult r;
    const Prepared p = prepare(in, o);
    const QString base = o.baseName.isEmpty() ? safe(in.charName) : o.baseName;
    QDir().mkpath(o.outDir);
    for (int a = 0; a < p.perAnim.size(); ++a) {
        int n = 1;
        const QVector<Cell> &cells = p.perAnim[a];
        for (int i = 0; i < cells.size(); ++i)
            for (int k = 0; k < (o.expandHolds ? cells[i].hold : 1); ++k) {
                const QString f = QString("%1/%2_%3_%4.png").arg(o.outDir, base, safe(in.anims[a].name)).arg(n++, 4, 10, QChar('0'));
                if (!cells[i].img.save(f)) { r.error = QObject::tr("Não foi possível gravar %1").arg(f); return r; }
                r.files << f;
            }
    }
    r.ok = true;
    return r;
}

ExportResult exportVideo(const ExportInput &in, const ExportOptions &o) {
    ExportResult r;
    const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
    if (ffmpeg.isEmpty()) { r.error = QObject::tr("O ffmpeg não está instalado."); return r; }
    const Prepared p = prepare(in, o);
    const QString base = o.baseName.isEmpty() ? safe(in.charName) : o.baseName;
    QDir().mkpath(o.outDir);
    const bool opaque = o.format == "mp4" || o.format == "webm";
    for (int a = 0; a < p.perAnim.size(); ++a) {
        QTemporaryDir tmp;
        if (!tmp.isValid()) { r.error = QObject::tr("Sem pasta temporária."); return r; }
        const QVector<int> seq = ticks(in.anims[a]);
        // vídeo precisa de dimensões pares e fundo
        QSize sz = p.cellSize;
        if (opaque) sz = QSize(sz.width() + sz.width() % 2, sz.height() + sz.height() % 2);
        const QColor bg = o.background.isValid() ? o.background : (opaque ? QColor(Qt::black) : QColor());
        for (int i = 0; i < seq.size(); ++i) {
            QImage out(sz, QImage::Format_ARGB32_Premultiplied);
            out.fill(bg.isValid() ? bg : QColor(Qt::transparent));
            QPainter pt(&out);
            pt.drawImage(0, 0, p.perAnim[a][std::clamp(seq[i], 0, int(p.perAnim[a].size()) - 1)].img);
            pt.end();
            out.save(QString("%1/f%2.png").arg(tmp.path()).arg(i, 5, 10, QChar('0')));
        }
        const QString ext = o.format == "apng" ? "png" : o.format;
        const QString outFile = QString("%1/%2_%3.%4").arg(o.outDir, base, safe(in.anims[a].name), o.format == "apng" ? "apng" : ext);
        QStringList args{"-y", "-loglevel", "error", "-framerate", QString::number(std::max(1, in.anims[a].fps)), "-i", tmp.path() + "/f%05d.png"};
        const bool loops = in.anims[a].loop != "once";
        if (o.format == "gif")
            args << "-vf" << "split[a][b];[a]palettegen=reserve_transparent=1[p];[b][p]paletteuse=alpha_threshold=128" << "-loop" << (loops ? "0" : "-1");
        else if (o.format == "apng") args << "-plays" << (loops ? "0" : "1") << "-f" << "apng";
        else if (o.format == "webp") args << "-lossless" << "1" << "-loop" << (loops ? "0" : "1");
        else if (o.format == "mp4") args << "-c:v" << "libx264" << "-pix_fmt" << "yuv420p" << "-crf" << "16";
        else if (o.format == "webm") args << "-c:v" << "libvpx-vp9" << "-pix_fmt" << "yuv420p" << "-crf" << "28" << "-b:v" << "0";
        args << outFile;
        QProcess pr;
        pr.start(ffmpeg, args);
        if (!pr.waitForFinished(120000) || pr.exitCode() != 0) {
            r.error = QObject::tr("O ffmpeg falhou: %1").arg(QString::fromUtf8(pr.readAllStandardError()).trimmed());
            return r;
        }
        r.files << outFile;
    }
    r.ok = true;
    return r;
}

} // namespace

ExportResult runExport(const ExportInput &in, const ExportOptions &o) {
    ExportResult r;
    if (in.anims.isEmpty()) { r.error = QObject::tr("Esse personagem não tem animações para exportar."); return r; }
    if (o.outDir.isEmpty()) { r.error = QObject::tr("Escolha a pasta de saída."); return r; }
    if (!exportFormats().contains(o.format)) { r.error = QObject::tr("Formato desconhecido: %1").arg(o.format); return r; }
    if (o.format == "sheet") return exportSheet(in, o, false);
    if (o.format == "godot") return exportSheet(in, o, true);
    if (o.format == "sequence") return exportSequence(in, o);
    return exportVideo(in, o);
}
