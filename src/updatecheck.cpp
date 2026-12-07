/*
 * Copyright (c) 2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "updatecheck.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QVersionNumber>

namespace UpdateCheck {

static const char kInstallerName[] = "Shotcut-AI-Setup.exe";

QUrl releasesUrl()
{
    const auto custom = qEnvironmentVariable("SHOTCUT_AI_UPDATE_URL");
    if (!custom.isEmpty())
        return QUrl(custom);
    return QUrl(QStringLiteral("https://api.github.com/repos/Foxlith/Shotcut-AI/releases/latest"));
}

bool isTrustedUrl(const QUrl &url)
{
    if (!url.isValid())
        return false;
    // The test server of SHOTCUT_AI_UPDATE_URL runs on this computer.
    const auto custom = QUrl(qEnvironmentVariable("SHOTCUT_AI_UPDATE_URL"));
    if (custom.isValid() && !custom.isEmpty() && url.scheme() == custom.scheme()
        && url.host() == custom.host() && url.port() == custom.port())
        return true;
    if (url.scheme() != QLatin1String("https"))
        return false;
    const auto host = url.host().toLower();
    return host == QLatin1String("github.com")
           || host == QLatin1String("objects.githubusercontent.com")
           || host == QLatin1String("release-assets.githubusercontent.com");
}

Release parseRelease(const QJsonObject &json)
{
    Release release;
    if (json.value("draft").toBool() || json.value("prerelease").toBool())
        return release;
    auto tag = json.value("tag_name").toString().trimmed();
    if (tag.startsWith('v') || tag.startsWith('V'))
        tag.remove(0, 1);
    if (QVersionNumber::fromString(tag).isNull())
        return release;
    const QUrl page(json.value("html_url").toString());
    if (!isTrustedUrl(page))
        return release;
    release.version = tag;
    release.page = page;
    release.notes = json.value("body").toString();
    for (const auto value : json.value("assets").toArray()) {
        const auto asset = value.toObject();
        if (asset.value("name").toString() != QLatin1String(kInstallerName))
            continue;
        const QUrl url(asset.value("browser_download_url").toString());
        if (!isTrustedUrl(url))
            continue;
        release.installer = url;
        release.installerSize = asset.value("size").toInteger();
        // GitHub publishes "sha256:<hex>" for every asset.
        const auto digest = asset.value("digest").toString();
        if (digest.startsWith(QLatin1String("sha256:")))
            release.sha256 = digest.mid(7).toLatin1().toLower();
    }
    return release;
}

Release parseRelease(const QByteArray &json)
{
    const auto document = QJsonDocument::fromJson(json);
    return document.isObject() ? parseRelease(document.object()) : Release();
}

bool isNewer(const QString &current, const QString &latest)
{
    const auto now = QVersionNumber::fromString(current);
    const auto next = QVersionNumber::fromString(latest);
    if (now.isNull() || next.isNull())
        return false;
    return QVersionNumber::compare(next, now) > 0;
}

bool isInstalledCopy(const QString &appDir)
{
    // The installer puts its uninstaller in the folder above bin/.
    QDir dir(appDir);
    return QFileInfo::exists(dir.filePath(QStringLiteral("../unins000.exe")));
}

QStringList installerArguments()
{
    return {QStringLiteral("/SILENT"),
            QStringLiteral("/SUPPRESSMSGBOXES"),
            QStringLiteral("/NORESTART"),
            QStringLiteral("/CLOSEAPPLICATIONS"),
            QStringLiteral("/UPDATE=1")};
}

} // namespace UpdateCheck
