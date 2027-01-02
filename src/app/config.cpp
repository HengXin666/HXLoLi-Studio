#include "app/config.h"

#include "app/app_names.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace hxdl {

namespace {

QString configFile(const QString &name) {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1Char('/') + kAppId +
           QLatin1Char('/') + name;
}

bool writeJson(const QString &path, const QJsonObject &root) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

} // namespace

QString configPath() {
    return configFile(QStringLiteral("config.json"));
}

OverlayConfig loadConfig() {
    OverlayConfig cfg;
    QFile f(configPath());
    if (!f.open(QIODevice::ReadOnly))
        return cfg;
    QJsonParseError err{};
    const QJsonObject root = QJsonDocument::fromJson(f.readAll(), &err).object();
    if (err.error != QJsonParseError::NoError) {
        qWarning("[config] %s: %s, using defaults", qPrintable(configPath()), qPrintable(err.errorString()));
        return cfg;
    }
    cfg.version = root.value(QStringLiteral("version")).toInt(1);
    cfg.overlayLayer = root.value(QStringLiteral("layer")).toString() == QLatin1String("overlay");
    cfg.locked = root.value(QStringLiteral("locked")).toBool(true);
    cfg.keepAspect = root.value(QStringLiteral("keepAspect")).toBool(false);
    cfg.quality = std::clamp(root.value(QStringLiteral("quality")).toInt(cfg.quality), 0, 2);
    cfg.port = quint16(root.value(QStringLiteral("port")).toInt(cfg.port));
    cfg.shown = root.value(QStringLiteral("shown")).toBool(true);
    const QString mode = root.value(QStringLiteral("themeMode")).toString();
    if (mode == QLatin1String("light") || mode == QLatin1String("dark"))
        cfg.themeMode = mode;
    cfg.maxFps = std::clamp(root.value(QStringLiteral("maxFps")).toInt(cfg.maxFps), 1, 120);
    const QJsonObject pin = root.value(QStringLiteral("pinned")).toObject();
    if (!pin.isEmpty()) {
        PinnedPlacement p;
        p.output.connector = pin.value(QStringLiteral("connector")).toString();
        p.output.edidHash = pin.value(QStringLiteral("edidHash")).toString();
        p.output.make = pin.value(QStringLiteral("make")).toString();
        p.output.model = pin.value(QStringLiteral("model")).toString();
        p.output.serial = pin.value(QStringLiteral("serial")).toString();
        p.anchor = parseAnchor(pin.value(QStringLiteral("anchor")).toString()).value_or(Anchor9::Bottom);
        p.marginX = pin.value(QStringLiteral("marginX")).toInt(p.marginX);
        p.marginY = pin.value(QStringLiteral("marginY")).toInt(p.marginY);
        p.width = pin.value(QStringLiteral("width")).toInt(p.width);
        p.height = pin.value(QStringLiteral("height")).toInt(p.height);
        cfg.pinned = p;
    }
    return cfg;
}

bool saveConfig(const OverlayConfig &cfg) {
    QJsonObject root{
        {QStringLiteral("version"), cfg.version},
        {QStringLiteral("layer"), cfg.overlayLayer ? QStringLiteral("overlay") : QStringLiteral("top")},
        {QStringLiteral("locked"), cfg.locked},
        {QStringLiteral("keepAspect"), cfg.keepAspect},
        {QStringLiteral("quality"), cfg.quality},
        {QStringLiteral("port"), cfg.port},
        {QStringLiteral("maxFps"), cfg.maxFps},
        {QStringLiteral("shown"), cfg.shown},
        {QStringLiteral("themeMode"), cfg.themeMode},
    };
    if (cfg.pinned) {
        const auto &p = *cfg.pinned;
        root.insert(QStringLiteral("pinned"), QJsonObject{
                                                  {QStringLiteral("edidHash"), p.output.edidHash},
                                                  {QStringLiteral("connector"), p.output.connector},
                                                  {QStringLiteral("make"), p.output.make},
                                                  {QStringLiteral("model"), p.output.model},
                                                  {QStringLiteral("serial"), p.output.serial},
                                                  {QStringLiteral("anchor"), anchorName(p.anchor)},
                                                  {QStringLiteral("marginX"), p.marginX},
                                                  {QStringLiteral("marginY"), p.marginY},
                                                  {QStringLiteral("width"), p.width},
                                                  {QStringLiteral("height"), p.height},
                                              });
    }
    return writeJson(configPath(), root);
}

UpdatePrefs loadUpdatePrefs() {
    UpdatePrefs p;
    QFile f(configFile(QStringLiteral("update.json")));
    if (!f.open(QIODevice::ReadOnly))
        return p;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    p.autoCheck = root.value(QStringLiteral("autoCheck")).toBool(p.autoCheck);
    p.autoInstall = root.value(QStringLiteral("autoInstall")).toBool(p.autoInstall);
    p.lastCheck = root.value(QStringLiteral("lastCheck")).toInteger(0);
    return p;
}

bool saveUpdatePrefs(const UpdatePrefs &p) {
    return writeJson(configFile(QStringLiteral("update.json")), QJsonObject{
                                                                    {QStringLiteral("autoCheck"), p.autoCheck},
                                                                    {QStringLiteral("autoInstall"), p.autoInstall},
                                                                    {QStringLiteral("lastCheck"), p.lastCheck},
                                                                });
}

double canvasScaleCap(int quality) {
    // 画布越大 libass 越慢 (像素数成正比): ×1.5 约是 ×1 的 2 倍耗时, ×3 约 6 倍
    return quality <= 0 ? 1.0 : quality == 1 ? 1.5 : 3.0;
}

} // namespace hxdl
