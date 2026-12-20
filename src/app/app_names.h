// 应用的名字: 命令与目录名, 显示名, 以及改名前的旧目录名 (只给迁移用)
#pragma once

#include <QString>

namespace hxdl {

inline const QString kAppId = QStringLiteral("hxloli-studio");
inline const QString kDisplayName = QStringLiteral("HXLoLi Studio");
inline const QString kAppIcon = QStringLiteral(":/icons/hxloli-studio.png");
inline const QString kLegacyAppId = QStringLiteral("hx-desk-lyrics");

} // namespace hxdl
