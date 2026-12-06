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

#ifndef UPDATECHECK_H
#define UPDATECHECK_H

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QUrl>

class QJsonObject;

/// The "Update" button of Shotcut AI (docs/analisis-y-rutas-2026-12.md, Stage 2): every
/// merge to master publishes a GitHub release with the installer, and installed copies
/// ask GitHub for the latest one. Qt Core only, so that it is unit tested
/// (tests/test_update_check.cpp).
namespace UpdateCheck {

/// The latest release of Shotcut AI, read from the GitHub releases API.
struct Release
{
    QString version;   ///< "26.12.6.25", from the tag "v26.12.6.25"
    QUrl page;         ///< the release page, for the portable zip and other systems
    QUrl installer;    ///< Shotcut-AI-Setup.exe, empty when the release has none
    QByteArray sha256; ///< hex digest of the installer that GitHub publishes, if any
    qint64 installerSize{0};
    QString notes; ///< the release notes (Markdown)
    bool isValid() const { return !version.isEmpty() && page.isValid(); }
};

/// The address the app asks: the GitHub releases API of Foxlith/Shotcut-AI. The
/// environment variable SHOTCUT_AI_UPDATE_URL replaces it (tests).
QUrl releasesUrl();

/// Reads a release object of the GitHub API. Only https addresses on github.com and its
/// download hosts are accepted, so that a tampered answer cannot send people elsewhere.
Release parseRelease(const QJsonObject &json);
Release parseRelease(const QByteArray &json);

/// Whether a download address is one the app may use.
bool isTrustedUrl(const QUrl &url);

/// Whether latest is a newer version than current ("26.12.6.25" > "26.12.6.9").
/// Development builds ("adhoc", empty) never ask to update.
bool isNewer(const QString &current, const QString &latest);

/// Whether this copy came from the installer: it can update itself. A portable copy
/// opens the release page instead. appDir is the folder of shotcut.exe.
bool isInstalledCopy(const QString &appDir);

/// The installer arguments of a silent update that keeps the tasks chosen before and
/// starts Shotcut AI again when it ends (the UPDATE parameter of shotcut-ai.iss).
QStringList installerArguments();

} // namespace UpdateCheck

#endif // UPDATECHECK_H
