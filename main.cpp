#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSize>
#include <QUrl>

#include <cstdio>

#include "gameengine.h"
#include "scene3ditem.h"
#include "scenepainter.h"

namespace {

QSize parseSize(const QString &text, bool *ok)
{
    static const QRegularExpression re(QStringLiteral("^(\\d{2,5})[xX](\\d{2,5})$"));
    const QRegularExpressionMatch m = re.match(text.trimmed());
    if (!m.hasMatch()) {
        *ok = false;
        return QSize(1600, 900);
    }
    const int w = m.captured(1).toInt();
    const int h = m.captured(2).toInt();
    *ok = (w >= 320 && h >= 240 && w <= 7680 && h <= 4320);
    return QSize(w, h);
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SAHW"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setOrganizationName(QStringLiteral("SAHW"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("SAHW — stay-at-home wife: небольшая 3D-игра о доме, питомцах и секретном ключе ролей."));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption windowedOpt(QStringLiteral("windowed"),
                                   QStringLiteral("Запустить в окне, а не в полноэкранном режиме."));
    QCommandLineOption previewOpt(QStringLiteral("render-preview"),
                                  QStringLiteral("Отрисовать один кадр в PNG-файл и выйти."),
                                  QStringLiteral("file"));
    QCommandLineOption sizeOpt(QStringLiteral("size"),
                               QStringLiteral("Размер окна/кадра WxH (по умолчанию 1600x900)."),
                               QStringLiteral("WxH"), QStringLiteral("1600x900"));
    QCommandLineOption seedOpt(QStringLiteral("seed"),
                               QStringLiteral("Зерно генератора для воспроизводимой игры."),
                               QStringLiteral("N"));
    QCommandLineOption advanceOpt(QStringLiteral("advance"),
                                  QStringLiteral("Сколько секунд симуляции смоделировать перед preview-кадром."),
                                  QStringLiteral("seconds"), QStringLiteral("5.0"));
    QCommandLineOption muteOpt(QStringLiteral("mute"),
                               QStringLiteral("Отключить звук."));

    parser.addOption(windowedOpt);
    parser.addOption(previewOpt);
    parser.addOption(sizeOpt);
    parser.addOption(seedOpt);
    parser.addOption(advanceOpt);
    parser.addOption(muteOpt);
    parser.process(app);

    bool sizeOk = true;
    const QSize requestedSize = parseSize(parser.value(sizeOpt), &sizeOk);
    if (!sizeOk) {
        std::fprintf(stderr, "SAHW: некорректный --size '%s' (ожидается WxH, например 1600x900)\n",
                     qPrintable(parser.value(sizeOpt)));
        return 2;
    }

    bool seedGiven = false;
    quint32 seed = 0;
    if (parser.isSet(seedOpt)) {
        bool ok = false;
        const uint value = parser.value(seedOpt).toUInt(&ok);
        if (!ok) {
            std::fprintf(stderr, "SAHW: некорректный --seed '%s'\n", qPrintable(parser.value(seedOpt)));
            return 2;
        }
        seed = static_cast<quint32>(value);
        seedGiven = true;
    } else {
        seed = static_cast<quint32>(QRandomGenerator::global()->generate());
    }

    if (parser.isSet(previewOpt)) {
        const QString path = parser.value(previewOpt);
        if (path.isEmpty()) {
            std::fprintf(stderr, "SAHW: пустой путь для --render-preview\n");
            return 2;
        }
        bool advOk = false;
        double advance = parser.value(advanceOpt).toDouble(&advOk);
        if (!advOk || advance < 0.0)
            advance = 5.0;

        GameEngine engine(nullptr, false, false);
        engine.newGameWithSeed(seed);
        if (advance > 0.0)
            engine.advance(advance);

        ScenePainter painter;
        painter.setEngine(&engine);

        QImage image(requestedSize, QImage::Format_ARGB32_Premultiplied);
        image.fill(QColor(120, 184, 226));
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.render(&p, requestedSize);
        p.end();

        const QFileInfo fi(path);
        if (!fi.absolutePath().isEmpty())
            QDir().mkpath(fi.absolutePath());
        if (!image.save(path)) {
            std::fprintf(stderr, "SAHW: не удалось сохранить preview в '%s'\n", qPrintable(path));
            return 1;
        }
        std::printf("SAHW: preview %dx%d seed=%u advance=%.2f -> %s\n",
                    requestedSize.width(), requestedSize.height(), seed, advance,
                    qPrintable(fi.absoluteFilePath()));
        return 0;
    }

    qmlRegisterType<Scene3DItem>("SAHW", 1, 0, "Scene3DItem");
    qmlRegisterUncreatableType<GameEngine>("SAHW", 1, 0, "GameEngine",
                                           QStringLiteral("GameEngine создаётся на стороне C++"));

    const bool startWindowed = parser.isSet(windowedOpt);
    const bool audioEnabled = !parser.isSet(muteOpt);

    GameEngine engine(nullptr, true, audioEnabled);
    if (seedGiven)
        engine.newGameWithSeed(seed);

    QQmlApplicationEngine qmlEngine;
    qmlEngine.rootContext()->setContextProperty(QStringLiteral("game"), &engine);
    qmlEngine.rootContext()->setContextProperty(QStringLiteral("startWindowed"), startWindowed);
    qmlEngine.rootContext()->setContextProperty(QStringLiteral("initialWidth"), requestedSize.width());
    qmlEngine.rootContext()->setContextProperty(QStringLiteral("initialHeight"), requestedSize.height());

    qmlEngine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));
    if (qmlEngine.rootObjects().isEmpty()) {
        std::fprintf(stderr, "SAHW: не удалось загрузить QML-интерфейс\n");
        return 1;
    }

    return app.exec();
}
