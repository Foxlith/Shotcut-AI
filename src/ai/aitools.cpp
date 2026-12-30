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

#include "aitools.h"
#include "ai/editplan.h"
#include "ai/framing.h"

#include "Logger.h"
#include "actions.h"
#include "commands/filtercommands.h"
#include "commands/timelinecommands.h"
#include "controllers/filtercontroller.h"
#include "docks/playlistdock.h"
#include "docks/timelinedock.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/attachedfiltersmodel.h"
#include "models/markersmodel.h"
#include "models/metadatamodel.h"
#include "models/multitrackmodel.h"
#include "models/playlistmodel.h"
#include "models/subtitlesmodel.h"
#include "player.h"
#include "proxymanager.h"
#include "qmltypes/qmlfilter.h"
#include "qmltypes/qmlmetadata.h"
#include "settings.h"
#include "shotcut_mlt_properties.h"
#include "util.h"
#include "videowidget.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numeric>
#include <QAction>
#include <QApplication>
#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QDomDocument>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QPainter>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QTextDocumentFragment>
#include <QUndoStack>
#include <QUuid>

namespace {

// ---------------------------------------------------------------------------------------
// Time: the tools take seconds or a timecode and answer in seconds and frames.

double framesPerSecond()
{
    const double fps = MLT.profile().fps();
    return fps > 0.0 ? fps : 25.0;
}

double round3(double value)
{
    return std::round(value * 1000.0) / 1000.0;
}

double secondsOf(int frames)
{
    return round3(frames / framesPerSecond());
}

QString timecodeOf(int frames)
{
    qint64 ms = qRound64(qMax(0, frames) * 1000.0 / framesPerSecond());
    const qint64 hours = ms / 3600000;
    ms %= 3600000;
    const qint64 minutes = ms / 60000;
    ms %= 60000;
    const qint64 seconds = ms / 1000;
    ms %= 1000;
    return QString::asprintf("%02lld:%02lld:%02lld.%03lld", hours, minutes, seconds, ms);
}

QJsonObject timeJson(int frames)
{
    return QJsonObject{{"seconds", secondsOf(frames)},
                       {"frames", frames},
                       {"timecode", timecodeOf(frames)}};
}

const char *kTimeHelp = "seconds (number) or a timecode such as \"00:01:02.500\", \"01:02.5\", "
                        "\"00:01:02:12\" (hours:minutes:seconds:frames) or \"120f\" (frames)";

/// Parses a time argument into frames.
bool parseTime(const QJsonValue &value, int &frames, QString &error, bool allowNegative = false)
{
    double seconds = 0.0;
    if (value.isDouble()) {
        seconds = value.toDouble();
    } else if (value.isString()) {
        auto text = value.toString().trimmed();
        bool ok = false;
        if (text.endsWith(QLatin1Char('f'), Qt::CaseInsensitive)) {
            frames = text.chopped(1).trimmed().toInt(&ok);
            if (ok && (allowNegative || frames >= 0))
                return true;
            error = QStringLiteral("Invalid frame count \"%1\"").arg(value.toString());
            return false;
        }
        const bool negative = text.startsWith(QLatin1Char('-'));
        if (negative)
            text = text.mid(1);
        const auto parts = text.split(QLatin1Char(':'));
        if (parts.size() == 4) {
            // SMPTE-like hours:minutes:seconds:frames
            double total = 0.0;
            for (int i = 0; i < 3; ++i) {
                total = total * 60.0 + parts.at(i).toDouble(&ok);
                if (!ok)
                    break;
            }
            const int extraFrames = parts.at(3).toInt(&ok);
            if (ok) {
                frames = qRound(total * framesPerSecond()) + extraFrames;
                frames = negative ? -frames : frames;
                if (allowNegative || frames >= 0)
                    return true;
            }
        } else if (parts.size() <= 3) {
            double total = 0.0;
            for (const auto &part : parts) {
                total = total * 60.0 + part.toDouble(&ok);
                if (!ok)
                    break;
            }
            if (ok) {
                seconds = negative ? -total : total;
                frames = qRound(seconds * framesPerSecond());
                if (allowNegative || frames >= 0)
                    return true;
            }
        }
        error = QStringLiteral("Invalid time \"%1\": use %2").arg(value.toString(), kTimeHelp);
        return false;
    } else {
        error = QStringLiteral("A time must be %1").arg(kTimeHelp);
        return false;
    }
    if (!std::isfinite(seconds) || (!allowNegative && seconds < 0.0)) {
        error = QStringLiteral("Invalid time %1").arg(seconds);
        return false;
    }
    frames = qRound(seconds * framesPerSecond());
    return true;
}

// ---------------------------------------------------------------------------------------
// Timeline access.

TimelineDock *timeline()
{
    return MAIN.timelineDock();
}

MultitrackModel *multitrack()
{
    return timeline()->model();
}

int trackCount()
{
    return multitrack()->trackList().size();
}

int videoTrackCount()
{
    int count = 0;
    for (const auto &track : multitrack()->trackList())
        if (track.type == VideoTrackType)
            ++count;
    return count;
}

/// The badge of a track as shown in the timeline: V2, V1, A1, A2...
QString trackCode(int trackIndex)
{
    const auto &tracks = multitrack()->trackList();
    const int videos = videoTrackCount();
    if (tracks.at(trackIndex).type == AudioTrackType)
        return QStringLiteral("A%1").arg(trackIndex - videos + 1);
    return QStringLiteral("V%1").arg(videos - trackIndex);
}

QStringList trackCodes()
{
    QStringList codes;
    for (int i = 0; i < trackCount(); ++i)
        codes << trackCode(i);
    return codes;
}

bool resolveTrack(const QJsonValue &value, int &trackIndex, QString &error)
{
    const int count = trackCount();
    if (value.isDouble()) {
        trackIndex = value.toInt(-1);
        if (trackIndex >= 0 && trackIndex < count && value.toDouble() == trackIndex)
            return true;
    } else if (value.isString()) {
        const auto code = value.toString().trimmed().toUpper();
        for (int i = 0; i < count; ++i) {
            if (trackCode(i) == code) {
                trackIndex = i;
                return true;
            }
        }
    }
    if (count == 0)
        error = QStringLiteral("The timeline has no tracks yet: use append_clip or add_track.");
    else
        error = QStringLiteral("Unknown track %1: use an index from 0 to %2 or one of %3.")
                    .arg(QString::fromUtf8(QJsonDocument(QJsonArray{value})
                                               .toJson(QJsonDocument::Compact)
                                               .mid(1)
                                               .chopped(1)))
                    .arg(count - 1)
                    .arg(trackCodes().join(", "));
    return false;
}

QModelIndex clipModelIndex(int trackIndex, int clipIndex)
{
    return multitrack()->index(clipIndex, 0, multitrack()->index(trackIndex));
}

int clipCountOf(int trackIndex)
{
    return multitrack()->rowCount(multitrack()->index(trackIndex));
}

bool isBlank(int trackIndex, int clipIndex)
{
    return clipModelIndex(trackIndex, clipIndex).data(MultitrackModel::IsBlankRole).toBool();
}

int realClipCount(int trackIndex)
{
    int count = 0;
    for (int i = 0; i < clipCountOf(trackIndex); ++i)
        if (!isBlank(trackIndex, i))
            ++count;
    return count;
}

/// The index of the clip (not a gap) that starts at \a frame, or -1.
int clipStartingAt(int trackIndex, int frame)
{
    for (int i = 0; i < clipCountOf(trackIndex); ++i) {
        const auto index = clipModelIndex(trackIndex, i);
        if (!index.data(MultitrackModel::IsBlankRole).toBool()
            && index.data(MultitrackModel::StartRole).toInt() == frame)
            return i;
    }
    return -1;
}

/// The clip of "uuid" or of "track" and "clip" in the arguments of a tool.
bool resolveClip(const QJsonObject &arguments, int &trackIndex, int &clipIndex, QString &error)
{
    if (!MAIN.isMultitrackValid()) {
        error = QStringLiteral("The timeline is empty: add a clip with append_clip first.");
        return false;
    }
    const auto uuidText = arguments.value("uuid").toString();
    if (!uuidText.isEmpty()) {
        const QUuid uuid(uuidText);
        if (uuid.isNull() || !multitrack()->findClipByUuid(uuid, trackIndex, clipIndex)) {
            error = QStringLiteral("No clip in the timeline has the uuid %1.").arg(uuidText);
            return false;
        }
        return true;
    }
    if (!arguments.contains("track") || !arguments.contains("clip")) {
        error = QStringLiteral("Pass the clip as \"track\" and \"clip\" (indices from "
                               "get_timeline) or as \"uuid\".");
        return false;
    }
    if (!resolveTrack(arguments.value("track"), trackIndex, error))
        return false;
    clipIndex = arguments.value("clip").toInt(-1);
    const int count = clipCountOf(trackIndex);
    if (clipIndex < 0 || clipIndex >= count) {
        error = QStringLiteral("Track %1 has %2 item(s): \"clip\" must be from 0 to %3.")
                    .arg(trackCode(trackIndex))
                    .arg(count)
                    .arg(count - 1);
        return false;
    }
    if (isBlank(trackIndex, clipIndex)) {
        error = QStringLiteral("Item %1 on %2 is a gap, not a clip.")
                    .arg(clipIndex)
                    .arg(trackCode(trackIndex));
        return false;
    }
    return true;
}

QString clipUuid(int trackIndex, int clipIndex)
{
    auto info = multitrack()->getClipInfo(trackIndex, clipIndex);
    if (!info)
        return QString();
    QUuid uuid;
    if (info->cut)
        uuid = MLT.uuid(*info->cut);
    if (uuid.isNull() && info->producer)
        uuid = MLT.uuid(*info->producer);
    return uuid.isNull() ? QString() : uuid.toString(QUuid::WithoutBraces);
}

// ---------------------------------------------------------------------------------------
// Media files: each path gets a short id (m1, m2...) that stays the same while Shotcut
// runs. Clips and playlist items refer to it, and every answer lists each path once in
// its "media" table, so a long path is not repeated for every clip that uses it.

QHash<QString, QString> &mediaIds()
{
    static QHash<QString, QString> ids;
    return ids;
}

/// The "media" table of the answer being built, filled by mediaRef().
QJsonObject *answerMedia = nullptr;

QString mediaRef(const QString &resource)
{
    auto &ids = mediaIds();
    auto id = ids.value(resource);
    if (id.isEmpty()) {
        id = QStringLiteral("m%1").arg(ids.size() + 1);
        ids.insert(resource, id);
    }
    if (answerMedia)
        answerMedia->insert(id, resource);
    return id;
}

/// The path of a media id, or an empty string.
QString mediaPath(const QString &id)
{
    return mediaIds().key(id.trimmed());
}

/// A name worth sending: the caption when it differs from the file name.
bool isOwnName(const QString &name, const QString &resource)
{
    return !name.isEmpty() && name != QFileInfo(resource).fileName();
}

/// The file of a timeline clip. A clip at another speed has the resource "speed:file".
QString clipResource(const QModelIndex &index)
{
    auto resource = index.data(MultitrackModel::ResourceRole).toString();
    if (index.data(MultitrackModel::ServiceRole).toString() == QLatin1String("timewarp")) {
        const int colon = resource.indexOf(QLatin1Char(':'));
        if (colon > 0)
            resource = resource.mid(colon + 1);
    }
    return resource;
}

QJsonObject clipJson(int trackIndex, int clipIndex, bool full = false)
{
    const auto index = clipModelIndex(trackIndex, clipIndex);
    const int start = index.data(MultitrackModel::StartRole).toInt();
    const int duration = index.data(MultitrackModel::DurationRole).toInt();
    QJsonObject clip{{"index", clipIndex},
                     {"start", secondsOf(start)},
                     {"end", secondsOf(start + duration)},
                     {"duration", secondsOf(duration)}};
    if (index.data(MultitrackModel::IsBlankRole).toBool()) {
        clip["blank"] = true;
        if (full)
            clip["frames"] = QJsonObject{{"start", start}, {"duration", duration}};
        return clip;
    }
    const int in = index.data(MultitrackModel::InPointRole).toInt();
    const int out = index.data(MultitrackModel::OutPointRole).toInt();
    const auto name = index.data(MultitrackModel::NameRole).toString();
    const auto resource = clipResource(index);
    if (!resource.isEmpty())
        clip["media"] = mediaRef(resource);
    if (full || resource.isEmpty() || isOwnName(name, resource))
        clip["name"] = name;
    clip["in"] = secondsOf(in);
    clip["out"] = secondsOf(out);
    if (full)
        clip["frames"]
            = QJsonObject{{"start", start}, {"duration", duration}, {"in", in}, {"out", out}};
    if (index.data(MultitrackModel::IsTransitionRole).toBool())
        clip["transition"] = true;
    const int fadeIn = index.data(MultitrackModel::FadeInRole).toInt();
    if (fadeIn > 0)
        clip["fade_in"] = secondsOf(fadeIn);
    const int fadeOut = index.data(MultitrackModel::FadeOutRole).toInt();
    if (fadeOut > 0)
        clip["fade_out"] = secondsOf(fadeOut);
    if (index.data(MultitrackModel::IsFilteredRole).toBool())
        clip["filtered"] = true;
    const double speed = index.data(MultitrackModel::SpeedRole).toDouble();
    if (speed != 0.0 && speed != 1.0)
        clip["speed"] = speed;
    const int group = index.data(MultitrackModel::GroupRole).toInt();
    if (index.data(MultitrackModel::GroupRole).isValid() && group >= 0)
        clip["group"] = group;
    const auto uuid = clipUuid(trackIndex, clipIndex);
    if (!uuid.isEmpty())
        clip["uuid"] = uuid;
    return clip;
}

QJsonObject trackJson(int trackIndex, bool withClips, bool withBlanks, bool full = false)
{
    const auto index = multitrack()->index(trackIndex);
    const bool audio = index.data(MultitrackModel::IsAudioRole).toBool();
    QJsonObject track{{"index", trackIndex},
                      {"code", trackCode(trackIndex)},
                      {"name", index.data(MultitrackModel::NameRole).toString()},
                      {"type", audio ? "audio" : "video"},
                      {"muted", index.data(MultitrackModel::IsMuteRole).toBool()},
                      {"locked", index.data(MultitrackModel::IsLockedRole).toBool()},
                      {"duration", secondsOf(index.data(MultitrackModel::DurationRole).toInt())}};
    if (!audio)
        track["hidden"] = index.data(MultitrackModel::IsHiddenRole).toBool();
    if (withClips) {
        QJsonArray clips;
        for (int i = 0; i < clipCountOf(trackIndex); ++i) {
            if (withBlanks || !isBlank(trackIndex, i))
                clips.append(clipJson(trackIndex, i, full));
        }
        track["clips"] = clips;
    }
    return track;
}

/// The timeline; \a onlyTrack limits the tracks to one (-1: all).
QJsonObject timelineJson(bool withBlanks, bool full = false, int onlyTrack = -1)
{
    QJsonArray tracks;
    for (int i = 0; i < trackCount(); ++i) {
        if (onlyTrack < 0 || i == onlyTrack)
            tracks.append(trackJson(i, true, withBlanks, full));
    }
    int duration = 0;
    if (MAIN.multitrack() && MAIN.multitrack()->is_valid())
        duration = MAIN.multitrack()->get_length();
    QJsonArray selection;
    for (const auto &point : timeline()->selection())
        selection.append(QJsonObject{{"track", point.y()}, {"clip", point.x()}});
    return QJsonObject{{"tracks", tracks},
                       {"duration", timeJson(duration)},
                       {"fps", round3(framesPerSecond())},
                       {"current_track", timeline()->currentTrack()},
                       {"selection", selection},
                       {"playhead", timeJson(qMax(0, timeline()->position()))}};
}

/// Shows the project (timeline) in the viewer, like clicking its tab.
void showProjectInPlayer()
{
    if (MAIN.isMultitrackValid() && MAIN.player()->tabIndex() != Player::ProjectTabIndex)
        MAIN.player()->onTabBarClicked(Player::ProjectTabIndex);
}

// ---------------------------------------------------------------------------------------
// Playlist, sources and state.

PlaylistModel *playlistModel()
{
    return MAIN.playlistDock()->model();
}

int playlistCount()
{
    return MAIN.playlist() ? MAIN.playlist()->count() : 0;
}

QString mediaTypeName(int type)
{
    switch (type) {
    case PlaylistModel::Video:
        return QStringLiteral("video");
    case PlaylistModel::Image:
        return QStringLiteral("image");
    case PlaylistModel::Audio:
        return QStringLiteral("audio");
    default:
        return QStringLiteral("other");
    }
}

QJsonObject playlistItemJson(int row, bool full = false)
{
    QJsonObject item{{"index", row}};
    std::unique_ptr<Mlt::ClipInfo> info(MAIN.playlist()->clip_info(row));
    if (!info || !info->producer)
        return item;
    auto name = QString::fromUtf8(info->producer->get(kShotcutCaptionProperty));
    const auto resource = ProxyManager::resource(*info->producer);
    if (name.isEmpty())
        name = QFileInfo(resource).fileName();
    if (!resource.isEmpty())
        item["media"] = mediaRef(resource);
    if (full || resource.isEmpty() || isOwnName(name, resource))
        item["name"] = name;
    item["duration"] = secondsOf(info->frame_count);
    item["in"] = secondsOf(info->frame_in);
    item["out"] = secondsOf(info->frame_out);
    item["type"] = mediaTypeName(
        playlistModel()
            ->data(playlistModel()->index(row, 0), PlaylistModel::FIELD_MEDIA_TYPE_ENUM)
            .toInt());
    return item;
}

QJsonObject producerJson(Mlt::Producer *producer)
{
    if (!producer || !producer->is_valid())
        return QJsonObject();
    QJsonObject json{{"name", Util::producerTitle(*producer)},
                     {"duration", secondsOf(producer->get_playtime())},
                     {"service", QString::fromUtf8(producer->get("mlt_service"))}};
    const auto resource = ProxyManager::resource(*producer);
    if (!resource.isEmpty())
        json["media"] = mediaRef(resource);
    return json;
}

QJsonObject undoJson()
{
    auto stack = MAIN.undoStack();
    return QJsonObject{{"can_undo", stack->canUndo()},
                       {"undo", stack->undoText()},
                       {"can_redo", stack->canRedo()},
                       {"redo", stack->redoText()}};
}

QJsonObject playerJson()
{
    const bool project = MAIN.player()->tabIndex() == Player::ProjectTabIndex;
    int duration = 0;
    if (MLT.producer() && MLT.producer()->is_valid())
        duration = MLT.producer()->get_length();
    QJsonObject player{{"showing", project ? "project" : "source"},
                       {"playing", MLT.producer() && !MLT.isPaused()},
                       {"position", timeJson(MAIN.player()->position())},
                       {"duration", timeJson(duration)}};
    Mlt::Producer *source = project ? MLT.savedProducer() : MLT.producer();
    if (source && source->is_valid() && !MLT.isMultitrack() && !MLT.isPlaylist())
        player["source_clip"] = producerJson(source);
    else if (source && source->is_valid() && project)
        player["source_clip"] = producerJson(source);
    return player;
}

/// "16:9" for a common aspect ratio, else like "2.39:1".
QString aspectText(double ratio)
{
    static const int common[][2]
        = {{16, 9}, {9, 16}, {4, 3}, {3, 4}, {1, 1}, {4, 5}, {21, 9}, {2, 1}};
    for (const auto &pair : common) {
        if (qAbs(ratio - double(pair[0]) / pair[1]) < 0.01)
            return QStringLiteral("%1:%2").arg(pair[0]).arg(pair[1]);
    }
    return QStringLiteral("%1:1").arg(QString::number(ratio, 'f', 2));
}

QJsonObject profileJson()
{
    auto &profile = MLT.profile();
    const auto aspect = aspectText(profile.dar());
    // MLT keeps the description of the default profile while the automatic video mode
    // adapts the size and frame rate, so the description is built from the values.
    QJsonObject json{{"width", profile.width()},
                     {"height", profile.height()},
                     {"fps", round3(framesPerSecond())},
                     {"aspect", aspect},
                     {"progressive", profile.progressive() != 0},
                     {"description",
                      QStringLiteral("%1x%2, %3 fps, %4")
                          .arg(profile.width())
                          .arg(profile.height())
                          .arg(QString::number(framesPerSecond(), 'g', 4), aspect)}};
    const bool automatic = Settings.playerProfile().isEmpty();
    json["video_mode"] = automatic ? QStringLiteral("Automatic")
                                   : QString::fromUtf8(profile.description());
    // In the automatic mode the format follows the first clip added to an empty project.
    json["adapts_to_first_clip"] = automatic && !profile.is_explicit();
    return json;
}

QJsonObject stateJson()
{
    QJsonObject timelineInfo{{"tracks", trackCount()},
                             {"video_tracks", videoTrackCount()},
                             {"audio_tracks", trackCount() - videoTrackCount()}};
    if (MAIN.multitrack() && MAIN.multitrack()->is_valid())
        timelineInfo["duration"] = timeJson(MAIN.multitrack()->get_length());
    QJsonArray selection;
    for (const auto &point : timeline()->selection())
        selection.append(QJsonObject{{"track", point.y()}, {"clip", point.x()}});
    timelineInfo["selection"] = selection;
    timelineInfo["current_track"] = timeline()->currentTrack();
    return QJsonObject{{"application",
                        QJsonObject{{"name", QCoreApplication::applicationName()},
                                    {"version", QCoreApplication::applicationVersion()}}},
                       {"project",
                        QJsonObject{{"file", MAIN.fileName()},
                                    {"modified", MAIN.isWindowModified()}}},
                       {"profile", profileJson()},
                       {"player", playerJson()},
                       {"timeline", timelineInfo},
                       {"playlist", QJsonObject{{"items", playlistCount()}}},
                       {"undo", undoJson()}};
}

/// \a path, or the private copy that an app from the Microsoft Store (such as Claude
/// Desktop) keeps of the files it writes under AppData.
QString localPath(const QString &path)
{
#ifdef Q_OS_WIN
    return QDir::fromNativeSeparators(Mcp::unvirtualizedPath(path,
                                                             qEnvironmentVariable("APPDATA"),
                                                             qEnvironmentVariable("LOCALAPPDATA")));
#else
    return path;
#endif
}

/// The error for a file that does not exist, with the usual cause on Windows.
QString fileNotFound(const QString &path)
{
    auto message = QStringLiteral("File not found: %1").arg(path);
    if (path.contains(QLatin1String("/AppData/"), Qt::CaseInsensitive)
        || path.contains(QLatin1String("\\AppData\\"), Qt::CaseInsensitive)) {
        message += QStringLiteral(
            ". Apps from the Microsoft Store (such as Claude Desktop) keep the files they write "
            "in AppData in a private folder that other programs cannot see: save the file in "
            "Documents, Videos or Desktop instead.");
    }
    return message;
}

/// The MLT XML of a clip from the playlist ("playlist_index"), a file ("path") or a media
/// id from get_timeline or get_playlist ("media").
bool sourceXml(QJsonObject arguments, QString &xml, QString &error)
{
    if (!arguments.value("media").toString().isEmpty()) {
        const auto path = mediaPath(arguments.value("media").toString());
        if (path.isEmpty()) {
            error = QStringLiteral("Unknown media id \"%1\": use an id from the \"media\" table of "
                                   "get_timeline or get_playlist.")
                        .arg(arguments.value("media").toString());
            return false;
        }
        if (!arguments.value("path").toString().isEmpty()
            || !arguments.value("playlist_index").isUndefined()) {
            error = QStringLiteral("Pass only one of \"playlist_index\", \"path\" and \"media\".");
            return false;
        }
        arguments.insert("path", path);
    }
    const bool hasIndex = arguments.contains("playlist_index")
                          && !arguments.value("playlist_index").isNull();
    const bool hasPath = !arguments.value("path").toString().isEmpty();
    if (hasIndex == hasPath) {
        error = QStringLiteral("Pass one of \"playlist_index\" (from get_playlist), \"path\" (a "
                               "media file) or \"media\" (an id such as \"m1\").");
        return false;
    }
    if (hasIndex) {
        const int row = arguments.value("playlist_index").toInt(-1);
        if (row < 0 || row >= playlistCount()) {
            error = QStringLiteral("The playlist has %1 item(s): \"playlist_index\" must be from "
                                   "0 to %2.")
                        .arg(playlistCount())
                        .arg(playlistCount() - 1);
            return false;
        }
        std::unique_ptr<Mlt::ClipInfo> info(MAIN.playlist()->clip_info(row));
        if (!info || !info->producer || !info->producer->is_valid()) {
            error = QStringLiteral("Playlist item %1 cannot be used.").arg(row);
            return false;
        }
        // Like opening the item from the playlist.
        Mlt::Producer producer(info->producer);
        producer.set_in_and_out(info->frame_in, info->frame_out);
        xml = MLT.XML(&producer);
        return true;
    }
    const auto path = localPath(QDir::fromNativeSeparators(arguments.value("path").toString()));
    const QFileInfo file(path);
    if (!file.isFile()) {
        error = fileNotFound(path);
        return false;
    }
    if (MLT.checkFile(file.absoluteFilePath())) {
        error = QStringLiteral("Shotcut cannot open %1.").arg(path);
        return false;
    }
    Mlt::Producer raw(MLT.profile(), file.absoluteFilePath().toUtf8().constData());
    if (!raw.is_valid()) {
        error = QStringLiteral("Shotcut cannot open %1.").arg(path);
        return false;
    }
    // Configured like files added to the playlist (image duration, chains...).
    std::unique_ptr<Mlt::Producer> producer(MLT.setupNewProducer(&raw));
    producer->set(kShotcutSkipConvertProperty, 1);
    xml = MLT.XML(producer.get());
    return true;
}

// ---------------------------------------------------------------------------------------
// Filters of timeline clips.

FilterController *filters()
{
    return MAIN.filterController();
}

/// Selects the clip so that its filters are loaded in the filter controller.
bool loadClipFilters(int trackIndex, int clipIndex, QString &error)
{
    showProjectInPlayer();
    // Select nothing first so that the Filters panel loads the clip again: after undo or
    // redo it may still hold the clip as it was before.
    timeline()->setSelection(QList<QPoint>());
    timeline()->flushSelection();
    timeline()->setSelection(QList<QPoint>() << QPoint(clipIndex, trackIndex));
    timeline()->flushSelection();
    auto info = multitrack()->getClipInfo(trackIndex, clipIndex);
    auto model = filters()->attachedModel();
    if (!info || !info->producer || !model->producer()
        || model->producer()->get_producer() != info->producer->get_producer()) {
        error = QStringLiteral("Could not load the filters of clip %1 on %2.")
                    .arg(clipIndex)
                    .arg(trackCode(trackIndex));
        return false;
    }
    return true;
}

bool isInternalProperty(const QString &name)
{
    static const QSet<QString> internal{"in", "out", "disable", "length", "eof", "kdenlive_id", "id"};
    return name.startsWith(QLatin1Char('_')) || name.startsWith(QLatin1String("shotcut:"))
           || name.startsWith(QLatin1String("mlt_")) || internal.contains(name);
}

QJsonObject filterJson(int row)
{
    auto model = filters()->attachedModel();
    QJsonObject filter{{"index", row}, {"name", model->name(row)}};
    if (auto meta = model->getMetadata(row))
        filter["id"] = meta->uniqueId();
    filter["enabled"] = model->data(model->index(row), Qt::CheckStateRole).toInt() == Qt::Checked;
    std::unique_ptr<Mlt::Service> service(model->getService(row));
    if (service && service->is_valid()) {
        QJsonObject parameters;
        for (int i = 0; i < service->count(); ++i) {
            const auto name = QString::fromUtf8(service->get_name(i));
            const char *value = service->get(i);
            if (name.isEmpty() || !value || isInternalProperty(name))
                continue;
            parameters[name] = QString::fromUtf8(value);
        }
        filter["parameters"] = parameters;
    }
    return filter;
}

QJsonArray clipFiltersJson()
{
    QJsonArray list;
    for (int row = 0; row < filters()->attachedModel()->rowCount(); ++row)
        list.append(filterJson(row));
    return list;
}

bool setFilterValues(QmlFilter *filter, const QJsonObject &parameters, QString &error)
{
    for (auto it = parameters.constBegin(); it != parameters.constEnd(); ++it) {
        const auto &value = it.value();
        if (value.isBool()) {
            filter->set(it.key(), value.toBool());
        } else if (value.isDouble()) {
            const double number = value.toDouble();
            // QmlFilter::set(int) compares with get_int(): setting 0 where 0.125 is stored
            // would change nothing, so a fraction is replaced as a double.
            const auto key = it.key().toUtf8();
            auto &service = filter->service();
            const bool fractionNow = service.get(key.constData())
                                     && service.get_double(key.constData())
                                            != service.get_int(key.constData());
            if (std::floor(number) == number && std::fabs(number) < 2147483647.0 && !fractionNow)
                filter->set(it.key(), int(number));
            else
                filter->set(it.key(), number);
        } else if (value.isString()) {
            filter->set(it.key(), value.toString());
        } else {
            error = QStringLiteral("The value of \"%1\" must be a string, a number or a boolean.")
                        .arg(it.key());
            return false;
        }
    }
    return true;
}

/// Makes filter \a row of the loaded clip the current one. Selecting it again reloads it:
/// after undo or redo the panel may still hold the filter that undo took away.
void selectFilter(int row)
{
    filters()->setCurrentFilter(-1);
    filters()->setCurrentFilter(row);
}

/// The command pushed last on the undo stack, inside the open steps.
const QUndoCommand *lastPushedCommand()
{
    auto stack = MAIN.undoStack();
    const QUndoCommand *last = stack->count() > 0 ? stack->command(stack->count() - 1) : nullptr;
    while (last && last->childCount() > 0)
        last = last->child(last->childCount() - 1);
    return last;
}

/// Sets parameters of a filter as one undoable change named \a description.
bool setFilterParameters(QmlFilter *filter,
                         const QString &description,
                         const QJsonObject &parameters,
                         QString &error)
{
    // The values before the change, as they are now (QmlFilter does not keep them up to
    // date inside a step of the AI either).
    if (!filters()->attachedModel()->isSourceClip())
        filter->startUndoTracking();
    const auto before = lastPushedCommand();
    filter->startUndoParameterCommand(description);
    const auto pushed = lastPushedCommand();
    const bool ok = setFilterValues(filter, parameters, error);
    // QmlFilter records the new values in the last top-level command of the undo stack. In
    // a step of the AI that is the open step, not the filter's command inside it: record
    // them here, or redo would bring back the old values.
    auto stack = MAIN.undoStack();
    if (pushed && pushed != before && pushed != stack->command(stack->count() - 1)) {
        if (auto command = dynamic_cast<Filter::UndoParameterCommand *>(
                const_cast<QUndoCommand *>(pushed))) {
            for (auto it = parameters.constBegin(); it != parameters.constEnd(); ++it)
                command->update(it.key());
        }
    }
    filter->endUndoCommand();
    return ok;
}

bool resolveFilterRow(const QJsonObject &arguments, int &row, QString &error)
{
    row = arguments.value("filter_index").toInt(-1);
    const int count = filters()->attachedModel()->rowCount();
    if (row < 0 || row >= count) {
        error = count ? QStringLiteral("The clip has %1 filter(s): \"filter_index\" must be "
                                       "from 0 to %2 (see get_clip_filters).")
                            .arg(count)
                            .arg(count - 1)
                      : QStringLiteral("The clip has no filters.");
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------
// Actions.

QString actionLabel(QAction *action)
{
    auto label = action->property(ShotcutActions::displayProperty).toString();
    if (label.isEmpty())
        label = action->iconText();
    return label.remove(QLatin1Char('&'));
}

/// Actions that quit or restart Shotcut would cut the connection of the agent.
bool isBlockedAction(const QString &name, QAction *action)
{
    static const QSet<QString> blocked{"actionExit",
                                       "actionReset",
                                       "actionAppDataSet",
                                       "actionUpgrade",
                                       "actionSystemTheme",
                                       "actionSystemFusion",
                                       "actionFusionDark",
                                       "actionClassicFusionDark",
                                       "actionFusionLight"};
    return blocked.contains(name)
           || actionLabel(action).startsWith(QLatin1String("Settings > Language"));
}

QJsonObject actionJson(const QString &name, QAction *action)
{
    QJsonObject object{{"name", name},
                       {"label", actionLabel(action)},
                       {"enabled", action->isEnabled()}};
    if (action->isCheckable()) {
        object["checkable"] = true;
        object["checked"] = action->isChecked();
    }
    const auto shortcut = action->shortcut().toString(QKeySequence::PortableText);
    if (!shortcut.isEmpty())
        object["shortcut"] = shortcut;
    return object;
}

// ---------------------------------------------------------------------------------------
// Tool definitions.

QJsonObject schema(const char *json)
{
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(QByteArray(json), &error);
    if (error.error != QJsonParseError::NoError)
        LOG_ERROR() << "Invalid tool schema:" << error.errorString() << json;
    return document.object();
}

QJsonObject readOnly()
{
    return QJsonObject{{"readOnlyHint", true}, {"openWorldHint", false}};
}

QJsonObject editing(bool idempotent = false, bool destructive = false)
{
    return QJsonObject{{"readOnlyHint", false},
                       {"destructiveHint", destructive},
                       {"idempotentHint", idempotent},
                       {"openWorldHint", false}};
}

Mcp::ToolResult failure(const QString &message)
{
    return Mcp::ToolResult::failure(message);
}

// ---------------------------------------------------------------------------------------
// Finishing a video (docs/analisis-y-rutas-2026-12.md, Stage 3): export, transitions,
// titles, volume and markers.

/// An export profile the AI can name. The long side is scaled to the project's shape, so a
/// vertical project stays vertical.
struct ExportProfile
{
    const char *id;
    int longSide;
    int crf;
    const char *preset;
    const char *audioBitrate;
    const char *description;
};

const ExportProfile kExportProfiles[] = {
    {"youtube_1080p", 1920, 20, "medium", "320k", "H.264/AAC MP4, 1080p, for YouTube"},
    {"youtube_4k", 3840, 18, "medium", "320k", "H.264/AAC MP4, 2160p (4K), for YouTube"},
    {"draft", 640, 30, "veryfast", "128k", "small and fast MP4 (360p) to review a cut"},
};

const ExportProfile *exportProfile(const QString &id)
{
    for (const auto &profile : kExportProfiles) {
        if (id == QLatin1String(profile.id))
            return &profile;
    }
    return nullptr;
}

QSize exportSize(const ExportProfile &profile)
{
    const int width = qMax(2, MLT.profile().width());
    const int height = qMax(2, MLT.profile().height());
    auto even = [](double value) { return qMax(2, int(std::lround(value / 2.0)) * 2); };
    if (width >= height)
        return QSize(profile.longSide, even(double(profile.longSide) * height / width));
    return QSize(even(double(profile.longSide) * width / height), profile.longSide);
}

QString defaultExportPath(const ExportProfile &profile)
{
    auto folder = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    if (folder.isEmpty())
        folder = QDir::homePath();
    auto name = QFileInfo(MAIN.fileName()).completeBaseName();
    if (name.isEmpty())
        name = QStringLiteral("Shotcut AI");
    return QDir(folder).filePath(QStringLiteral("%1 (%2).mp4").arg(name, profile.id));
}

/// How the jobs that the AI follows ended (AbstractJob::finished), by job.
QHash<const AbstractJob *, bool> &jobResults()
{
    static QHash<const AbstractJob *, bool> results;
    return results;
}

void followJob(AbstractJob *job)
{
    QObject::connect(job, &AbstractJob::finished, job, [job](AbstractJob *, bool isSuccess) {
        jobResults().insert(job, isSuccess);
    });
    QObject::connect(job, &QObject::destroyed, [job]() { jobResults().remove(job); });
}

QString jobStatus(AbstractJob *job)
{
    if (job->state() != QProcess::NotRunning)
        return job->paused() ? QStringLiteral("paused") : QStringLiteral("running");
    if (job->stopped())
        return QStringLiteral("stopped");
    if (jobResults().contains(job))
        return jobResults().value(job) ? QStringLiteral("done") : QStringLiteral("failed");
    const auto item = job->standardItem();
    const auto text = item ? item->text() : QString();
    if (!job->ran() || text == QCoreApplication::translate("JobQueue", "pending"))
        return QStringLiteral("pending");
    if (text.startsWith(QCoreApplication::translate("JobQueue", "failed")))
        return QStringLiteral("failed");
    return QStringLiteral("done");
}

QJsonObject jobJson(int index, AbstractJob *job)
{
    const auto status = jobStatus(job);
    QJsonObject json{{"index", index}, {"label", job->label()}, {"status", status}};
    if (!job->target().isEmpty())
        json.insert("file", QDir::toNativeSeparators(job->target()));
    if (const auto item = job->standardItem(); item && status == QLatin1String("running"))
        json.insert("progress", item->text());
    if (status == QLatin1String("failed"))
        json.insert("log_end", job->log().right(800));
    return json;
}

/// Adds a filter to a timeline clip like add_filter and sets its properties. Returns the
/// row of the new filter in the clip's filters, or -1 with error.
int addLoadedFilter(QmlMetadata *meta, const QJsonObject &parameters, QString &error);
bool loadOutputFilters(QString &error);

int addClipFilter(
    int track, int clip, const QString &id, const QJsonObject &parameters, QString &error)
{
    QmlMetadata *meta = filters()->metadata(id);
    if (!meta) {
        error = QStringLiteral("The filter %1 is not available in this build.").arg(id);
        return -1;
    }
    if (!loadClipFilters(track, clip, error))
        return -1;
    return addLoadedFilter(meta, parameters, error);
}

/// Adds a filter to the output of the timeline (all the video), like selecting Output in
/// the timeline and adding it in the Filters panel.
int addOutputFilter(const QString &id, const QJsonObject &parameters, QString &error)
{
    QmlMetadata *meta = filters()->metadata(id);
    if (!meta) {
        error = QStringLiteral("The filter %1 is not available in this build.").arg(id);
        return -1;
    }
    if (!loadOutputFilters(error))
        return -1;
    return addLoadedFilter(meta, parameters, error);
}

/// Shows the filters of the timeline output in the Filters panel, like selecting Output in
/// the timeline.
bool loadOutputFilters(QString &error)
{
    showProjectInPlayer();
    timeline()->selectMultitrack();
    timeline()->flushSelection();
    QCoreApplication::processEvents();
    auto model = filters()->attachedModel();
    if (!model->producer() || model->producer()->type() != mlt_service_tractor_type) {
        error = QStringLiteral("Could not select the output of the timeline.");
        return false;
    }
    return true;
}

/// The row of the first filter with this id in the Filters panel, or -1.
int loadedFilterRow(const QString &id)
{
    auto model = filters()->attachedModel();
    for (int row = 0; row < model->rowCount(); ++row) {
        auto meta = model->getMetadata(row);
        if (meta && meta->uniqueId() == id)
            return row;
    }
    return -1;
}

/// Adds a filter to what the Filters panel shows (a clip or the output) and sets its
/// properties. Returns its row, or -1 with error.
int addLoadedFilter(QmlMetadata *meta, const QJsonObject &parameters, QString &error)
{
    MAIN.onFiltersDockTriggered(true);
    auto model = filters()->attachedModel();
    auto serviceAt = [model](int row) -> void * {
        std::unique_ptr<Mlt::Service> service(model->getService(row));
        return service && service->is_valid() ? service->get_service() : nullptr;
    };
    QSet<void *> before;
    for (int i = 0; i < model->rowCount(); ++i)
        before.insert(serviceAt(i));
    int row = model->add(meta);
    if (row < 0) {
        error = QStringLiteral("Shotcut could not add %1 (some filters can only be added "
                               "once).")
                    .arg(meta->name());
        return -1;
    }
    QCoreApplication::processEvents();
    // The row from add() can be off when the list was not refreshed yet (for example
    // right after a fade, which adds filters too): use the filter that is new.
    for (int i = 0; i < model->rowCount(); ++i) {
        const auto rowMeta = model->getMetadata(i);
        if (rowMeta && rowMeta->uniqueId() == meta->uniqueId() && !before.contains(serviceAt(i))) {
            row = i;
            break;
        }
    }
    selectFilter(row);
    QCoreApplication::processEvents();
    QmlFilter *filter = filters()->currentFilter();
    if (!filter || !filter->service().is_valid()) {
        error = QStringLiteral("Shotcut could not set up %1.").arg(meta->name());
        return -1;
    }
    if (!model->isSourceClip())
        filter->startUndoTracking();
    if (!parameters.isEmpty()) {
        const bool ok = setFilterParameters(filter, meta->name(), parameters, error);
        if (!ok)
            return -1;
    }
    return row;
}

/// The row of the first filter of a clip with this id, or -1.
int clipFilterRow(int track, int clip, const QString &id)
{
    QString error;
    if (!loadClipFilters(track, clip, error))
        return -1;
    return loadedFilterRow(id);
}

/// The video track named "Titles" (in the language of the app), created above the others
/// when there is none.
int titlesTrack(bool &created)
{
    created = false;
    const auto name = AiTools::tr("Titles");
    for (int track = 0; track < trackCount(); ++track) {
        const auto index = multitrack()->index(track);
        if (!index.data(MultitrackModel::IsAudioRole).toBool()
            && index.data(MultitrackModel::NameRole).toString() == name)
            return track;
    }
    const int track = timeline()->addVideoTrack();
    if (track < 0 || track >= trackCount())
        return -1;
    timeline()->setTrackName(track, name);
    created = true;
    return track;
}

/// A look for texts (titles, EditPlan texts and subtitles), as properties of Shotcut's
/// text filters. The AI names it; a color or a background given with the text wins.
struct TextStyle
{
    const char *id;
    const char *description;
    const char *foreground;
    const char *outlineColor;
    int outline;
    const char *background;
    int pad;
    int weight;
};

const TextStyle kTextStyles[] = {
    {"classic", "white with a dark outline", "#ffffffff", "#aa000000", 3, "#00000000", 0, 600},
    {"bold",
     "big yellow letters with a black outline, for reels",
     "#ffffd400",
     "#ff000000",
     6,
     "#00000000",
     0,
     900},
    {"boxed",
     "white on a dark box, easy to read over busy video",
     "#ffffffff",
     "#00000000",
     0,
     "#cc000000",
     16,
     700},
    {"minimal",
     "thin white letters with a soft shadow",
     "#ffffffff",
     "#66000000",
     2,
     "#00000000",
     0,
     400},
};

const TextStyle *textStyle(const QString &id)
{
    for (const auto &style : kTextStyles) {
        if (id == QLatin1String(style.id))
            return &style;
    }
    return nullptr;
}

QStringList textStyleIds()
{
    QStringList ids;
    for (const auto &style : kTextStyles)
        ids << QString::fromLatin1(style.id);
    return ids;
}

/// The properties of a style; \a color and \a background override it when given.
QJsonObject textStyleParameters(const QString &styleId, const QColor &color, int background)
{
    const auto style = textStyle(styleId) ? textStyle(styleId) : &kTextStyles[0];
    const bool box = background < 0 ? QLatin1String(style->background) != QLatin1String("#00000000")
                                    : background > 0;
    return QJsonObject{{"fgcolour",
                        color.isValid() ? color.name(QColor::HexArgb)
                                        : QString::fromLatin1(style->foreground)},
                       {"olcolour", QString::fromLatin1(style->outlineColor)},
                       {"outline", style->outline},
                       {"bgcolour",
                        box ? (QLatin1String(style->background) != QLatin1String("#00000000")
                                   ? QString::fromLatin1(style->background)
                                   : QStringLiteral("#99000000"))
                            : QStringLiteral("#00000000")},
                       {"pad", box ? qMax(12, style->pad) : 0},
                       {"weight", style->weight},
                       // Remembered so that export_edit_plan can give the style back.
                       {"shotcut:aiStyle", QString::fromLatin1(style->id)}};
}

/// The three places of a title: geometry and vertical alignment of Text: Simple.
struct TitlePlace
{
    const char *position;
    const char *geometry;
    const char *valign;
};

const TitlePlace kTitlePlaces[] = {
    {"top", "5%/5%:90%x20%", "top"},
    {"center", "5%/30%:90%x40%", "middle"},
    {"bottom", "5%/76%:90%x16%", "bottom"},
};

/// Places a text over the video on \a track from \a start for \a duration frames: a
/// transparent clip with Shotcut's Text: Simple filter. Returns the clip, or -1 with error.
int placeTitle(int track,
               int start,
               int duration,
               const QString &text,
               const QString &position,
               const QColor &color,
               int background,
               const QString &style,
               QString &error)
{
    // A transparent clip that carries the text.
    Mlt::Producer clipProducer(MLT.profile(), "color:#00000000");
    clipProducer.set("length", duration);
    clipProducer.set_in_and_out(0, duration - 1);
    clipProducer.set(kShotcutCaptionProperty, text.left(40).toUtf8().constData());
    showProjectInPlayer();
    timeline()->overwrite(track, start, MLT.XML(&clipProducer), false);
    const int clip = clipStartingAt(track, start);
    if (clip < 0) {
        error = QStringLiteral("Shotcut could not place the title.");
        return -1;
    }
    const TitlePlace *place = &kTitlePlaces[1];
    for (const auto &candidate : kTitlePlaces) {
        if (position == QLatin1String(candidate.position))
            place = &candidate;
    }
    auto parameters = textStyleParameters(style, color, background);
    parameters.insert("argument", text);
    parameters.insert("geometry", QString::fromLatin1(place->geometry));
    parameters.insert("halign", "center");
    parameters.insert("valign", QString::fromLatin1(place->valign));
    parameters.insert("size", MLT.profile().height());
    parameters.insert("shotcut:usePointSize", 0);
    if (addClipFilter(track, clip, QStringLiteral("dynamicText"), parameters, error) < 0)
        return -1;
    return clip;
}

/// Checks where an export goes (default: the Videos folder) and gives the full path.
bool checkExportTarget(const ExportProfile &profile,
                       const QString &path,
                       bool overwrite,
                       QString &target,
                       QString &error)
{
    target = path.trimmed();
    target = target.isEmpty() ? defaultExportPath(profile)
                              : localPath(QDir::fromNativeSeparators(target));
    if (QFileInfo(target).isRelative()) {
        error = QStringLiteral("Give an absolute path for the video.");
        return false;
    }
    if (!target.endsWith(QLatin1String(".mp4"), Qt::CaseInsensitive))
        target += QStringLiteral(".mp4");
    if (QFileInfo::exists(target) && !overwrite) {
        error = QStringLiteral("%1 already exists: pass overwrite true, or another path.")
                    .arg(QDir::toNativeSeparators(target));
        return false;
    }
    if (!QDir().mkpath(QFileInfo(target).absolutePath())) {
        error = QStringLiteral("Cannot create the folder of %1.")
                    .arg(QDir::toNativeSeparators(target));
        return false;
    }
    if (JOBS.targetIsInProgress(target)) {
        error = QStringLiteral("An export to %1 is already running.")
                    .arg(QDir::toNativeSeparators(target));
        return false;
    }
    return true;
}

/// Renders the timeline to \a target in the background, like the Export panel.
Mcp::ToolResult startExport(const ExportProfile &profile, const QString &target)
{
    if (!MAIN.isMultitrackValid() || !MAIN.multitrack())
        return failure(QStringLiteral("The timeline is empty: add clips first."));
    timeline()->subtitlesModel()->commitPendingChanges();
    // The project as MLT XML, like the Export panel.
    QTemporaryFile tmp(Util::writableTemporaryFile(target));
    if (!tmp.open())
        return failure(QStringLiteral("Cannot create a temporary file."));
    const auto xmlPath = tmp.fileName();
    MLT.saveXML(xmlPath, MAIN.multitrack(), false, &tmp, false);
    tmp.close();
    QFile file(xmlPath);
    if (!file.open(QIODevice::ReadOnly))
        return failure(QStringLiteral("Cannot read the project."));
    QDomDocument dom;
    dom.setContent(&file);
    file.close();
    if (dom.toString(0).contains(QDir::fromNativeSeparators(target)))
        return failure(QStringLiteral("The video cannot be written over a file of the project: "
                                      "use another path."));
    const auto playlists = dom.elementsByTagName("playlist");
    for (int i = 0; i < playlists.length(); ++i)
        playlists.item(i).toElement().setAttribute("autoclose", 1);

    const auto size = exportSize(profile);
    auto consumer = dom.createElement("consumer");
    consumer.setAttribute("mlt_service", "avformat");
    consumer.setAttribute("target", target);
    consumer.setAttribute("f", "mp4");
    consumer.setAttribute("movflags", "+faststart");
    consumer.setAttribute("vcodec", "libx264");
    consumer.setAttribute("crf", profile.crf);
    consumer.setAttribute("preset", profile.preset);
    consumer.setAttribute("pix_fmt", "yuv420p");
    consumer.setAttribute("width", size.width());
    consumer.setAttribute("height", size.height());
    consumer.setAttribute("frame_rate_num", MLT.profile().frame_rate_num());
    consumer.setAttribute("frame_rate_den", MLT.profile().frame_rate_den());
    consumer.setAttribute("progressive", 1);
    consumer.setAttribute("acodec", "aac");
    consumer.setAttribute("ab", profile.audioBitrate);
    consumer.setAttribute("ar", 48000);
    consumer.setAttribute("channels", qMax(1, Settings.playerAudioChannels()));
    consumer.setAttribute("real_time", -1);
    const auto profiles = dom.elementsByTagName("profile");
    if (profiles.isEmpty())
        dom.documentElement().insertBefore(consumer, dom.documentElement().firstChild());
    else
        dom.documentElement().insertAfter(consumer, profiles.at(profiles.length() - 1));

    auto job = new EncodeJob(QDir::toNativeSeparators(target),
                             dom.toString(2),
                             MLT.profile().frame_rate_num(),
                             MLT.profile().frame_rate_den(),
                             Settings.jobPriority());
    job->setUseMultiConsumer(size.width() != MLT.profile().width()
                             || size.height() != MLT.profile().height());
    job->setTarget(target);
    followJob(job);
    JOBS.add(job);
    const int index = JOBS.jobs().indexOf(job);
    MAIN.showStatusMessage(AiTools::tr("AI: exporting %1").arg(QFileInfo(target).fileName()), 6);
    return Mcp::ToolResult::success(
        QJsonObject{{"job", jobJson(index, job)},
                    {"file", QDir::toNativeSeparators(target)},
                    {"profile", QString::fromLatin1(profile.id)},
                    {"size", QStringLiteral("%1x%2").arg(size.width()).arg(size.height())},
                    {"duration", timeJson(MAIN.multitrack()->get_length())},
                    {"next", QStringLiteral("Call get_jobs until its status is done.")}});
}

// ---------------------------------------------------------------------------------------
// EditPlan (docs/analisis-y-rutas-2026-12.md, Stage 4): a whole edit in one call.

/// A media reference of a plan that is not in its "media" table: an id (m1...) or a path.
QString planMediaPath(const QString &reference)
{
    const auto known = mediaPath(reference);
    if (!known.isEmpty())
        return known;
    if (!reference.contains(QLatin1Char('/')) && !reference.contains(QLatin1Char('\\')))
        return QString();
    auto path = localPath(QDir::fromNativeSeparators(reference.trimmed()));
    if (QFileInfo(path).isRelative()) {
        // Relative to the saved project.
        if (MAIN.fileName().isEmpty())
            return QString();
        path = QFileInfo(MAIN.fileName()).dir().absoluteFilePath(path);
    }
    return QDir::cleanPath(path);
}

/// Opens a file like the playlist does (image duration, chains...).
std::unique_ptr<Mlt::Producer> openMedia(const QString &path, QString &error)
{
    const QFileInfo file(path);
    if (!file.isFile()) {
        error = fileNotFound(path);
        return nullptr;
    }
    if (MLT.checkFile(file.absoluteFilePath())) {
        error = QStringLiteral("Shotcut cannot open %1.").arg(path);
        return nullptr;
    }
    Mlt::Producer raw(MLT.profile(), file.absoluteFilePath().toUtf8().constData());
    if (!raw.is_valid()) {
        error = QStringLiteral("Shotcut cannot open %1.").arg(path);
        return nullptr;
    }
    std::unique_ptr<Mlt::Producer> producer(MLT.setupNewProducer(&raw));
    if (!producer || !producer->is_valid()) {
        error = QStringLiteral("Shotcut cannot open %1.").arg(path);
        return nullptr;
    }
    producer->set(kShotcutSkipConvertProperty, 1);
    return producer;
}

/// The producer Shotcut uses for a file played at \a speed (the Speed field of the clip's
/// Properties): a timewarp producer, or a plain chain at normal speed. Its length is in
/// frames of the new speed.
std::unique_ptr<Mlt::Producer> speedProducer(const QString &path,
                                             double speed,
                                             bool keepPitch,
                                             QString &error)
{
    std::unique_ptr<Mlt::Producer> producer;
    if (qFuzzyCompare(speed, 1.0)) {
        producer.reset(new Mlt::Chain(MLT.profile(), path.toUtf8().constData()));
    } else {
        // MLT reads the number with its own locale, as in AvformatProducerWidget.
        Mlt::Properties number;
        number.set("speed", speed);
        const auto resource
            = QStringLiteral("timewarp:%1:%2").arg(QString::fromLatin1(number.get("speed")), path);
        producer.reset(new Mlt::Producer(MLT.profile(), resource.toUtf8().constData()));
        if (producer->is_valid()) {
            producer->set(kShotcutProducerProperty, "avformat");
            producer->set("warp_pitch", keepPitch ? 1 : 0);
        }
    }
    if (!producer->is_valid()) {
        error = QStringLiteral("Shotcut cannot change the speed of %1.").arg(path);
        return nullptr;
    }
    return producer;
}

/// Plays a timeline clip of a file at \a speed, as the Speed field of its Properties does
/// (AvformatProducerWidget::recreateProducer and TimelineDock::onProducerChanged): the same
/// part of the file, in frames of the new speed, with the filters moved to fit. Without
/// ripple a slower clip only grows into the gap after it; cutShort says how much it lost.
bool changeClipSpeed(
    int track, int clip, double speed, bool keepPitch, bool ripple, int &cutShort, QString &error)
{
    cutShort = 0;
    const auto index = clipModelIndex(track, clip);
    if (index.data(MultitrackModel::IsBlankRole).toBool()
        || index.data(MultitrackModel::IsTransitionRole).toBool()) {
        error = QStringLiteral("That is not a clip of a file.");
        return false;
    }
    auto info = multitrack()->getClipInfo(track, clip);
    if (!info || !info->producer || !info->producer->is_valid()) {
        error = QStringLiteral("Shotcut could not read the clip.");
        return false;
    }
    Mlt::Producer *before = info->producer;
    const auto service = QString::fromUtf8(before->get("mlt_service"));
    if (MLT.isImageProducer(before)
        || !(service.startsWith(QLatin1String("avformat")) || service == QLatin1String("timewarp")
             || QString::fromUtf8(before->get(kShotcutProducerProperty))
                    == QLatin1String("avformat"))) {
        error = QStringLiteral("Only clips of video and audio files have a speed; give images, "
                               "texts and colors another duration with trim_clip.");
        return false;
    }
    if (before->get_double("warp_speed") < 0.0) {
        error = QStringLiteral("The clip plays backwards; change it in its Properties.");
        return false;
    }
    const double oldSpeed = Util::GetSpeedFromProducer(before);
    auto after
        = speedProducer(Util::GetFilenameFromProducer(before, false), speed, keepPitch, error);
    if (!after)
        return false;
    Util::passProducerProperties(before, after.get());
    if (!qFuzzyCompare(speed, 1.0))
        after->set("warp_pitch", keepPitch ? 1 : 0);
    Util::updateCaption(after.get());
    Mlt::Controller::copyFilters(*before, *after, false, MLT.FILTER_INDEX_ALL);
    const double ratio = oldSpeed / speed;
    const int length = qMax(1, int(std::lround(before->get_length() * ratio)));
    const int in = qMin(int(std::lround(info->frame_in * ratio)), length - 1);
    int out = qMin(int(std::lround(info->frame_out * ratio)), length - 1);
    const auto requestedOut = out;
    if (!ripple && clip + 1 < clipCountOf(track)) {
        const auto next = clipModelIndex(track, clip + 1);
        int room = info->frame_count;
        if (next.data(MultitrackModel::IsBlankRole).toBool())
            room += next.data(MultitrackModel::DurationRole).toInt();
        out = qMin(out, in + room - 1);
    }
    cutShort = requestedOut - out;
    after->set("length", after->frames_to_time(length, mlt_time_clock));
    after->set_in_and_out(in, out);
    MLT.adjustClipFilters(*after,
                          info->frame_in,
                          info->frame_out,
                          in - info->frame_in,
                          info->frame_out - out,
                          0);
    showProjectInPlayer();
    timeline()->setSelection();
    auto command = new Timeline::UpdateCommand(*timeline(), track, clip, info->start);
    command->setXmlAfter(MLT.XML(after.get()));
    command->setRipple(ripple);
    command->setRippleAllTracks(false);
    MAIN.undoStack()->push(command);
    return true;
}

/// The keyframes of transition.rect that keep the subject of \a resource in a window of
/// \a window (0 to 1 of the picture's width) over the parts \a ranges (frames) of it, for
/// reframe_vertical. \a rectFor gives the rectangle for a center; \a filterIn and
/// \a filterOut get the frames the filter covers (the keyframes count from filterIn).
/// Returns an empty string when the file cannot be read.
QString followSubject(const QString &resource,
                      QList<QPair<int, int>> ranges,
                      double window,
                      const std::function<QString(double)> &rectFor,
                      int &filterIn,
                      int &filterOut)
{
    Mlt::Producer producer(MLT.profile(), resource.toUtf8().constData());
    if (!producer.is_valid() || ranges.isEmpty())
        return QString();
    std::sort(ranges.begin(), ranges.end());
    filterIn = ranges.first().first;
    filterOut = filterIn;
    for (const auto &range : ranges)
        filterOut = qMax(filterOut, range.second);
    // Small pictures are enough to find a subject, and quick to make.
    constexpr int kWidth = 192, kHeight = 108;
    auto picture = [&](int position) { return MLT.image(producer, position, kWidth, kHeight); };
    const double fps = MLT.profile().fps();
    QStringList keyframes;
    auto keyframe = [&](int position, bool hold, double center) {
        keyframes << QStringLiteral("%1%2%3")
                         .arg(position - filterIn)
                         .arg(hold ? QStringLiteral("|=") : QStringLiteral("="))
                         .arg(rectFor(center));
    };
    for (const auto &range : ranges) {
        const int length = range.second - range.first + 1;
        // Twice a second, at most 200 pictures per part.
        const int step = qMax(qMax(1, qRound(fps / 2.0)), length / 200 + 1);
        QList<int> positions;
        for (int position = range.first; position <= range.second; position += step)
            positions << position;
        if (positions.last() != range.second)
            positions << range.second;
        QList<QImage> frames;
        for (const int position : positions)
            frames << picture(position);
        const auto path = Framing::follow(frames, window, step / fps);
        for (int i = 0; i < positions.size(); ++i) {
            const double center = path.centers.at(i);
            const bool cutNext = i + 1 < positions.size() && path.cuts.at(i + 1);
            // Leave out a keyframe that only repeats its neighbours.
            if (i > 0 && i + 1 < positions.size() && !cutNext && !path.cuts.at(i)
                && qFuzzyCompare(center, path.centers.at(i - 1))
                && qFuzzyCompare(center, path.centers.at(i + 1)))
                continue;
            keyframe(positions.at(i), false, center);
            if (!cutNext)
                continue;
            // The frame of the cut, between two pictures: the window jumps there.
            int before = positions.at(i), after = positions.at(i + 1);
            QImage last = frames.at(i);
            while (after - before > 1) {
                const int middle = (before + after) / 2;
                const auto image = picture(middle);
                if (Framing::isCut(image, last)) {
                    after = middle;
                } else {
                    before = middle;
                    last = image;
                }
            }
            if (before > positions.at(i))
                keyframe(before, true, center);
            else
                keyframes.last().replace(QLatin1String("="), QLatin1String("|="));
            if (after < positions.at(i + 1))
                keyframe(after, false, path.centers.at(i + 1));
        }
    }
    return keyframes.join(QLatin1Char(';'));
}

/// Puts \a rect (Shotcut's "x%/y%:w%xh%", keyframes allowed) in the Size, Position & Rotate
/// filter of a clip, adding the filter when the clip has none. The picture keeps its shape
/// inside the rectangle (fill). Returns the filter's row, or -1 with error.
int setClipFrame(int track, int clip, const QString &rect, QString &error)
{
    const QJsonObject parameters{{"transition.rect", rect},
                                 {"transition.fill", 1},
                                 {"transition.distort", 0},
                                 {"transition.valign", "middle"},
                                 {"transition.halign", "center"}};
    int row = clipFilterRow(track, clip, QStringLiteral("affineSizePosition"));
    if (row < 0)
        return addClipFilter(track, clip, QStringLiteral("affineSizePosition"), parameters, error);
    selectFilter(row);
    QmlFilter *filter = filters()->currentFilter();
    if (!filter || !filter->service().is_valid()) {
        error = QStringLiteral("Could not edit the Size, Position & Rotate filter.");
        return -1;
    }
    if (!setFilterParameters(filter, filters()->attachedModel()->name(row), parameters, error))
        return -1;
    return row;
}

/// A rectangle in percent of the frame, as Shotcut writes it.
QString percentRect(double x, double y, double width, double height)
{
    auto number = [](double value) { return QString::number(round3(value), 'f', 3); };
    return QStringLiteral("%1%/%2%:%3%x%4%").arg(number(x), number(y), number(width), number(height));
}

EditPlan::Context planContext()
{
    EditPlan::Context context;
    context.fps = framesPerSecond();
    context.width = MLT.profile().width();
    context.height = MLT.profile().height();
    for (int track = 0; track < trackCount(); ++track) {
        context.trackCodes << trackCode(track);
        const int end = multitrack()->index(track).data(MultitrackModel::DurationRole).toInt();
        context.trackEnds << end;
        int lastClip = 0;
        for (int clip = clipCountOf(track) - 1; clip >= 0; --clip) {
            const auto index = clipModelIndex(track, clip);
            if (index.data(MultitrackModel::IsBlankRole).toBool())
                continue;
            if (!index.data(MultitrackModel::IsTransitionRole).toBool()
                && QFileInfo(clipResource(index)).isFile()
                && index.data(MultitrackModel::StartRole).toInt()
                           + index.data(MultitrackModel::DurationRole).toInt()
                       == end
                && index.data(MultitrackModel::FadeOutRole).toInt() == 0)
                lastClip = index.data(MultitrackModel::DurationRole).toInt();
            break;
        }
        context.trackLastClips << lastClip;
        context.timelineHasClips = context.timelineHasClips || realClipCount(track) > 0;
    }
    context.resolveMedia = planMediaPath;
    context.probe = [](const QString &path, EditPlan::MediaInfo &info, QString &error) {
        auto producer = openMedia(path, error);
        if (!producer)
            return false;
        info.still = MLT.isImageProducer(producer.get());
        info.length = producer->get_length();
        return info.length > 0;
    };
    context.hasFilter = [](const QString &id) { return filters()->metadata(id) != nullptr; };
    context.textStyles = textStyleIds();
    for (const auto &profile : kExportProfiles)
        context.exportProfiles << QString::fromLatin1(profile.id);
    return context;
}

/// Puts one clip of a plan on the timeline. Returns its clip index, or -1 with error.
int placePlanClip(int track, const EditPlan::Item &item, QString &error)
{
    auto producer = openMedia(item.path, error);
    if (!producer)
        return -1;
    if (item.still && producer->get_length() <= item.out)
        producer->set("length", item.out + 1);
    producer->set_in_and_out(item.in, item.out);
    if (!item.still && !qFuzzyCompare(item.speed, 1.0)) {
        // in and out are times of the file; the timewarp producer counts frames of the
        // new speed, and the plan already worked out how long the clip lasts.
        auto warped = speedProducer(QFileInfo(item.path).absoluteFilePath(),
                                    item.speed,
                                    item.keepPitch,
                                    error);
        if (!warped) {
            error = QStringLiteral("%1: %2").arg(item.where, error);
            return -1;
        }
        Util::passProducerProperties(producer.get(), warped.get());
        warped->set("warp_pitch", item.keepPitch ? 1 : 0);
        warped->set(kShotcutSkipConvertProperty, 1);
        Util::updateCaption(warped.get());
        const int length = warped->get_length();
        int in = qMin(qRound(item.in / item.speed), qMax(0, length - item.length));
        warped->set_in_and_out(in, qMin(in + item.length, length) - 1);
        producer = std::move(warped);
    }
    // A crossfade moves the clip left over the previous one.
    const int position = item.start + item.crossfade;
    timeline()->overwrite(track, position, MLT.XML(producer.get()), false);
    int clip = clipStartingAt(track, position);
    if (clip < 0) {
        error = QStringLiteral("%1: Shotcut could not place the clip.").arg(item.where);
        return -1;
    }
    if (item.crossfade > 0) {
        if (!multitrack()->addTransitionValid(track, track, clip, item.start, true)) {
            error = QStringLiteral("%1: Shotcut cannot add the crossfade here.").arg(item.where);
            return -1;
        }
        auto command
            = new Timeline::AddTransitionCommand(*timeline(), track, clip, item.start, true);
        MAIN.undoStack()->push(command);
        clip = command->getTransitionIndex() + 1;
    }
    if (item.fadeIn > 0)
        timeline()->fadeIn(track, clip, item.fadeIn);
    if (item.fadeOut > 0)
        timeline()->fadeOut(track, clip, item.fadeOut);
    auto addFilter = [&](const QString &id, const QJsonObject &parameters) {
        if (addClipFilter(track, clip, id, parameters, error) >= 0)
            return true;
        error = QStringLiteral("%1: %2").arg(item.where, error);
        return false;
    };
    if (item.hasVolume && !addFilter(QStringLiteral("audioGain"), {{"level", item.volumeDb}}))
        return -1;
    if (item.hasLoudness
        && !addFilter(QStringLiteral("dynamic_loudness"), {{"target_loudness", item.loudnessLufs}}))
        return -1;
    for (const auto &filter : item.filters) {
        if (!addFilter(filter.id, filter.params))
            return -1;
    }
    return clip;
}

/// Makes the tracks of the timeline match a plan: in replace mode it empties the timeline
/// and leaves exactly the plan's tracks; in add mode it adds the new ones.
bool preparePlanTracks(const EditPlan::Plan &plan, QString &error)
{
    const bool replace = plan.mode == QLatin1String("replace");
    for (int track = 0; track < trackCount(); ++track) {
        bool used = replace;
        for (const auto &planTrack : plan.tracks)
            used = used || (planTrack.existing && planTrack.code == trackCode(track));
        if (used && timeline()->isTrackLocked(track)) {
            error = QStringLiteral("Track %1 is locked: unlock it with set_track first.")
                        .arg(trackCode(track));
            return false;
        }
    }
    int videos = 0, audios = 0;
    for (const auto &planTrack : plan.tracks) {
        if (planTrack.existing)
            continue;
        if (planTrack.type == QLatin1String("audio"))
            ++audios;
        else
            ++videos;
    }
    if (replace) {
        auto markers = timeline()->markersModel();
        for (int i = markers->getMarkers().size() - 1; i >= 0; --i)
            markers->remove(i);
        for (int track = 0; track < trackCount(); ++track) {
            for (int clip = clipCountOf(track) - 1; clip >= 0; --clip) {
                if (!isBlank(track, clip))
                    timeline()->remove(track, clip, true);
            }
        }
        if (trackCount() == 0)
            timeline()->addVideoTrack();
        // A timeline keeps one video track even when the plan only has audio.
        const int wantedVideos = qMax(1, videos);
        while (videoTrackCount() < wantedVideos)
            timeline()->addVideoTrack();
        while (trackCount() - videoTrackCount() < audios)
            timeline()->addAudioTrack();
        while (videoTrackCount() > wantedVideos) {
            timeline()->setCurrentTrack(0);
            timeline()->removeTrack();
        }
        while (trackCount() - videoTrackCount() > audios) {
            timeline()->setCurrentTrack(trackCount() - 1);
            timeline()->removeTrack();
        }
    } else {
        if (trackCount() == 0 && videos + audios > 0) {
            timeline()->addVideoTrack();
            // An empty timeline gets V1 (and maybe A1): the plan's first tracks use them.
            videos = qMax(0, videos - videoTrackCount());
            audios = qMax(0, audios - (trackCount() - videoTrackCount()));
        }
        for (int i = 0; i < videos; ++i)
            timeline()->addVideoTrack();
        for (int i = 0; i < audios; ++i)
            timeline()->addAudioTrack();
    }
    for (const auto &planTrack : plan.tracks) {
        int track = -1;
        if (!resolveTrack(planTrack.code, track, error)) {
            error = QStringLiteral("%1: %2").arg(planTrack.where, error);
            return false;
        }
        const auto index = multitrack()->index(track);
        auto name = planTrack.name;
        if (name.isEmpty() && replace)
            name = planTrack.code;
        if (!name.isEmpty() && index.data(MultitrackModel::NameRole).toString() != name)
            timeline()->setTrackName(track, name);
        const bool muted = planTrack.hasMuted ? planTrack.muted : false;
        if ((replace || planTrack.hasMuted)
            && index.data(MultitrackModel::IsMuteRole).toBool() != muted)
            timeline()->toggleTrackMute(track);
        const bool hidden = planTrack.hasHidden ? planTrack.hidden : false;
        if (planTrack.type != QLatin1String("audio") && (replace || planTrack.hasHidden)
            && index.data(MultitrackModel::IsHiddenRole).toBool() != hidden)
            timeline()->toggleTrackHidden(track);
    }
    return true;
}

bool applyPlan(const EditPlan::Plan &plan, QString &error)
{
    showProjectInPlayer();
    if (!preparePlanTracks(plan, error))
        return false;
    for (const auto &planTrack : plan.tracks) {
        int track = -1;
        if (!resolveTrack(planTrack.code, track, error))
            return false;
        for (const auto &item : planTrack.items) {
            if (item.isText) {
                if (placeTitle(track,
                               item.start,
                               item.length,
                               item.text,
                               item.position,
                               item.color.isEmpty() ? QColor() : QColor(item.color),
                               item.hasBackground ? int(item.background) : -1,
                               item.style,
                               error)
                    < 0) {
                    error = QStringLiteral("%1: %2").arg(item.where, error);
                    return false;
                }
            } else if (placePlanClip(track, item, error) < 0) {
                return false;
            }
        }
    }
    auto markers = timeline()->markersModel();
    for (const auto &planMarker : plan.markers) {
        Markers::Marker marker;
        marker.text = planMarker.text;
        marker.start = planMarker.start;
        marker.end = planMarker.end;
        marker.color = planMarker.color.isEmpty() ? Settings.markerColor()
                                                  : QColor(planMarker.color);
        markers->append(marker);
    }
    if (timeline()->position() < 0 && multitrack()->tractor())
        MAIN.openCut(new Mlt::Producer(*multitrack()->tractor()));
    timeline()->setSelection();
    return true;
}

/// A color of Text: Simple (#AARRGGBB) as the plan writes it (#RRGGBB when opaque).
QString planColor(const QString &mltColor)
{
    const QColor color(mltColor);
    if (!color.isValid())
        return QStringLiteral("#FFFFFF");
    return color.alpha() == 255 ? color.name(QColor::HexRgb).toUpper()
                                : color.name(QColor::HexArgb).toUpper();
}

/// The current project as an EditPlan v1 (export_edit_plan).
QJsonObject projectPlan(QStringList &warnings)
{
    const double fps = framesPerSecond();
    auto seconds = [fps](int frames) { return round3(frames / fps); };
    QJsonObject media;
    QJsonArray tracks;
    QList<int> order;
    for (int track = videoTrackCount() - 1; track >= 0; --track)
        order << track; // V1, V2...
    for (int track = videoTrackCount(); track < trackCount(); ++track)
        order << track; // A1, A2...
    for (const int track : order) {
        const auto trackIndex = multitrack()->index(track);
        const bool audio = trackIndex.data(MultitrackModel::IsAudioRole).toBool();
        const auto code = trackCode(track);
        QJsonArray items;
        int cursor = 0;    // where the next clip goes without start
        int crossfade = 0; // of the transition just read
        double previousSpeed = 1.0;
        bool onlyTexts = true;
        for (int clip = 0; clip < clipCountOf(track); ++clip) {
            const auto index = clipModelIndex(track, clip);
            if (index.data(MultitrackModel::IsBlankRole).toBool())
                continue;
            const int start = index.data(MultitrackModel::StartRole).toInt();
            const int duration = index.data(MultitrackModel::DurationRole).toInt();
            const auto where = QStringLiteral("%1 clip %2").arg(code).arg(clip);
            if (index.data(MultitrackModel::IsTransitionRole).toBool()) {
                // The clips on each side lost the frames of the crossfade.
                if (items.isEmpty()) {
                    warnings << QStringLiteral(
                                    "%1: a transition without a clip before it is left out.")
                                    .arg(where);
                    continue;
                }
                auto previous = items.last().toObject();
                // in and out are times of the file: a clip at another speed uses more or less.
                previous["out"] = round3(previous.value("out").toDouble()
                                         + seconds(duration) * previousSpeed);
                items.replace(items.size() - 1, previous);
                crossfade = duration;
                cursor = start + duration;
                continue;
            }
            auto info = multitrack()->getClipInfo(track, clip);
            if (!info || !info->producer)
                continue;
            const auto service = QString::fromUtf8(info->producer->parent().get("mlt_service"));
            const auto resource = clipResource(index);
            QJsonObject item;
            QJsonArray clipFilters;
            QString text;
            QJsonObject textItem;
            for (int i = 0; i < info->producer->filter_count(); ++i) {
                std::unique_ptr<Mlt::Filter> filter(info->producer->filter(i));
                if (!filter || !filter->is_valid() || filter->get_int("_loader"))
                    continue;
                // Identified like the Filters panel does (not every filter has an id property).
                auto meta = filters()->metadataForService(filter.get());
                if (!meta || meta->isHidden())
                    continue;
                const auto id = meta->uniqueId();
                if (id.startsWith(QLatin1String("fadeIn"))
                    || id.startsWith(QLatin1String("fadeOut")))
                    continue;
                if (id == QLatin1String("dynamicText") && service == QLatin1String("color")
                    && text.isEmpty()) {
                    text = QString::fromUtf8(filter->get("argument"));
                    QString position = QStringLiteral("center");
                    const auto geometry = QString::fromUtf8(filter->get("geometry"));
                    for (const auto &place : kTitlePlaces) {
                        if (geometry == QLatin1String(place.geometry))
                            position = QString::fromLatin1(place.position);
                    }
                    textItem = QJsonObject{{"text", text},
                                           {"position", position},
                                           {"color",
                                            planColor(QString::fromUtf8(filter->get("fgcolour")))}};
                    if (QColor(QString::fromUtf8(filter->get("bgcolour"))).alpha() > 0)
                        textItem["background"] = true;
                    const auto style = QString::fromUtf8(filter->get("shotcut:aiStyle"));
                    if (textStyle(style))
                        textItem["style"] = style;
                    continue;
                }
                if (id == QLatin1String("audioGain")) {
                    item["volume_db"] = round3(filter->get_double("level"));
                    continue;
                }
                if (id == QLatin1String("dynamic_loudness")) {
                    item["loudness_lufs"] = round3(filter->get_double("target_loudness"));
                    continue;
                }
                QJsonObject params;
                for (int p = 0; p < filter->count(); ++p) {
                    const auto name = QString::fromUtf8(filter->get_name(p));
                    const char *value = filter->get(p);
                    if (!name.isEmpty() && value && !isInternalProperty(name))
                        params[name] = QString::fromUtf8(value);
                }
                clipFilters.append(QJsonObject{{"id", id}, {"params", params}});
            }
            if (!textItem.isEmpty()) {
                textItem["start"] = seconds(start);
                textItem["duration"] = seconds(duration);
                items.append(textItem);
                cursor = start + duration;
                crossfade = 0;
                continue;
            }
            if (resource.isEmpty() || !QFileInfo(resource).isFile()) {
                warnings << QStringLiteral(
                                "%1 (%2) is not a media file: EditPlan v1 leaves it out.")
                                .arg(where, index.data(MultitrackModel::NameRole).toString());
                crossfade = 0;
                cursor = start + duration;
                continue;
            }
            onlyTexts = false;
            const auto key = mediaRef(resource);
            media[key] = QJsonObject{{"path", QDir::toNativeSeparators(resource)}};
            const int in = index.data(MultitrackModel::InPointRole).toInt() - crossfade;
            const int out = index.data(MultitrackModel::OutPointRole).toInt();
            double speed = index.data(MultitrackModel::SpeedRole).toDouble();
            if (speed < 0.0)
                warnings << QStringLiteral("%1 plays backwards: EditPlan v1 keeps its speed "
                                           "but not the direction.")
                                .arg(where);
            speed = speed == 0.0 ? 1.0 : std::abs(speed);
            item["media"] = key;
            // The in and out of a clip at another speed count frames of that speed.
            item["in"] = round3(seconds(in) * speed);
            item["out"] = round3(seconds(out + 1) * speed);
            if (!qFuzzyCompare(speed, 1.0)) {
                item["speed"] = round3(speed);
                if (!info->producer->get_int("warp_pitch"))
                    item["keep_pitch"] = false;
            }
            if (crossfade > 0)
                item["transition_in"] = QJsonObject{{"type", "crossfade"},
                                                    {"duration", seconds(crossfade)}};
            else if (start != cursor)
                item["start"] = seconds(start);
            const int fadeIn = index.data(MultitrackModel::FadeInRole).toInt();
            if (fadeIn > 0)
                item["fade_in"] = seconds(fadeIn);
            const int fadeOut = index.data(MultitrackModel::FadeOutRole).toInt();
            if (fadeOut > 0)
                item["fade_out"] = seconds(fadeOut);
            if (!clipFilters.isEmpty())
                item["filters"] = clipFilters;
            items.append(item);
            cursor = start + duration;
            crossfade = 0;
            previousSpeed = speed;
        }
        QJsonObject json{{"type",
                          audio ? "audio" : (onlyTexts && !items.isEmpty() ? "text" : "video")},
                         {"items", items}};
        const auto name = trackIndex.data(MultitrackModel::NameRole).toString();
        if (!name.isEmpty() && name != code)
            json["name"] = name;
        if (trackIndex.data(MultitrackModel::IsMuteRole).toBool())
            json["muted"] = true;
        if (!audio && trackIndex.data(MultitrackModel::IsHiddenRole).toBool())
            json["hidden"] = true;
        tracks.append(json);
    }
    QJsonArray markers;
    for (const auto &marker : timeline()->markersModel()->getMarkers()) {
        QJsonObject json{{"time", seconds(marker.start)}};
        if (marker.end != marker.start)
            json["end"] = seconds(marker.end);
        if (!marker.text.isEmpty())
            json["text"] = marker.text;
        json["color"] = marker.color.name().toUpper();
        markers.append(json);
    }
    QJsonObject plan{{"version", EditPlan::kVersion},
                     {"mode", "replace"},
                     {"project",
                      QJsonObject{{"width", MLT.profile().width()},
                                  {"height", MLT.profile().height()},
                                  {"fps", round3(fps)}}},
                     {"media", media},
                     {"tracks", tracks}};
    if (!markers.isEmpty())
        plan["markers"] = markers;
    return plan;
}

/// The last part of every step of the AI. Shotcut keeps a new filter with a "new" mark for
/// its Filters panel, which then gives it its default values; the mark goes away when the
/// panel first shows the filter. Redo adds the filters again with the mark, and the panel
/// would then put back the defaults over the values of the AI: redo takes the marks away.
class ClearNewFilterMarksCommand : public QUndoCommand
{
public:
    void redo() override
    {
        if (m_first) {
            m_first = false;
            return;
        }
        for (int track = 0; track < trackCount(); ++track) {
            for (int clip = 0; clip < clipCountOf(track); ++clip) {
                auto info = multitrack()->getClipInfo(track, clip);
                if (!info)
                    continue;
                for (auto producer : {info->producer, info->cut}) {
                    if (!producer || !producer->is_valid())
                        continue;
                    for (int i = 0; i < producer->filter_count(); ++i) {
                        std::unique_ptr<Mlt::Filter> filter(producer->filter(i));
                        if (filter && filter->get_int(kNewFilterProperty))
                            filter->clear(kNewFilterProperty);
                    }
                }
            }
        }
    }
    void undo() override {}

private:
    bool m_first{true};
};

} // namespace

AiTools::AiTools(QObject *parent)
    : QObject(parent)
{}

QString AiTools::refusal()
{
    // A modal dialog runs its own event loop, which still delivers the calls of the AI, in
    // the middle of whatever opened it (for example of opening a project).
    if (const auto dialog = QApplication::activeModalWidget()) {
        QString text = dialog->windowTitle();
        if (const auto box = qobject_cast<const QMessageBox *>(dialog))
            text += ": " + QTextDocumentFragment::fromHtml(box->text()).toPlainText();
        return QStringLiteral("Nothing was done: Shotcut AI has a dialog open and waits for the "
                              "user (\"%1\"). Ask the user to answer it, then try again.")
            .arg(text.simplified());
    }
    if (MAIN.isClosing())
        return QStringLiteral("Nothing was done: Shotcut AI is closing or restarting. Try again "
                              "when it is open.");
    if (MAIN.isStarting())
        return QStringLiteral("Nothing was done: Shotcut AI is still starting. Try again in a few "
                              "seconds.");
    return QString();
}

Mcp::ToolResult AiTools::run(const std::function<Mcp::ToolResult()> &body)
{
    if (m_busy)
        return failure(QStringLiteral(
            "Shotcut AI is busy with another request, probably waiting for a dialog in the "
            "application. Try again after the user closes it."));
    QScopedValueRollback<bool> busy(m_busy, true);
    QJsonObject media;
    QScopedValueRollback<QJsonObject *> table(answerMedia, &media);
    auto result = body();
    if (!result.isError && !media.isEmpty())
        result.data.insert("media", media);
    return result;
}

Mcp::ToolResult AiTools::edit(const QString &title,
                              const std::function<Mcp::ToolResult()> &body,
                              bool rollbackOnError)
{
    return run([&]() {
        auto stack = MAIN.undoStack();
        const auto text = tr("AI: %1").arg(title);
        stack->beginMacro(text);
        auto result = body();
        const auto open = stack->count() > 0 ? stack->command(stack->count() - 1) : nullptr;
        if (open && open->text() == text && open->childCount() > 0
            && !(rollbackOnError && result.isError))
            stack->push(new ClearNewFilterMarksCommand);
        stack->endMacro();
        // Drop the step when nothing changed.
        const int index = stack->index();
        const QUndoCommand *step = nullptr;
        if (index > 0) {
            auto command = const_cast<QUndoCommand *>(stack->command(index - 1));
            if (command && command->text() == text
                && (command->childCount() == 0 || (rollbackOnError && result.isError))) {
                // QUndoStack drops an obsolete command without undoing it: undo the
                // changes of a failed step first.
                if (command->childCount() > 0)
                    command->undo();
                command->setObsolete(true);
                stack->undo();
            } else if (command && command->text() == text) {
                step = command;
            }
        }
        if (!result.isError) {
            // Long enough to read, and say how to go back.
            MAIN.showStatusMessage(tr("%1 (Ctrl+Z to undo)").arg(text), 6);
        }
        if (step)
            emit stepDone(step);
        return result;
    });
}

void AiTools::registerTools(Mcp::Server &server)
{
    server.setGuard(&AiTools::refusal);

    auto add = [&server](const char *name,
                         const QString &title,
                         const QString &description,
                         const char *inputSchema,
                         const QJsonObject &annotations,
                         std::function<Mcp::ToolResult(const QJsonObject &)> handler) {
        Mcp::Tool tool;
        tool.name = QString::fromLatin1(name);
        tool.title = title;
        tool.description = description;
        tool.inputSchema = schema(inputSchema);
        tool.annotations = annotations;
        tool.handler = std::move(handler);
        server.addTool(tool);
    };

    // --- State -------------------------------------------------------------------------

    add("get_state",
        "Get state",
        "The state of Shotcut AI: project file and whether it has unsaved changes, video "
        "profile (size, fps), player (project or source clip, playing, position, duration), "
        "timeline summary and selection, playlist size and what undo/redo would do. Call it "
        "first.",
        R"json({"type": "object", "properties": {}, "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &) {
            return run([]() { return Mcp::ToolResult::success(stateJson()); });
        });

    add("get_timeline",
        "Get timeline",
        "The tracks of the timeline from top to bottom (index, code such as V1 or A1, name, "
        "type, muted, hidden, locked) with their clips (index within the track, start, end, "
        "duration, in and out points in seconds, media id, fades, whether it has filters, "
        "uuid), the playhead and the selection. Each clip refers to its file by a media id "
        "(m1, m2...); the \"media\" table of the answer gives the path of each id once. A "
        "clip has a name only when it differs from its file name. Gaps are left out unless "
        "include_gaps is true, so clip indices can skip numbers.",
        R"json({"type": "object",
                "properties": {
                  "include_gaps": {"type": "boolean",
                    "description": "Also list the gaps (blank items) between clips."},
                  "track": {"type": ["integer", "string"],
                    "description": "Only this track (index or code such as V1)."},
                  "detail": {"type": "string", "enum": ["compact", "full"],
                    "description": "full adds frame numbers and every clip name (default compact)."}},
                "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                int track = -1;
                if (arguments.contains("track")) {
                    QString error;
                    if (!resolveTrack(arguments.value("track"), track, error))
                        return failure(error);
                }
                return Mcp::ToolResult::success(
                    timelineJson(arguments.value("include_gaps").toBool(),
                                 arguments.value("detail").toString() == QLatin1String("full"),
                                 track));
            });
        });

    add("get_playlist",
        "Get playlist",
        "The media in the playlist (the Media panel): index, media id, type (video, image, "
        "audio, other), duration and in/out points in seconds; the \"media\" table of the "
        "answer gives the path of each id. Use the index as playlist_index, or the id as "
        "media, in append_clip, insert_clip or overwrite_clip.",
        R"json({"type": "object",
                "properties": {
                  "detail": {"type": "string", "enum": ["compact", "full"],
                    "description": "full adds every item name (default compact)."}},
                "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                const bool full = arguments.value("detail").toString() == QLatin1String("full");
                QJsonArray items;
                for (int row = 0; row < playlistCount(); ++row)
                    items.append(playlistItemJson(row, full));
                return Mcp::ToolResult::success(QJsonObject{{"items", items}});
            });
        });

    add("get_frame",
        "Get video frame",
        "Returns an image of the video: without position, the frame that the viewer shows "
        "now; with position, the frame at that time of what the viewer plays (the project "
        "or the source clip), without moving the playhead. Use it to check the result of an "
        "edit.",
        R"json({"type": "object",
                "properties": {
                  "position": {"type": ["number", "string"],
                    "description": "Seconds or timecode; default: the frame shown now."},
                  "width": {"type": "integer", "minimum": 64, "maximum": 1920,
                    "description": "Image width in pixels (default 640)."}},
                "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                if (!MLT.producer() || !MLT.producer()->is_valid())
                    return failure(QStringLiteral("Nothing is open in the viewer."));
                const int width = arguments.value("width").toInt(640);
                QImage image;
                int position = MAIN.player()->position();
                QString origin = QStringLiteral("viewer");
                const bool atPosition = arguments.contains("position")
                                        && !arguments.value("position").isNull();
                if (atPosition) {
                    QString error;
                    if (!parseTime(arguments.value("position"), position, error))
                        return failure(error);
                } else if (auto videoWidget = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget())) {
                    if (MLT.producer()->get_speed() != 0.0) {
                        // Playing: the frame on screen now.
                        image = videoWidget->image();
                        position = qMax(0, videoWidget->imagePosition());
                    } else {
                        // Right after a seek the player still reports, and the viewer still
                        // shows, the previous frame: wait for the frame that the seek asked
                        // for, else render it below.
                        position = MLT.producer()->position();
                        // A source clip's frames may count from the start of its file.
                        const int absolute = position + MLT.producer()->get_in();
                        auto shown = [&]() {
                            const int frame = videoWidget->imagePosition();
                            return frame == position || frame == absolute;
                        };
                        QElapsedTimer waited;
                        waited.start();
                        while (!shown() && waited.elapsed() < 700)
                            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                        if (shown())
                            image = videoWidget->image();
                    }
                }
                if (image.isNull()) {
                    // Render a copy, so that the player and the playhead do not move.
                    Mlt::Producer copy(MLT.profile(),
                                       "xml-string",
                                       MLT.XML(MLT.producer()).toUtf8().constData());
                    if (!copy.is_valid())
                        return failure(QStringLiteral("Could not render the video."));
                    position = qBound(0, position, qMax(0, copy.get_length() - 1));
                    const double aspect = MLT.profile().dar() > 0.0 ? MLT.profile().dar()
                                                                    : 16.0 / 9.0;
                    image = MLT.image(copy, position, width, qRound(width / aspect / 2.0) * 2);
                    origin = QStringLiteral("render");
                }
                if (image.isNull())
                    return failure(QStringLiteral("Could not get a frame."));
                if (image.width() > width)
                    image = image.scaledToWidth(width, Qt::SmoothTransformation);
                QByteArray bytes;
                QBuffer buffer(&bytes);
                buffer.open(QIODevice::WriteOnly);
                QString mimeType = QStringLiteral("image/jpeg");
                if (!image.convertToFormat(QImage::Format_RGB888).save(&buffer, "JPG", 85)) {
                    bytes.clear();
                    buffer.seek(0);
                    image.save(&buffer, "PNG");
                    mimeType = QStringLiteral("image/png");
                }
                auto result = Mcp::ToolResult::success(QJsonObject{{"position", timeJson(position)},
                                                                   {"width", image.width()},
                                                                   {"height", image.height()},
                                                                   {"from", origin}});
                result.extraContent.append(
                    QJsonObject{{"type", "image"},
                                {"data", QString::fromLatin1(bytes.toBase64())},
                                {"mimeType", mimeType}});
                return result;
            });
        });

    add("list_actions",
        "List actions",
        "The named actions of Shotcut (menus, toolbars and shortcuts) that run_action can "
        "trigger: name, label such as \"Timeline > Split At Playhead\", enabled, checked "
        "state and shortcut. Filter them with query, for example \"split\", \"marker\" or "
        "\"zoom\".",
        R"json({"type": "object",
                "properties": {"query": {"type": "string",
                    "description": "Case-insensitive text to find in the name or label."}},
                "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                const auto query = arguments.value("query").toString().trimmed();
                auto names = Actions.keys();
                std::sort(names.begin(), names.end());
                QJsonArray list;
                for (const auto &name : names) {
                    QAction *action = Actions[name];
                    if (!action || isBlockedAction(name, action))
                        continue;
                    if (!query.isEmpty() && !name.contains(query, Qt::CaseInsensitive)
                        && !actionLabel(action).contains(query, Qt::CaseInsensitive))
                        continue;
                    list.append(actionJson(name, action));
                }
                return Mcp::ToolResult::success(
                    QJsonObject{{"actions", list}, {"count", list.size()}});
            });
        });

    add("list_filters",
        "List filters",
        "The video and audio filters that add_filter can attach: id, name and type. Filter "
        "them with query (for example \"blur\", \"brightness\", \"text\" or \"volume\") and "
        "type.",
        R"json({"type": "object",
                "properties": {
                  "query": {"type": "string",
                    "description": "Case-insensitive text to find in the name, id or keywords."},
                  "type": {"type": "string", "enum": ["video", "audio"]}},
                "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                const auto query = arguments.value("query").toString().trimmed();
                const auto type = arguments.value("type").toString();
                auto model = filters()->metadataModel();
                QJsonArray list;
                for (int i = 0; i < model->sourceRowCount(); ++i) {
                    QmlMetadata *meta = model->getFromSource(i);
                    if (!meta || meta->isHidden() || meta->isDeprecated())
                        continue;
                    if (meta->type() != QmlMetadata::Filter && meta->type() != QmlMetadata::Link
                        && meta->type() != QmlMetadata::FilterSet)
                        continue;
                    if (meta->needsGPU() && !Settings.playerGPU())
                        continue;
                    const auto kind = meta->isAudio() ? QStringLiteral("audio")
                                                      : QStringLiteral("video");
                    if (!type.isEmpty() && type != kind)
                        continue;
                    const auto keywords = meta->property("keywords").toString();
                    if (!query.isEmpty() && !meta->name().contains(query, Qt::CaseInsensitive)
                        && !meta->uniqueId().contains(query, Qt::CaseInsensitive)
                        && !keywords.contains(query, Qt::CaseInsensitive))
                        continue;
                    QJsonObject filter{{"id", meta->uniqueId()},
                                       {"name", meta->name()},
                                       {"type", kind}};
                    if (meta->type() == QmlMetadata::Link)
                        filter["time_effect"] = true;
                    list.append(filter);
                }
                return Mcp::ToolResult::success(
                    QJsonObject{{"filters", list}, {"count", list.size()}});
            });
        });

    add("get_clip_filters",
        "Get clip filters",
        "The filters of a timeline clip in order: index, id, name, enabled and parameters "
        "(MLT properties). Selects the clip, like clicking it.",
        R"json({"type": "object",
                "properties": {
                  "track": {"type": ["integer", "string"], "description": "Track index or code (V1, A1...)."},
                  "clip": {"type": "integer", "minimum": 0, "description": "Clip index in the track."},
                  "uuid": {"type": "string", "description": "Alternative to track and clip."}},
                "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error)
                    || !loadClipFilters(track, clip, error))
                    return failure(error);
                return Mcp::ToolResult::success(QJsonObject{{"track", track},
                                                            {"clip", clipJson(track, clip)},
                                                            {"filters", clipFiltersJson()}});
            });
        });

    // --- Player ------------------------------------------------------------------------

    add("play",
        "Play",
        "Plays what the viewer shows (the project or the source clip). speed can be "
        "negative to play backward.",
        R"json({"type": "object",
                "properties": {"speed": {"type": "number", "minimum": -32, "maximum": 32,
                    "description": "1 is normal speed (default)."}},
                "additionalProperties": false})json",
        editing(true),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                if (!MLT.producer() || !MLT.producer()->is_valid())
                    return failure(QStringLiteral("Nothing is open in the viewer."));
                const double speed = arguments.value("speed").toDouble(1.0);
                if (speed == 0.0)
                    return failure(QStringLiteral("speed cannot be 0: use pause."));
                MAIN.player()->play(speed);
                return Mcp::ToolResult::success(playerJson());
            });
        });

    add("pause",
        "Pause",
        "Pauses the player.",
        R"json({"type": "object", "properties": {}, "additionalProperties": false})json",
        editing(true),
        [this](const QJsonObject &) {
            return run([]() {
                MAIN.player()->pause();
                return Mcp::ToolResult::success(playerJson());
            });
        });

    add("seek",
        "Seek",
        "Moves the playhead of the viewer to a time. target chooses the project (timeline) "
        "or the source clip; by default, what the viewer shows.",
        R"json({"type": "object",
                "properties": {
                  "position": {"type": ["number", "string"], "description": "Seconds or timecode."},
                  "target": {"type": "string", "enum": ["project", "source"]}},
                "required": ["position"], "additionalProperties": false})json",
        editing(true),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                int frames = 0;
                QString error;
                if (!parseTime(arguments.value("position"), frames, error))
                    return failure(error);
                const auto target = arguments.value("target").toString();
                if (target == QLatin1String("project")) {
                    if (!MAIN.isMultitrackValid())
                        return failure(QStringLiteral("The timeline is empty."));
                    showProjectInPlayer();
                } else if (target == QLatin1String("source")) {
                    if (MAIN.player()->tabIndex() != Player::SourceTabIndex) {
                        if (!MLT.savedProducer() || !MLT.savedProducer()->is_valid())
                            return failure(QStringLiteral("There is no source clip."));
                        MAIN.player()->onTabBarClicked(Player::SourceTabIndex);
                    }
                }
                if (!MLT.producer() || !MLT.producer()->is_valid())
                    return failure(QStringLiteral("Nothing is open in the viewer."));
                frames = qBound(0, frames, qMax(0, MLT.producer()->get_length() - 1));
                MAIN.player()->seek(frames);
                // The player reports the new position once the frame is shown.
                auto player = playerJson();
                player["position"] = timeJson(frames);
                return Mcp::ToolResult::success(player);
            });
        });

    add("step",
        "Step frames",
        "Moves the playhead by a number of frames (negative goes back).",
        R"json({"type": "object",
                "properties": {"frames": {"type": "integer"}},
                "required": ["frames"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                if (!MLT.producer() || !MLT.producer()->is_valid())
                    return failure(QStringLiteral("Nothing is open in the viewer."));
                const int target = qBound(0,
                                          MAIN.player()->position()
                                              + arguments.value("frames").toInt(),
                                          qMax(0, MLT.producer()->get_length() - 1));
                MAIN.player()->seek(target);
                auto player = playerJson();
                player["position"] = timeJson(target);
                return Mcp::ToolResult::success(player);
            });
        });

    // --- Undo and actions --------------------------------------------------------------

    add("undo",
        "Undo",
        "Undoes the last change (of the user or of an AI tool), like Ctrl+Z.",
        R"json({"type": "object", "properties": {}, "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &) {
            return run([]() {
                auto stack = MAIN.undoStack();
                if (!stack->canUndo())
                    return failure(QStringLiteral("There is nothing to undo."));
                const auto text = stack->undoText();
                stack->undo();
                MAIN.showStatusMessage(tr("AI: Undo %1").arg(text), 3);
                return Mcp::ToolResult::success(QJsonObject{{"undone", text}, {"undo", undoJson()}});
            });
        });

    add("redo",
        "Redo",
        "Redoes the last undone change, like Ctrl+Shift+Z.",
        R"json({"type": "object", "properties": {}, "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &) {
            return run([]() {
                auto stack = MAIN.undoStack();
                if (!stack->canRedo())
                    return failure(QStringLiteral("There is nothing to redo."));
                const auto text = stack->redoText();
                stack->redo();
                MAIN.showStatusMessage(tr("AI: Redo %1").arg(text), 3);
                return Mcp::ToolResult::success(QJsonObject{{"redone", text}, {"undo", undoJson()}});
            });
        });

    add("run_action",
        "Run action",
        "Triggers a named Shotcut action from list_actions, like its menu item or shortcut "
        "(for example timelineSplitAction, timelineZoomFitAction or playerSetInAction). For "
        "a checkable action, pass checked to set its state. Actions that open a dialog wait "
        "until the user closes it; actions that quit or restart Shotcut are not available.",
        R"json({"type": "object",
                "properties": {
                  "name": {"type": "string"},
                  "checked": {"type": "boolean"}},
                "required": ["name"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            const auto name = arguments.value("name").toString();
            QAction *action = Actions[name];
            const auto title = action ? actionLabel(action).section(QLatin1String(" > "), -1)
                                      : name;
            return edit(title, [&]() {
                if (!action) {
                    QStringList similar;
                    for (const auto &key : Actions.keys()) {
                        QAction *candidate = Actions[key];
                        if (key.contains(name, Qt::CaseInsensitive)
                            || (candidate
                                && actionLabel(candidate).contains(name, Qt::CaseInsensitive)))
                            similar << key;
                    }
                    std::sort(similar.begin(), similar.end());
                    similar = similar.mid(0, 10);
                    return failure(
                        QStringLiteral("Unknown action \"%1\".%2 Use list_actions to "
                                       "find the name.")
                            .arg(name,
                                 similar.isEmpty()
                                     ? QString()
                                     : QStringLiteral(" Similar: %1.").arg(similar.join(", "))));
                }
                if (isBlockedAction(name, action))
                    return failure(QStringLiteral("%1 quits or restarts Shotcut, so AI agents "
                                                  "cannot run it.")
                                       .arg(name));
                if (!action->isEnabled())
                    return failure(
                        QStringLiteral("%1 is disabled right now.").arg(actionLabel(action)));
                if (arguments.contains("checked") && !arguments.value("checked").isNull()) {
                    if (!action->isCheckable())
                        return failure(QStringLiteral("%1 is not checkable.").arg(name));
                    if (action->isChecked() != arguments.value("checked").toBool())
                        action->trigger();
                } else {
                    action->trigger();
                }
                return Mcp::ToolResult::success(actionJson(name, action));
            });
        });

    // --- Project and media -------------------------------------------------------------

    add("open_media",
        "Open media",
        "Opens a media file in the Source viewer (not in the project), to look at it or "
        "use it with other tools. Use open_project for .mlt projects.",
        R"json({"type": "object",
                "properties": {"path": {"type": "string", "description": "Absolute path of a video, audio or image file."}},
                "required": ["path"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                const auto path = localPath(
                    QDir::fromNativeSeparators(arguments.value("path").toString()));
                const QFileInfo file(path);
                if (!file.isFile())
                    return failure(fileNotFound(path));
                if (file.suffix().toLower() == QLatin1String("mlt"))
                    return failure(
                        QStringLiteral(
                            "%1 is a project: use open_project, or add_to_playlist to use it as a "
                            "clip.")
                            .arg(path));
                Mlt::Properties properties;
                properties.set(kShotcutSkipConvertProperty, 1);
                MAIN.open(file.absoluteFilePath(), &properties, false, true);
                if (!MLT.producer() || !MLT.producer()->is_valid() || !MLT.isClip())
                    return failure(QStringLiteral("Shotcut could not open %1.").arg(path));
                return Mcp::ToolResult::success(
                    QJsonObject{{"source_clip", producerJson(MLT.producer())},
                                {"player", playerJson()}});
            });
        });

    add("add_to_playlist",
        "Add to playlist",
        "Adds media files (or folders of media) to the end of the playlist, like dropping "
        "them on the Media panel. Returns the new playlist items.",
        R"json({"type": "object",
                "properties": {"paths": {"type": "array", "minItems": 1,
                    "items": {"type": "string"}, "description": "Absolute paths."}},
                "required": ["paths"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Add to playlist"), [&]() {
                QStringList paths;
                for (const auto &value : arguments.value("paths").toArray()) {
                    const auto path = localPath(QDir::fromNativeSeparators(value.toString()));
                    if (!QFileInfo::exists(path))
                        return failure(fileNotFound(path));
                    paths << QFileInfo(path).absoluteFilePath();
                }
                const int before = playlistCount();
                MAIN.playlistDock()->appendFiles(paths);
                QJsonArray added;
                for (int row = before; row < playlistCount(); ++row)
                    added.append(playlistItemJson(row));
                if (added.isEmpty())
                    return failure(QStringLiteral("Shotcut could not add the files."));
                return Mcp::ToolResult::success(
                    QJsonObject{{"added", added}, {"playlist_items", playlistCount()}});
            });
        });

    add("open_project",
        "Open project",
        "Opens a Shotcut project (.mlt), replacing the current one. If the current project has "
        "unsaved changes, it fails unless discard_changes is true (save_project first to keep "
        "them).",
        R"json({"type": "object",
                "properties": {
                  "path": {"type": "string", "description": "Absolute path of the .mlt file."},
                  "discard_changes": {"type": "boolean"}},
                "required": ["path"], "additionalProperties": false})json",
        editing(false, true),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                const auto path = localPath(
                    QDir::fromNativeSeparators(arguments.value("path").toString()));
                const QFileInfo file(path);
                if (!file.isFile())
                    return failure(fileNotFound(path));
                if (file.suffix().toLower() != QLatin1String("mlt"))
                    return failure(QStringLiteral("A project is a .mlt file."));
                if (MAIN.isWindowModified()) {
                    if (!arguments.value("discard_changes").toBool())
                        return failure(QStringLiteral(
                            "The current project has unsaved changes. Call save_project first, or "
                            "open_project with discard_changes: true to lose them."));
                    MAIN.setWindowModified(false);
                }
                MAIN.open(file.absoluteFilePath());
                if (QFileInfo(MAIN.fileName()).absoluteFilePath() != file.absoluteFilePath())
                    return failure(QStringLiteral("Shotcut could not open %1.").arg(path));
                return Mcp::ToolResult::success(stateJson());
            });
        });

    add("save_project",
        "Save project",
        "Saves the project. Without path it saves to the current file; with path (a .mlt "
        "file) it saves there and continues with that file, like Save As. An existing file "
        "other than the current one is only replaced with overwrite: true.",
        R"json({"type": "object",
                "properties": {
                  "path": {"type": "string", "description": "Absolute path; .mlt is added if missing."},
                  "overwrite": {"type": "boolean"}},
                "additionalProperties": false})json",
        editing(false, true),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                auto path = QDir::fromNativeSeparators(arguments.value("path").toString().trimmed());
                const auto current = MAIN.fileName();
                if (path.isEmpty()) {
                    if (current.isEmpty())
                        return failure(QStringLiteral(
                            "The project has no file yet: pass a path ending in .mlt."));
                    path = current;
                }
                if (!path.endsWith(QLatin1String(".mlt"), Qt::CaseInsensitive))
                    path += QLatin1String(".mlt");
                const QFileInfo file(path);
                if (file.isRelative())
                    return failure(QStringLiteral("Use an absolute path."));
                const bool isCurrent = !current.isEmpty()
                                       && QFileInfo(current).absoluteFilePath()
                                              == file.absoluteFilePath();
                if (file.exists() && !isCurrent && !arguments.value("overwrite").toBool())
                    return failure(QStringLiteral("%1 exists: pass overwrite: true to replace it.")
                                       .arg(file.absoluteFilePath()));
                const QFileInfo folder(file.absolutePath());
                if (!folder.isDir() || !folder.isWritable() || (file.exists() && !file.isWritable()))
                    return failure(QStringLiteral("Cannot write %1.").arg(file.absoluteFilePath()));
                if (isCurrent)
                    MAIN.on_actionSave_triggered();
                else
                    MAIN.newProject(file.absoluteFilePath());
                if (!QFileInfo::exists(file.absoluteFilePath()) || MAIN.isWindowModified())
                    return failure(QStringLiteral("Saving %1 failed.").arg(file.absoluteFilePath()));
                return Mcp::ToolResult::success(
                    QJsonObject{{"file", MAIN.fileName()}, {"modified", MAIN.isWindowModified()}});
            });
        });

    // --- Timeline editing --------------------------------------------------------------

    add("append_clip",
        "Append clip",
        "Adds a clip at the end of a track, from the playlist (playlist_index), a file (path) "
        "or a media id (media). An empty timeline gets its first tracks. Returns the new clip.",
        R"json({"type": "object",
                "properties": {
                  "track": {"type": ["integer", "string"],
                    "description": "Track index or code (V1, A1...); default: the current track."},
                  "playlist_index": {"type": "integer", "minimum": 0,
                    "description": "A playlist item (get_playlist)."},
                  "path": {"type": "string", "description": "Or a media file (absolute path)."},
                  "media": {"type": "string",
                    "description": "Or a media id (m1...) from get_timeline or get_playlist."}},
                "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Append clip"), [&]() {
                QString xml, error;
                if (!sourceXml(arguments, xml, error))
                    return failure(error);
                int track = 0;
                if (trackCount() > 0) {
                    if (arguments.contains("track") && !arguments.value("track").isNull()) {
                        if (!resolveTrack(arguments.value("track"), track, error))
                            return failure(error);
                    } else {
                        track = qBound(0, timeline()->currentTrack(), trackCount() - 1);
                    }
                    if (timeline()->isTrackLocked(track))
                        return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                }
                // An empty track holds one gap, which the new clip replaces.
                const int before = trackCount() ? realClipCount(track) : 0;
                timeline()->appendXml(track, xml);
                showProjectInPlayer();
                if (track >= trackCount() || realClipCount(track) <= before)
                    return failure(QStringLiteral("Shotcut could not append the clip."));
                const int clip = clipCountOf(track) - 1;
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track}, {"clip", clipJson(track, clip)}});
            });
        });

    auto placeClip = [this, add](const char *name, bool insert) {
        add(name,
            insert ? tr("Insert clip") : tr("Overwrite clip"),
            insert ? QStringLiteral(
                "Inserts a clip into a track at a time, moving the later clips of that track "
                "to the right (ripple), from the playlist (playlist_index), a file (path) or a "
                "media id (media).")
                   : QStringLiteral(
                       "Places a clip on a track at a time, replacing what is there (the other "
                       "clips do not move), from the playlist (playlist_index), a file (path) "
                       "or a media id (media)."),
            R"json({"type": "object",
                    "properties": {
                      "track": {"type": ["integer", "string"], "description": "Track index or code (V1, A1...)."},
                      "position": {"type": ["number", "string"], "description": "Seconds or timecode."},
                      "playlist_index": {"type": "integer", "minimum": 0,
                        "description": "A playlist item (get_playlist)."},
                      "path": {"type": "string", "description": "Or a media file (absolute path)."},
                      "media": {"type": "string",
                        "description": "Or a media id (m1...) from get_timeline or get_playlist."}},
                    "required": ["track", "position"], "additionalProperties": false})json",
            editing(),
            [this, insert](const QJsonObject &arguments) {
                return edit(insert ? tr("Insert clip") : tr("Overwrite clip"), [&]() {
                    QString xml, error;
                    int track = -1, position = 0;
                    if (!MAIN.isMultitrackValid())
                        return failure(QStringLiteral(
                            "The timeline is empty: use append_clip for the first clip."));
                    if (!resolveTrack(arguments.value("track"), track, error)
                        || !parseTime(arguments.value("position"), position, error)
                        || !sourceXml(arguments, xml, error))
                        return failure(error);
                    if (timeline()->isTrackLocked(track))
                        return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                    showProjectInPlayer();
                    if (insert)
                        timeline()->insert(track, position, xml, false);
                    else
                        timeline()->overwrite(track, position, xml, false);
                    return Mcp::ToolResult::success(trackJson(track, true, false));
                });
            });
    };
    placeClip("insert_clip", true);
    placeClip("overwrite_clip", false);

    const char *clipProperties = R"json(
                  "track": {"type": ["integer", "string"], "description": "Track index or code (V1, A1...)."},
                  "clip": {"type": "integer", "minimum": 0, "description": "Clip index in the track (get_timeline)."},
                  "uuid": {"type": "string", "description": "Alternative to track and clip."})json";
    auto clipSchema = [clipProperties](const char *more, const char *required = nullptr) {
        QByteArray json = "{\"type\": \"object\", \"properties\": {";
        json += clipProperties;
        if (more && *more)
            json += QByteArray(",") + more;
        json += "}, \"additionalProperties\": false";
        if (required)
            json += QByteArray(", \"required\": ") + required;
        json += "}";
        return json;
    };
    // The clip tools share the clip properties; add() parses each schema at once.
    QList<QByteArray> schemas;

    schemas << clipSchema(R"json(
                  "position": {"type": ["number", "string"],
                    "description": "Timeline time inside the clip; default: the playhead."})json");
    add("split_clip",
        "Split clip",
        "Splits a timeline clip in two at a time (default: the playhead). Returns both parts.",
        schemas.last().constData(),
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Split clip"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                int position = timeline()->position();
                if (arguments.contains("position") && !arguments.value("position").isNull()
                    && !parseTime(arguments.value("position"), position, error))
                    return failure(error);
                const auto index = clipModelIndex(track, clip);
                const int start = index.data(MultitrackModel::StartRole).toInt();
                const int end = start + index.data(MultitrackModel::DurationRole).toInt();
                if (position <= start || position >= end)
                    return failure(QStringLiteral("The split point must be inside the clip, "
                                                  "between %1 and %2 seconds.")
                                       .arg(secondsOf(start))
                                       .arg(secondsOf(end)));
                showProjectInPlayer();
                if (!timeline()->split(track, clip, position))
                    return failure(QStringLiteral("Shotcut could not split this clip."));
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track},
                                {"clips",
                                 QJsonArray{clipJson(track, clip), clipJson(track, clip + 1)}}});
            });
        });

    schemas << clipSchema(R"json(
                  "ripple": {"type": "boolean",
                    "description": "true (default): later clips move left to fill the gap; false: leave a gap."})json");
    add("remove_clip",
        "Remove clip",
        "Removes a clip from the timeline. By default the later clips of the track move "
        "left (ripple delete); with ripple false a gap is left (lift).",
        schemas.last().constData(),
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Remove clip"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                showProjectInPlayer();
                const int before = clipCountOf(track);
                const auto name = clipJson(track, clip).value("name").toString();
                if (arguments.value("ripple").toBool(true))
                    timeline()->remove(track, clip);
                else
                    timeline()->lift(track, clip);
                if (clipCountOf(track) == before && !isBlank(track, clip))
                    return failure(QStringLiteral("Shotcut could not remove the clip."));
                return Mcp::ToolResult::success(
                    QJsonObject{{"removed", name}, {"track", trackJson(track, true, false)}});
            });
        });

    schemas << clipSchema(R"json(
                  "position": {"type": ["number", "string"], "description": "New start time (seconds or timecode)."},
                  "to_track": {"type": ["integer", "string"], "description": "Destination track; default: the same track."},
                  "ripple": {"type": "boolean", "description": "Move the later clips too (default false)."})json",
                          "[\"position\"]");
    add("move_clip",
        "Move clip",
        "Moves a timeline clip to a new start time and optionally to another track, like "
        "dragging it. Overlapping clips on the destination are overwritten.",
        schemas.last().constData(),
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Move clip"), [&]() {
                int track = -1, clip = -1, toTrack = -1, position = 0;
                QString error;
                if (!resolveClip(arguments, track, clip, error)
                    || !parseTime(arguments.value("position"), position, error))
                    return failure(error);
                toTrack = track;
                if (arguments.contains("to_track") && !arguments.value("to_track").isNull()
                    && !resolveTrack(arguments.value("to_track"), toTrack, error))
                    return failure(error);
                if (timeline()->isTrackLocked(track) || timeline()->isTrackLocked(toTrack))
                    return failure(QStringLiteral("The track is locked."));
                const auto uuid = clipUuid(track, clip);
                showProjectInPlayer();
                timeline()->setSelection(QList<QPoint>() << QPoint(clip, track));
                timeline()->flushSelection();
                if (!timeline()->moveClip(track,
                                          toTrack,
                                          clip,
                                          position,
                                          arguments.value("ripple").toBool()))
                    return failure(QStringLiteral("Shotcut refused the move (for example because "
                                                  "of a transition or a locked track)."));
                // The move is committed by a queued call; run it now, inside this step.
                QCoreApplication::sendPostedEvents(timeline(), QEvent::MetaCall);
                QJsonObject result{{"track", trackJson(toTrack, true, false)}};
                int newTrack = toTrack;
                int newClip = clipStartingAt(toTrack, position);
                if (newClip < 0 && !uuid.isEmpty()
                    && !multitrack()->findClipByUuid(QUuid(uuid), newTrack, newClip))
                    newClip = -1;
                if (newClip >= 0)
                    result["moved"] = QJsonObject{{"track", newTrack},
                                                  {"clip", clipJson(newTrack, newClip)}};
                return Mcp::ToolResult::success(result);
            });
        });

    schemas << clipSchema(R"json(
                  "trim_start": {"type": ["number", "string"],
                    "description": "Time to remove from the start (seconds or timecode); negative extends the clip."},
                  "trim_end": {"type": ["number", "string"],
                    "description": "Time to remove from the end; negative extends the clip."},
                  "ripple": {"type": "boolean", "description": "Move the later clips to follow (default false)."})json");
    add("trim_clip",
        "Trim clip",
        "Shortens or extends a timeline clip at its start and/or end, like dragging its "
        "edges. Positive values remove time, negative values bring back hidden media.",
        schemas.last().constData(),
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Trim clip"), [&]() {
                int track = -1, clip = -1, trimStart = 0, trimEnd = 0;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                if (arguments.contains("trim_start") && !arguments.value("trim_start").isNull()
                    && !parseTime(arguments.value("trim_start"), trimStart, error, true))
                    return failure(error);
                if (arguments.contains("trim_end") && !arguments.value("trim_end").isNull()
                    && !parseTime(arguments.value("trim_end"), trimEnd, error, true))
                    return failure(error);
                if (!trimStart && !trimEnd)
                    return failure(QStringLiteral("Pass trim_start and/or trim_end."));
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                const bool ripple = arguments.value("ripple").toBool();
                const auto uuid = clipUuid(track, clip);
                const int start
                    = clipModelIndex(track, clip).data(MultitrackModel::StartRole).toInt();
                showProjectInPlayer();
                // The end first: trimming the start without ripple adds a gap before the
                // clip, which changes its index.
                if (trimEnd) {
                    if (!timeline()->trimClipOut(track, clip, trimEnd, ripple, false))
                        return failure(QStringLiteral("Shotcut could not trim the end."));
                    multitrack()->notifyClipOut(track, clip);
                    timeline()->commitTrimCommand();
                }
                if (trimStart) {
                    if (!timeline()->trimClipIn(track, clip, clip, trimStart, ripple, false))
                        return failure(QStringLiteral("Shotcut could not trim the start."));
                    multitrack()->notifyClipIn(track, clip);
                    timeline()->commitTrimCommand();
                }
                // Without ripple, trimming the start moves it later and adds a gap before it.
                int newTrack = track;
                int newClip = clipStartingAt(track, ripple ? start : start + trimStart);
                if (newClip < 0 && !uuid.isEmpty()
                    && !multitrack()->findClipByUuid(QUuid(uuid), newTrack, newClip))
                    newClip = -1;
                if (newClip < 0)
                    return Mcp::ToolResult::success(trackJson(track, true, false));
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", newTrack}, {"clip", clipJson(newTrack, newClip)}});
            });
        });

    schemas << clipSchema(R"json(
                  "fade_in": {"type": ["number", "string"], "description": "Fade-in duration; 0 removes it."},
                  "fade_out": {"type": ["number", "string"], "description": "Fade-out duration; 0 removes it."})json");
    add("set_fade",
        "Set fade",
        "Sets the fade-in and/or fade-out of a timeline clip (video fades to black, audio "
        "fades volume), like dragging the fade handles.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Set fade"), [&]() {
                int track = -1, clip = -1, fadeIn = -1, fadeOut = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                if (arguments.contains("fade_in") && !arguments.value("fade_in").isNull()
                    && !parseTime(arguments.value("fade_in"), fadeIn, error))
                    return failure(error);
                if (arguments.contains("fade_out") && !arguments.value("fade_out").isNull()
                    && !parseTime(arguments.value("fade_out"), fadeOut, error))
                    return failure(error);
                if (fadeIn < 0 && fadeOut < 0)
                    return failure(QStringLiteral("Pass fade_in and/or fade_out."));
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                const int duration
                    = clipModelIndex(track, clip).data(MultitrackModel::DurationRole).toInt();
                if (qMax(fadeIn, 0) + qMax(fadeOut, 0) > duration)
                    return failure(QStringLiteral("The fades are longer than the clip (%1 s).")
                                       .arg(secondsOf(duration)));
                showProjectInPlayer();
                if (fadeIn >= 0)
                    timeline()->fadeIn(track, clip, fadeIn);
                if (fadeOut >= 0)
                    timeline()->fadeOut(track, clip, fadeOut);
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track}, {"clip", clipJson(track, clip)}});
            });
        });

    schemas << clipSchema(R"json(
                  "speed": {"type": "number", "minimum": 0.1, "maximum": 20,
                    "description": "2 plays twice as fast (the clip lasts half as long), 0.5 is slow motion, 1 is normal."},
                  "keep_pitch": {"type": "boolean", "description": "Voices keep their pitch (default true)."},
                  "ripple": {"type": "boolean",
                    "description": "Move the next clips of the track so nothing overlaps or leaves a gap (default true). false: a faster clip leaves a gap and a slower one only grows into the gap after it."})json",
                          "[\"speed\"]");
    add("set_clip_speed",
        "Set clip speed",
        "Plays a timeline clip of a video or audio file faster or slower, like the Speed field "
        "of its Properties. The clip keeps the same part of the file, so it gets shorter or "
        "longer, and its filters stay.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Set clip speed"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                const double speed = arguments.value("speed").toDouble();
                if (speed < EditPlan::kMinSpeed || speed > EditPlan::kMaxSpeed)
                    return failure(QStringLiteral("speed goes from %1 to %2.")
                                       .arg(EditPlan::kMinSpeed)
                                       .arg(EditPlan::kMaxSpeed));
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                int cutShort = 0;
                if (!changeClipSpeed(track,
                                     clip,
                                     speed,
                                     arguments.value("keep_pitch").toBool(true),
                                     arguments.value("ripple").toBool(true),
                                     cutShort,
                                     error))
                    return failure(error);
                QJsonObject result{{"track", track}, {"clip", clipJson(track, clip)}};
                if (cutShort > 0)
                    result["note"] = QStringLiteral(
                                         "The next clip left no room: the clip was cut %1 s "
                                         "short. Use ripple true to move the next clips.")
                                         .arg(secondsOf(cutShort));
                return Mcp::ToolResult::success(result);
            });
        });

    schemas << clipSchema(R"json(
                  "points": {"type": "array", "minItems": 2, "maxItems": 20,
                    "description": "The speed at moments of the clip, in time order. Between two points the speed changes gradually; before the first and after the last it stays.",
                    "items": {"type": "object", "additionalProperties": false, "required": ["time", "speed"],
                      "properties": {
                        "time": {"type": ["number", "string"], "description": "Time from the start of the clip as it is now."},
                        "speed": {"type": "number", "minimum": 0.1, "maximum": 20}}}},
                  "keep_pitch": {"type": "boolean", "description": "Voices keep their pitch (default true)."})json",
                          "[\"points\"]");
    add("speed_ramp",
        "Speed ramp",
        "Changes the speed of a timeline clip gradually, for example normal, then slow motion, "
        "then fast. The clip is split into short parts, each one at its speed (as "
        "set_clip_speed does), so it works with any video file and every part can be adjusted "
        "later. The clip keeps the same part of the file, so it gets longer or shorter, and "
        "the next clips of the track move.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Speed ramp"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                const auto index = clipModelIndex(track, clip);
                const int start = index.data(MultitrackModel::StartRole).toInt();
                const int duration = index.data(MultitrackModel::DurationRole).toInt();
                // The speeds are absolute: a clip at 2x with a point at 1 goes back to normal.
                double baseSpeed = std::abs(index.data(MultitrackModel::SpeedRole).toDouble());
                if (baseSpeed == 0.0)
                    baseSpeed = 1.0;
                // The points, in frames from the start of the clip.
                QList<QPair<int, double>> points;
                const auto list = arguments.value("points").toArray();
                for (int i = 0; i < list.size(); ++i) {
                    const auto point = list.at(i).toObject();
                    int time = 0;
                    if (!parseTime(point.value("time"), time, error))
                        return failure(QStringLiteral("points[%1].time: %2").arg(i).arg(error));
                    const double speed = point.value("speed").toDouble();
                    if (speed < EditPlan::kMinSpeed || speed > EditPlan::kMaxSpeed)
                        return failure(QStringLiteral("points[%1].speed goes from %2 to %3.")
                                           .arg(i)
                                           .arg(EditPlan::kMinSpeed)
                                           .arg(EditPlan::kMaxSpeed));
                    if (time > duration)
                        return failure(QStringLiteral("points[%1].time is past the end of the "
                                                      "clip (%2 s long).")
                                           .arg(i)
                                           .arg(secondsOf(duration)));
                    if (!points.isEmpty() && time <= points.last().first)
                        return failure(
                            QStringLiteral("points[%1].time must come after the point before.")
                                .arg(i));
                    points.append({time, speed});
                }
                if (points.size() < 2)
                    return failure(QStringLiteral("Give at least two points."));
                auto speedAt = [&points](double frame) {
                    if (frame <= points.first().first)
                        return points.first().second;
                    for (int i = 1; i < points.size(); ++i) {
                        if (frame <= points.at(i).first) {
                            const auto &a = points.at(i - 1);
                            const auto &b = points.at(i);
                            return a.second
                                   + (b.second - a.second) * (frame - a.first)
                                         / double(b.first - a.first);
                        }
                    }
                    return points.last().second;
                };
                // The parts: [from, to) in frames of the clip as it is now, and their speed.
                // A gradual change gets one part every quarter of a second (2 to 8 parts).
                struct Part
                {
                    int from;
                    int to;
                    double speed;
                };
                QList<Part> parts;
                auto addPart = [&](int from, int to, double speed) {
                    if (to <= from)
                        return;
                    if (!parts.isEmpty() && qFuzzyCompare(parts.last().speed, speed)
                        && parts.last().to == from)
                        parts.last().to = to;
                    else
                        parts.append({from, to, speed});
                };
                const double fps = framesPerSecond();
                addPart(0, qMin(points.first().first, duration), points.first().second);
                for (int i = 1; i < points.size(); ++i) {
                    const int from = points.at(i - 1).first;
                    const int to = qMin(points.at(i).first, duration);
                    if (qFuzzyCompare(points.at(i - 1).second, points.at(i).second)) {
                        addPart(from, to, points.at(i).second);
                        continue;
                    }
                    const int steps = qBound(2, int(std::lround((to - from) / (fps / 4.0))), 8);
                    for (int step = 0; step < steps; ++step) {
                        const int a = from + (to - from) * step / steps;
                        const int b = from + (to - from) * (step + 1) / steps;
                        // Two decimals read well in the clip's name ("clip.mp4 (0.65x)").
                        addPart(a, b, std::round(speedAt((a + b) / 2.0) * 100.0) / 100.0);
                    }
                }
                addPart(points.last().first, duration, points.last().second);
                if (parts.size() > 40)
                    return failure(QStringLiteral("The ramp would need too many parts; use "
                                                  "fewer points."));
                showProjectInPlayer();
                // Split first, last part first so the earlier parts keep their index.
                for (int i = parts.size() - 1; i > 0; --i) {
                    if (!timeline()->split(track, clip, start + parts.at(i).from))
                        return failure(QStringLiteral("Shotcut could not split the clip."));
                }
                // Then the speeds, from the end so that the clips before do not move.
                for (int i = parts.size() - 1; i >= 0; --i) {
                    const double speed = parts.at(i).speed;
                    if (qFuzzyCompare(speed, baseSpeed))
                        continue;
                    int cutShort = 0;
                    if (!changeClipSpeed(track,
                                         clip + i,
                                         speed,
                                         arguments.value("keep_pitch").toBool(true),
                                         true,
                                         cutShort,
                                         error))
                        return failure(error);
                }
                QJsonArray result;
                for (int i = 0; i < parts.size(); ++i)
                    result.append(clipJson(track, clip + i));
                const auto last = clipModelIndex(track, clip + parts.size() - 1);
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track},
                                {"parts", result},
                                {"duration_before", secondsOf(duration)},
                                {"duration_after",
                                 secondsOf(last.data(MultitrackModel::StartRole).toInt()
                                           + last.data(MultitrackModel::DurationRole).toInt()
                                           - start)}});
            });
        });

    schemas << clipSchema(R"json(
                  "whole_video": {"type": "boolean", "description": "Adjust the output of the timeline (every clip) instead of one clip."},
                  "brightness": {"type": "number", "minimum": -100, "maximum": 100, "description": "-100 black, 0 unchanged, +100 twice as bright."},
                  "contrast": {"type": "number", "minimum": -100, "maximum": 100, "description": "0 unchanged."},
                  "saturation": {"type": "number", "minimum": -100, "maximum": 200, "description": "-100 black and white, 0 unchanged, +100 twice as colorful."},
                  "temperature": {"type": "number", "minimum": 1000, "maximum": 15000,
                    "description": "White balance in Kelvin: the light the shot was taken in. 6500 is neutral daylight; less warms the picture (orange), more cools it (blue)."},
                  "lut": {"type": "string", "description": "A 3D LUT file (.cube, .3dl...) for a look; empty removes it."})json");
    add("adjust_color",
        "Adjust color",
        "Corrects or grades the color of a timeline clip, or of the whole video, with "
        "Shotcut's Brightness, Contrast, Saturation, White Balance and LUT (3D) filters. Pass "
        "only what should change; calling it again changes the same filters, which the person "
        "can fine-tune in the Filters panel.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Adjust color"), [&]() {
                QString error;
                const bool whole = arguments.value("whole_video").toBool();
                int track = -1, clip = -1;
                if (!whole) {
                    if (!resolveClip(arguments, track, clip, error))
                        return failure(error);
                    if (timeline()->isTrackLocked(track))
                        return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                    if (multitrack()->index(track).data(MultitrackModel::IsAudioRole).toBool())
                        return failure(
                            QStringLiteral("%1 is an audio track.").arg(trackCode(track)));
                } else if (trackCount() == 0) {
                    return failure(QStringLiteral(
                        "The timeline is empty: add a clip with append_clip first."));
                }
                // An empty lut removes the LUT filter; the rest become filters.
                QJsonObject color;
                for (const char *key : {"brightness", "contrast", "saturation", "temperature"}) {
                    if (arguments.contains(QLatin1String(key)))
                        color[QLatin1String(key)] = arguments.value(QLatin1String(key));
                }
                const bool hasLut = arguments.contains("lut");
                const auto lut = arguments.value("lut").toString().trimmed();
                if (!lut.isEmpty())
                    color["lut"] = QDir::cleanPath(localPath(QDir::fromNativeSeparators(lut)));
                if (color.isEmpty() && !hasLut)
                    return failure(QStringLiteral(
                        "Pass brightness, contrast, saturation, temperature and/or lut."));
                QList<EditPlan::Filter> changes;
                if (!EditPlan::colorFilters(color, changes, error))
                    return failure(error);
                auto load = [&]() {
                    return whole ? loadOutputFilters(error) : loadClipFilters(track, clip, error);
                };
                QJsonArray changed;
                for (const auto &change : changes) {
                    if (!load())
                        return failure(error);
                    int row = loadedFilterRow(change.id);
                    if (row >= 0) {
                        selectFilter(row);
                        QmlFilter *filter = filters()->currentFilter();
                        if (!filter || !filter->service().is_valid())
                            return failure(QStringLiteral("Could not edit %1.").arg(change.id));
                        if (!setFilterParameters(filter,
                                                 filters()->attachedModel()->name(row),
                                                 change.params,
                                                 error))
                            return failure(error);
                    } else {
                        row = whole ? addOutputFilter(change.id, change.params, error)
                                    : addClipFilter(track, clip, change.id, change.params, error);
                        if (row < 0)
                            return failure(error);
                    }
                    changed.append(filterJson(row));
                }
                if (hasLut && lut.isEmpty()) {
                    // An empty lut removes the LUT filter.
                    if (!load())
                        return failure(error);
                    const int row = loadedFilterRow(QStringLiteral("avfilter.lut3d"));
                    if (row >= 0)
                        filters()->attachedModel()->remove(row);
                }
                QJsonObject result{{"filters", changed}};
                if (whole)
                    result["whole_video"] = true;
                else
                    result["clip"] = clipJson(track, clip);
                return Mcp::ToolResult::success(result);
            });
        });

    schemas << clipSchema(R"json(
                  "effect": {"type": "string", "enum": ["zoom_in", "zoom_out", "pan_left", "pan_right"],
                    "description": "zoom_in (default) moves slowly closer, zoom_out away; pan_left and pan_right slide across the picture."},
                  "amount": {"type": "number", "minimum": 0.05, "maximum": 0.5,
                    "description": "How much closer, as a fraction of the frame (default 0.15)."},
                  "focus_x": {"type": "number", "minimum": 0, "maximum": 1,
                    "description": "Where to zoom: 0 left, 0.5 middle (default), 1 right."},
                  "focus_y": {"type": "number", "minimum": 0, "maximum": 1,
                    "description": "Where to zoom: 0 top, 0.5 middle (default), 1 bottom."})json");
    add("ken_burns",
        "Ken Burns",
        "Gives a timeline clip, usually a photo, a slow movement from its first to its last "
        "frame: zoom in or out toward a point, or a pan across it. Uses the clip's Size, "
        "Position & Rotate filter (replacing its framing), so it can be adjusted later.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Ken Burns"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                if (multitrack()->index(track).data(MultitrackModel::IsAudioRole).toBool())
                    return failure(QStringLiteral("%1 is an audio track.").arg(trackCode(track)));
                const auto effect = arguments.value("effect").toString(QStringLiteral("zoom_in"));
                const double amount = arguments.value("amount").toDouble(0.15);
                const double focusX = arguments.value("focus_x").toDouble(0.5);
                const double focusY = arguments.value("focus_y").toDouble(0.5);
                // A frame zoomed by \a zoom (1 + amount) toward the focus, still covering it.
                auto zoomed = [&](double zoom, double x, double y) {
                    const double size = 100.0 * zoom;
                    return percentRect(qBound(100.0 - size, 50.0 - x * size, 0.0),
                                       qBound(100.0 - size, 50.0 - y * size, 0.0),
                                       size,
                                       size);
                };
                const auto whole = percentRect(0, 0, 100, 100);
                const auto close = zoomed(1.0 + amount, focusX, focusY);
                QString from, to;
                if (effect == QLatin1String("zoom_in")) {
                    from = whole;
                    to = close;
                } else if (effect == QLatin1String("zoom_out")) {
                    from = close;
                    to = whole;
                } else if (effect == QLatin1String("pan_left")
                           || effect == QLatin1String("pan_right")) {
                    const auto left = zoomed(1.0 + amount, 0.0, focusY);
                    const auto right = zoomed(1.0 + amount, 1.0, focusY);
                    // The view moves right: the picture slides left.
                    from = effect == QLatin1String("pan_right") ? left : right;
                    to = effect == QLatin1String("pan_right") ? right : left;
                } else {
                    return failure(QStringLiteral("effect: use zoom_in, zoom_out, pan_left or "
                                                  "pan_right."));
                }
                showProjectInPlayer();
                const int row
                    = setClipFrame(track, clip, QStringLiteral("0=%1;-1=%2").arg(from, to), error);
                if (row < 0)
                    return failure(error);
                return Mcp::ToolResult::success(QJsonObject{{"track", track},
                                                            {"clip", clipJson(track, clip)},
                                                            {"filter", filterJson(row)}});
            });
        });

    schemas << clipSchema(R"json(
                  "corner": {"type": "string", "enum": ["top_left", "top_right", "bottom_left", "bottom_right", "center"],
                    "description": "Where the small picture goes (default bottom_right)."},
                  "size": {"type": "number", "minimum": 0.1, "maximum": 0.8,
                    "description": "Its width as a fraction of the frame (default 0.33)."},
                  "margin": {"type": "number", "minimum": 0, "maximum": 0.2,
                    "description": "Space to the edges as a fraction of the frame (default 0.04)."})json");
    add("picture_in_picture",
        "Picture in picture",
        "Makes a timeline clip a small picture over the video below it, in a corner (for "
        "example a face cam over a screen recording). The clip should be on a video track "
        "above another clip; add_track and move_clip put it there. Uses its Size, Position & "
        "Rotate filter.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Picture in picture"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                if (multitrack()->index(track).data(MultitrackModel::IsAudioRole).toBool())
                    return failure(QStringLiteral("%1 is an audio track.").arg(trackCode(track)));
                const auto corner = arguments.value("corner").toString(
                    QStringLiteral("bottom_right"));
                const double size = 100.0 * arguments.value("size").toDouble(1.0 / 3.0);
                const double margin = 100.0 * arguments.value("margin").toDouble(0.04);
                double x = 100.0 - size - margin, y = 100.0 - size - margin;
                if (corner.startsWith(QLatin1String("top")))
                    y = margin;
                if (corner.endsWith(QLatin1String("left")))
                    x = margin;
                if (corner == QLatin1String("center"))
                    x = y = (100.0 - size) / 2.0;
                else if (!QStringList{"top_left", "top_right", "bottom_left", "bottom_right"}
                              .contains(corner))
                    return failure(QStringLiteral("corner: use top_left, top_right, bottom_left, "
                                                  "bottom_right or center."));
                showProjectInPlayer();
                const int row = setClipFrame(track, clip, percentRect(x, y, size, size), error);
                if (row < 0)
                    return failure(error);
                QJsonObject result{{"track", track},
                                   {"clip", clipJson(track, clip)},
                                   {"filter", filterJson(row)}};
                // Is there a picture under it?
                const auto index = clipModelIndex(track, clip);
                const int start = index.data(MultitrackModel::StartRole).toInt();
                bool below = false;
                for (int other = track + 1; other < trackCount() && !below; ++other) {
                    if (multitrack()->index(other).data(MultitrackModel::IsAudioRole).toBool())
                        continue;
                    if (start
                        >= multitrack()->index(other).data(MultitrackModel::DurationRole).toInt())
                        continue;
                    const int under = multitrack()->clipIndex(other, start);
                    below = under >= 0 && under < clipCountOf(other)
                            && !clipModelIndex(other, under)
                                    .data(MultitrackModel::IsBlankRole)
                                    .toBool();
                }
                if (!below)
                    result["note"] = QStringLiteral(
                        "Nothing is under this clip, so black fills the rest of the frame: put "
                        "it on a video track above another clip (add_track, move_clip).");
                return Mcp::ToolResult::success(result);
            });
        });

    add("add_track",
        "Add track",
        "Adds a video track (above the others) or an audio track (below the others).",
        R"json({"type": "object",
                "properties": {"type": {"type": "string", "enum": ["video", "audio"]}},
                "required": ["type"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            const bool audio = arguments.value("type").toString() == QLatin1String("audio");
            return edit(audio ? tr("Add audio track") : tr("Add video track"), [&]() {
                showProjectInPlayer();
                const int track = audio ? timeline()->addAudioTrack() : timeline()->addVideoTrack();
                if (track < 0 || track >= trackCount())
                    return failure(QStringLiteral("Shotcut could not add the track."));
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", trackJson(track, false, false)},
                                {"tracks", trackCodes().join(", ")}});
            });
        });

    add("set_track",
        "Set track",
        "Renames a track or changes its mute, hidden (video tracks) or locked state.",
        R"json({"type": "object",
                "properties": {
                  "track": {"type": ["integer", "string"], "description": "Track index or code (V1, A1...)."},
                  "name": {"type": "string"},
                  "muted": {"type": "boolean"},
                  "hidden": {"type": "boolean"},
                  "locked": {"type": "boolean"}},
                "required": ["track"], "additionalProperties": false})json",
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Change track"), [&]() {
                int track = -1;
                QString error;
                if (!resolveTrack(arguments.value("track"), track, error))
                    return failure(error);
                const auto index = multitrack()->index(track);
                if (arguments.contains("name") && !arguments.value("name").isNull())
                    timeline()->setTrackName(track, arguments.value("name").toString());
                if (arguments.contains("muted") && !arguments.value("muted").isNull()
                    && index.data(MultitrackModel::IsMuteRole).toBool()
                           != arguments.value("muted").toBool())
                    timeline()->toggleTrackMute(track);
                if (arguments.contains("hidden") && !arguments.value("hidden").isNull()) {
                    if (index.data(MultitrackModel::IsAudioRole).toBool())
                        return failure(QStringLiteral("Audio tracks cannot be hidden; mute them."));
                    if (index.data(MultitrackModel::IsHiddenRole).toBool()
                        != arguments.value("hidden").toBool())
                        timeline()->toggleTrackHidden(track);
                }
                if (arguments.contains("locked") && !arguments.value("locked").isNull())
                    timeline()->setTrackLock(track, arguments.value("locked").toBool());
                return Mcp::ToolResult::success(trackJson(track, false, false));
            });
        });

    add("select_clips",
        "Select clips",
        "Selects timeline clips, like clicking them (an empty list clears the selection). "
        "Other tools and actions such as timelineCopyAction work on the selection.",
        R"json({"type": "object",
                "properties": {"clips": {"type": "array",
                  "items": {"type": "object",
                    "properties": {
                      "track": {"type": ["integer", "string"]},
                      "clip": {"type": "integer", "minimum": 0}},
                    "required": ["track", "clip"]}}},
                "required": ["clips"], "additionalProperties": false})json",
        editing(true),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                QList<QPoint> points;
                for (const auto &value : arguments.value("clips").toArray()) {
                    int track = -1, clip = -1;
                    QString error;
                    if (!resolveClip(value.toObject(), track, clip, error))
                        return failure(error);
                    points << QPoint(clip, track);
                }
                showProjectInPlayer();
                if (!points.isEmpty())
                    timeline()->setCurrentTrack(points.first().y());
                timeline()->setSelection(points);
                timeline()->flushSelection();
                QJsonArray selection;
                for (const auto &point : timeline()->selection())
                    selection.append(QJsonObject{{"track", point.y()},
                                                 {"clip", clipJson(point.y(), point.x())}});
                return Mcp::ToolResult::success(QJsonObject{{"selection", selection}});
            });
        });

    // --- Filters -----------------------------------------------------------------------

    schemas << clipSchema(R"json(
                  "filter_id": {"type": "string", "description": "An id from list_filters."},
                  "parameters": {"type": "object",
                    "description": "Optional MLT properties to set, such as {\"level\": 1.5}."})json",
                          "[\"filter_id\"]");
    add("add_filter",
        "Add filter",
        "Adds a filter (from list_filters) to a timeline clip, like \"+\" in the Filters "
        "panel, which then shows it with its default settings. parameters sets MLT "
        "properties of the new filter (see get_clip_filters for their names).",
        schemas.last().constData(),
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Add filter"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                QmlMetadata *meta = filters()->metadata(arguments.value("filter_id").toString());
                if (!meta)
                    return failure(QStringLiteral("Unknown filter id \"%1\": use list_filters.")
                                       .arg(arguments.value("filter_id").toString()));
                // The Filters panel shows the new filter and its interface sets the defaults.
                const int row = addClipFilter(track,
                                              clip,
                                              meta->uniqueId(),
                                              arguments.value("parameters").toObject(),
                                              error);
                if (row < 0)
                    return failure(error);
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track},
                                {"clip", clip},
                                {"filter", filterJson(row)},
                                {"filters", filters()->attachedModel()->rowCount()}});
            });
        });

    schemas << clipSchema(R"json(
                  "filter_index": {"type": "integer", "minimum": 0, "description": "From get_clip_filters."},
                  "parameters": {"type": "object", "description": "MLT properties to set, such as {\"level\": 1.5}."})json",
                          "[\"filter_index\", \"parameters\"]");
    add("set_filter_param",
        "Set filter parameters",
        "Changes parameters (MLT properties) of a filter of a timeline clip, as one undo "
        "step. get_clip_filters lists the current values.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Change filter"), [&]() {
                int track = -1, clip = -1, row = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error)
                    || !loadClipFilters(track, clip, error)
                    || !resolveFilterRow(arguments, row, error))
                    return failure(error);
                const auto parameters = arguments.value("parameters").toObject();
                if (parameters.isEmpty())
                    return failure(QStringLiteral("Pass at least one parameter."));
                selectFilter(row);
                QmlFilter *filter = filters()->currentFilter();
                if (!filter || !filter->service().is_valid())
                    return failure(QStringLiteral("Could not edit the filter."));
                const bool ok = setFilterParameters(filter,
                                                    filters()->attachedModel()->name(row),
                                                    parameters,
                                                    error);
                if (!ok)
                    return failure(error);
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track}, {"clip", clip}, {"filter", filterJson(row)}});
            });
        });

    schemas << clipSchema(R"json(
                  "filter_index": {"type": "integer", "minimum": 0, "description": "From get_clip_filters."},
                  "enabled": {"type": "boolean"})json",
                          "[\"filter_index\", \"enabled\"]");
    add("set_filter_enabled",
        "Enable or disable filter",
        "Turns a filter of a timeline clip on or off, like its switch in the Inspector.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Enable filter"), [&]() {
                int track = -1, clip = -1, row = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error)
                    || !loadClipFilters(track, clip, error)
                    || !resolveFilterRow(arguments, row, error))
                    return failure(error);
                auto model = filters()->attachedModel();
                const bool enabled = arguments.value("enabled").toBool();
                if ((model->data(model->index(row), Qt::CheckStateRole).toInt() == Qt::Checked)
                    != enabled)
                    model->setData(model->index(row),
                                   enabled ? Qt::Checked : Qt::Unchecked,
                                   Qt::CheckStateRole);
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track}, {"clip", clip}, {"filter", filterJson(row)}});
            });
        });

    schemas << clipSchema(R"json(
                  "filter_index": {"type": "integer", "minimum": 0, "description": "From get_clip_filters."})json",
                          "[\"filter_index\"]");
    add("remove_filter",
        "Remove filter",
        "Removes a filter from a timeline clip.",
        schemas.last().constData(),
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Remove filter"), [&]() {
                int track = -1, clip = -1, row = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error)
                    || !loadClipFilters(track, clip, error)
                    || !resolveFilterRow(arguments, row, error))
                    return failure(error);
                auto model = filters()->attachedModel();
                const auto name = model->name(row);
                model->remove(row);
                return Mcp::ToolResult::success(
                    QJsonObject{{"removed", name}, {"filters", clipFiltersJson()}});
            });
        });

    // --- Finishing (Stage 3): export, transitions, titles, volume, markers --------------

    add("export_video",
        "Export video",
        "Renders the timeline to a video file in the background, like Export > Export "
        "Video/Audio, and returns at once with the job (get_jobs follows it). Profiles: "
        "youtube_1080p (H.264/AAC MP4 1080p, for YouTube), youtube_4k (2160p) and draft "
        "(small 360p MP4 to review a cut quickly). The size follows the shape of the "
        "project: a vertical project gives a vertical video. By default the file goes to the "
        "Videos folder, named after the project.",
        R"json({"type": "object",
                "properties": {
                  "profile": {"type": "string", "enum": ["youtube_1080p", "youtube_4k", "draft"]},
                  "path": {"type": "string", "description": "The .mp4 file to write (absolute path)."},
                  "overwrite": {"type": "boolean", "description": "Replace the file if it exists (default false)."}},
                "required": ["profile"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                const auto profile = exportProfile(arguments.value("profile").toString());
                if (!profile)
                    return failure(QStringLiteral("Unknown profile: use youtube_1080p, "
                                                  "youtube_4k or draft."));
                if (!MAIN.isMultitrackValid() || !MAIN.multitrack())
                    return failure(QStringLiteral("The timeline is empty: add clips first."));
                QString target, error;
                if (!checkExportTarget(*profile,
                                       arguments.value("path").toString(),
                                       arguments.value("overwrite").toBool(),
                                       target,
                                       error))
                    return failure(error);
                return startExport(*profile, target);
            });
        });

    add("get_jobs",
        "Get jobs",
        "The jobs of Shotcut AI (exports and other background work, as in the Jobs panel): "
        "index, label, status (pending, running, paused, done, failed or stopped), progress "
        "while running and the output file.",
        R"json({"type": "object", "properties": {}, "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &) {
            return run([]() {
                QJsonArray jobs;
                const auto list = JOBS.jobs();
                for (int i = 0; i < list.size(); ++i)
                    jobs.append(jobJson(i, list.at(i)));
                return Mcp::ToolResult::success(QJsonObject{{"jobs", jobs}});
            });
        });

    schemas << clipSchema(R"json(
                  "duration": {"type": ["number", "string"], "description": "Length of the crossfade (default 0.5 s)."})json");
    add("add_transition",
        "Add transition",
        "Adds a crossfade (dissolve, with the audio mixed) between a timeline clip and the "
        "clip just before it on the same track, like dragging a clip over the previous one. "
        "The clip and the ones after it move left by the duration, so no gap appears. The "
        "two clips must touch.",
        schemas.last().constData(),
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Add transition"), [&]() {
                int track = -1, clip = -1, duration = 0;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                const auto durationValue = arguments.value("duration");
                if (durationValue.isUndefined() || durationValue.isNull())
                    duration = qMax(1, qRound(MLT.profile().fps() / 2.0));
                else if (!parseTime(durationValue, duration, error))
                    return failure(error);
                if (duration < 1)
                    return failure(QStringLiteral("The duration must be at least one frame."));
                if (clip < 1 || isBlank(track, clip - 1))
                    return failure(QStringLiteral("The clip must come right after another clip "
                                                  "on its track (no gap between them)."));
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                const auto here = clipModelIndex(track, clip);
                const auto before = clipModelIndex(track, clip - 1);
                const int start = here.data(MultitrackModel::StartRole).toInt();
                if (duration >= here.data(MultitrackModel::DurationRole).toInt()
                    || duration >= before.data(MultitrackModel::DurationRole).toInt())
                    return failure(
                        QStringLiteral("The crossfade must be shorter than both clips."));
                const int position = start - duration;
                if (!multitrack()->addTransitionValid(track, track, clip, position, true))
                    return failure(
                        QStringLiteral("Shotcut cannot add a transition here (an "
                                       "adjustment clip or a transition is in the way)."));
                showProjectInPlayer();
                auto command
                    = new Timeline::AddTransitionCommand(*timeline(), track, clip, position, true);
                MAIN.undoStack()->push(command);
                const int transition = command->getTransitionIndex();
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track},
                                {"transition", clipJson(track, transition)},
                                {"clips", trackJson(track, true, false)}});
            });
        });

    add("add_title",
        "Add title",
        "Adds a text over the video from a time and for a duration, on a video track named "
        "Titles that is created above the others when needed. Positions: top, center "
        "(a big title) or bottom (like a caption). The text is white with a dark outline; "
        "a background makes it easier to read over busy video.",
        R"json({"type": "object",
                "properties": {
                  "text": {"type": "string"},
                  "start": {"type": ["number", "string"], "description": "When it appears (seconds or timecode)."},
                  "duration": {"type": ["number", "string"], "description": "How long it stays (default 3 s)."},
                  "position": {"type": "string", "enum": ["top", "center", "bottom"]},
                  "color": {"type": "string", "description": "Text color such as #FFFFFF (default: the style's)."},
                  "background": {"type": "boolean", "description": "A dark box behind the text (default: the style's)."},
                  "style": {"type": "string", "enum": ["classic", "bold", "boxed", "minimal"],
                    "description": "classic (white, dark outline; default), bold (big yellow, for reels), boxed (white on a dark box) or minimal."}},
                "required": ["text", "start"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Add title"), [&]() {
                int start = 0, duration = 0;
                QString error;
                const auto text = arguments.value("text").toString();
                if (text.trimmed().isEmpty())
                    return failure(QStringLiteral("Pass the text of the title."));
                if (!MAIN.isMultitrackValid())
                    return failure(QStringLiteral("The timeline is empty: add clips first."));
                if (!parseTime(arguments.value("start"), start, error))
                    return failure(error);
                const auto durationValue = arguments.value("duration");
                if (durationValue.isUndefined() || durationValue.isNull())
                    duration = qRound(3 * MLT.profile().fps());
                else if (!parseTime(durationValue, duration, error))
                    return failure(error);
                if (duration < 1)
                    return failure(QStringLiteral("The duration must be at least one frame."));
                QColor color;
                if (arguments.contains("color")) {
                    color = QColor(arguments.value("color").toString());
                    if (!color.isValid())
                        return failure(QStringLiteral("The color must look like #FFFFFF."));
                }
                const auto style = arguments.value("style").toString(QStringLiteral("classic"));
                if (!textStyle(style))
                    return failure(QStringLiteral("Unknown style: use %1.")
                                       .arg(textStyleIds().join(QStringLiteral(", "))));
                bool created = false;
                const int track = titlesTrack(created);
                if (track < 0)
                    return failure(QStringLiteral("Shotcut could not add the Titles track."));
                if (timeline()->isTrackLocked(track))
                    return failure(QStringLiteral("Track %1 is locked.").arg(trackCode(track)));
                const int clip = placeTitle(track,
                                            start,
                                            duration,
                                            text,
                                            arguments.value("position").toString(),
                                            color,
                                            arguments.contains("background")
                                                ? int(arguments.value("background").toBool())
                                                : -1,
                                            style,
                                            error);
                if (clip < 0)
                    return failure(error);
                return Mcp::ToolResult::success(QJsonObject{{"track", track},
                                                            {"track_created", created},
                                                            {"clip", clipJson(track, clip)}});
            });
        });

    schemas << clipSchema(R"json(
                  "gain_db": {"type": "number", "minimum": -70, "maximum": 24,
                    "description": "Change of volume in dB: -6 is about half as loud, +6 twice; 0 resets."})json",
                          "[\"gain_db\"]");
    add("set_volume",
        "Set volume",
        "Changes the volume of a timeline clip with Shotcut's Gain / Volume filter (one filter "
        "per clip: calling it again changes the same filter).",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Set volume"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                const double gain = arguments.value("gain_db").toDouble();
                const QJsonObject parameters{{"level", gain}};
                int row = clipFilterRow(track, clip, QStringLiteral("audioGain"));
                if (row >= 0) {
                    selectFilter(row);
                    QmlFilter *filter = filters()->currentFilter();
                    if (!filter || !filter->service().is_valid())
                        return failure(QStringLiteral("Could not edit the volume."));
                    const bool ok = setFilterParameters(filter,
                                                        filters()->attachedModel()->name(row),
                                                        parameters,
                                                        error);
                    if (!ok)
                        return failure(error);
                } else {
                    row = addClipFilter(track, clip, QStringLiteral("audioGain"), parameters, error);
                    if (row < 0)
                        return failure(error);
                }
                return Mcp::ToolResult::success(
                    QJsonObject{{"track", track}, {"clip", clip}, {"filter", filterJson(row)}});
            });
        });

    schemas << clipSchema(R"json(
                  "target_lufs": {"type": "number", "minimum": -40, "maximum": -5,
                    "description": "Loudness to reach (default -14, the level of YouTube and social networks)."})json");
    add("normalize_audio",
        "Normalize audio",
        "Evens out the loudness of a timeline clip to a target (default -14 LUFS) with "
        "Shotcut's Normalize: One Pass filter, so that quiet and loud clips sound alike. "
        "analyze_audio of shotcut-analysis measures the loudness of a file.",
        schemas.last().constData(),
        editing(true),
        [this](const QJsonObject &arguments) {
            return edit(tr("Normalize audio"), [&]() {
                int track = -1, clip = -1;
                QString error;
                if (!resolveClip(arguments, track, clip, error))
                    return failure(error);
                const double target = arguments.value("target_lufs").toDouble(-14.0);
                const QJsonObject parameters{{"target_loudness", target}};
                int row = clipFilterRow(track, clip, QStringLiteral("dynamic_loudness"));
                if (row >= 0) {
                    selectFilter(row);
                    QmlFilter *filter = filters()->currentFilter();
                    if (!filter || !filter->service().is_valid())
                        return failure(QStringLiteral("Could not edit the normalization."));
                    const bool ok = setFilterParameters(filter,
                                                        filters()->attachedModel()->name(row),
                                                        parameters,
                                                        error);
                    if (!ok)
                        return failure(error);
                } else {
                    row = addClipFilter(track,
                                        clip,
                                        QStringLiteral("dynamic_loudness"),
                                        parameters,
                                        error);
                    if (row < 0)
                        return failure(error);
                }
                return Mcp::ToolResult::success(QJsonObject{{"track", track},
                                                            {"clip", clip},
                                                            {"target_lufs", target},
                                                            {"filter", filterJson(row)}});
            });
        });

    add("add_marker",
        "Add marker",
        "Adds a marker to the timeline at a time (or a range with end), with a note, so that "
        "the user and the AI can mark moments (the Markers panel lists them).",
        R"json({"type": "object",
                "properties": {
                  "time": {"type": ["number", "string"]},
                  "end": {"type": ["number", "string"], "description": "Makes a range marker."},
                  "text": {"type": "string"},
                  "color": {"type": "string", "description": "Such as #FF7A45 (default: the marker color of the settings)."}},
                "required": ["time"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Add marker"), [&]() {
                int start = 0, end = -1;
                QString error;
                if (!MAIN.isMultitrackValid())
                    return failure(QStringLiteral("The timeline is empty: add clips first."));
                if (!parseTime(arguments.value("time"), start, error))
                    return failure(error);
                if (arguments.contains("end") && !arguments.value("end").isNull()
                    && !parseTime(arguments.value("end"), end, error))
                    return failure(error);
                if (end >= 0 && end < start)
                    return failure(QStringLiteral("end must come after time."));
                Markers::Marker marker;
                marker.text = arguments.value("text").toString();
                marker.start = start;
                marker.end = end >= 0 ? end : start;
                marker.color = QColor(arguments.value("color").toString());
                if (!marker.color.isValid())
                    marker.color = Settings.markerColor();
                showProjectInPlayer();
                auto markers = timeline()->markersModel();
                const int before = markers->getMarkers().size();
                markers->append(marker);
                if (markers->getMarkers().size() <= before)
                    return failure(QStringLiteral("Shotcut could not add the marker."));
                return Mcp::ToolResult::success(
                    QJsonObject{{"marker",
                                 QJsonObject{{"index", before},
                                             {"text", marker.text},
                                             {"start", timeJson(marker.start)},
                                             {"end", timeJson(marker.end)}}},
                                {"markers", before + 1}});
            });
        });

    add("list_markers",
        "List markers",
        "The markers of the timeline: index, text, start, end and color.",
        R"json({"type": "object", "properties": {}, "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &) {
            return run([]() {
                QJsonArray list;
                const auto markers = timeline()->markersModel()->getMarkers();
                for (int i = 0; i < markers.size(); ++i)
                    list.append(QJsonObject{{"index", i},
                                            {"text", markers.at(i).text},
                                            {"start", timeJson(markers.at(i).start)},
                                            {"end", timeJson(markers.at(i).end)},
                                            {"color", markers.at(i).color.name()}});
                return Mcp::ToolResult::success(QJsonObject{{"markers", list}});
            });
        });

    // --- EditPlan ----------------------------------------------------------------------

    {
        auto inputSchema = QJsonObject{
            {"type", "object"},
            {"properties",
             QJsonObject{{"plan", EditPlan::inputSchema()},
                         {"dry_run",
                          QJsonObject{{"type", "boolean"},
                                      {"description",
                                       "Only check the plan and say what it would do (default "
                                       "false)."}}}}},
            {"required", QJsonArray{"plan"}},
            {"additionalProperties", false}};
        schemas << QJsonDocument(inputSchema).toJson(QJsonDocument::Compact);
    }
    add("apply_edit_plan",
        "Apply edit plan",
        "Builds a whole edit from an EditPlan v1 (clips with in/out, crossfades, fades, "
        "volume, filters, texts, markers and an optional export) in one call and one undo "
        "step. The plan is checked first: when something is wrong nothing changes and the "
        "errors say where (\"tracks[0].items[2].out\") and how to fix it. dry_run only checks "
        "it. export_edit_plan gives the current project as a plan to change and apply again "
        "with mode replace.",
        schemas.last().constData(),
        editing(false, true),
        [this](const QJsonObject &arguments) {
            const auto planJson = arguments.value("plan").toObject();
            const bool dryRun = arguments.value("dry_run").toBool();
            auto check = [&](EditPlan::Plan &plan, Mcp::ToolResult &result) {
                QStringList errors;
                if (!EditPlan::parse(planJson, planContext(), plan, errors)) {
                    result = failure(QStringLiteral("The plan was not applied; fix these "
                                                    "problems and try again:\n- %1")
                                         .arg(errors.join(QStringLiteral("\n- "))));
                    return false;
                }
                return true;
            };
            if (dryRun) {
                return run([&]() {
                    EditPlan::Plan plan;
                    Mcp::ToolResult result;
                    if (!check(plan, result))
                        return result;
                    auto summary = EditPlan::summary(plan, framesPerSecond());
                    summary["valid"] = true;
                    summary["next"] = QStringLiteral(
                        "Nothing changed. Call apply_edit_plan without dry_run to apply it.");
                    return Mcp::ToolResult::success(summary);
                });
            }
            QString exportTarget;
            const ExportProfile *profile = nullptr;
            auto result = edit(
                tr("Apply edit plan"),
                [&]() {
                    EditPlan::Plan plan;
                    Mcp::ToolResult result;
                    if (!check(plan, result))
                        return result;
                    QString error;
                    if (plan.hasExport) {
                        profile = exportProfile(plan.exportProfile);
                        if (!profile
                            || !checkExportTarget(*profile,
                                                  plan.exportPath,
                                                  plan.exportOverwrite,
                                                  exportTarget,
                                                  error))
                            return failure(
                                QStringLiteral("The plan was not applied: export: %1").arg(error));
                    }
                    if (!applyPlan(plan, error))
                        return failure(
                            QStringLiteral("The plan was not applied (nothing changed): %1")
                                .arg(error));
                    auto summary = EditPlan::summary(plan, framesPerSecond());
                    summary["timeline"] = timelineJson(false);
                    summary["undo"] = QStringLiteral(
                        "One undo (the undo tool or Ctrl+Z) reverts the whole plan.");
                    return Mcp::ToolResult::success(summary);
                },
                true);
            if (result.isError || !profile)
                return result;
            // The export is not part of the undo step.
            auto exported = run([&]() { return startExport(*profile, exportTarget); });
            if (exported.isError) {
                result.data["export_error"] = exported.text;
            } else {
                result.data["export"] = exported.data;
                result.data["next"] = QStringLiteral("Call get_jobs until the export is done.");
            }
            return result;
        });

    add("export_edit_plan",
        "Export edit plan",
        "The current project as an EditPlan v1: clips with in/out, crossfades, fades, volume, "
        "filters, texts and markers. Change it and give it to apply_edit_plan (mode replace) "
        "to rebuild the edit in one undo step.",
        R"json({"type": "object", "properties": {}, "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &) {
            return run([]() {
                QStringList warnings;
                QJsonObject result{{"plan", projectPlan(warnings)}};
                if (!warnings.isEmpty())
                    result["warnings"] = QJsonArray::fromStringList(warnings);
                return Mcp::ToolResult::success(result);
            });
        });

    // --- Review, subtitles and vertical video (Stage 6) ---------------------------------

    add("render_preview",
        "Render preview",
        "A contact sheet of the edit: frames spread over the whole timeline (or start to end) "
        "in one image, each with its time, so that you can review the video at a glance "
        "before exporting. Use get_frame to look closer at one moment.",
        R"json({"type": "object",
                "properties": {
                  "start": {"type": ["number", "string"], "description": "Default: the beginning."},
                  "end": {"type": ["number", "string"], "description": "Default: the end."},
                  "count": {"type": "integer", "minimum": 1, "maximum": 30, "description": "Frames (default 12)."},
                  "columns": {"type": "integer", "minimum": 1, "maximum": 8, "description": "Default 4."},
                  "frame_width": {"type": "integer", "minimum": 120, "maximum": 640, "description": "Width of each frame (default 240)."}},
                "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                if (!MAIN.isMultitrackValid() || !MAIN.multitrack())
                    return failure(QStringLiteral("The timeline is empty: add clips first."));
                const int length = MAIN.multitrack()->get_length();
                if (length < 1)
                    return failure(QStringLiteral("The timeline is empty: add clips first."));
                int start = 0, end = length - 1;
                QString error;
                if (arguments.contains("start")
                    && !parseTime(arguments.value("start"), start, error))
                    return failure(error);
                if (arguments.contains("end") && !parseTime(arguments.value("end"), end, error))
                    return failure(error);
                start = qBound(0, start, length - 1);
                end = qBound(start, end, length - 1);
                const int count = qBound(1, arguments.value("count").toInt(12), 30);
                const int columns = qBound(1, arguments.value("columns").toInt(4), qMin(8, count));
                const int width = qBound(120, arguments.value("frame_width").toInt(240), 640);
                const double aspect = MLT.profile().dar() > 0.0 ? MLT.profile().dar() : 16.0 / 9.0;
                const int height = qMax(2, qRound(width / aspect / 2.0) * 2);
                timeline()->subtitlesModel()->commitPendingChanges();
                // A copy, so that the player and the playhead do not move.
                Mlt::Producer copy(MLT.profile(),
                                   "xml-string",
                                   MLT.XML(MAIN.multitrack()).toUtf8().constData());
                if (!copy.is_valid())
                    return failure(QStringLiteral("Could not render the video."));
                const int label = 18, gap = 4;
                const int rows = (count + columns - 1) / columns;
                QImage sheet(columns * (width + gap) + gap,
                             rows * (height + label + gap) + gap,
                             QImage::Format_RGB888);
                sheet.fill(QColor(QStringLiteral("#16181c")));
                QPainter painter(&sheet);
                painter.setPen(QColor(QStringLiteral("#e8e8e8")));
                auto font = painter.font();
                font.setPixelSize(12);
                painter.setFont(font);
                QJsonArray frames;
                for (int i = 0; i < count; ++i) {
                    const int position = count == 1 ? start
                                                    : start
                                                          + qRound64(double(end - start) * i
                                                                     / (count - 1));
                    const auto image = MLT.image(copy, position, width, height);
                    const int x = gap + (i % columns) * (width + gap);
                    const int y = gap + (i / columns) * (height + label + gap);
                    if (!image.isNull())
                        painter.drawImage(QRect(x, y, width, height), image);
                    painter.drawText(QRect(x, y + height, width, label),
                                     Qt::AlignCenter,
                                     QStringLiteral("%1  %2").arg(i + 1).arg(timecodeOf(position)));
                    frames.append(QJsonObject{{"index", i + 1}, {"time", timeJson(position)}});
                }
                painter.end();
                QByteArray bytes;
                QBuffer buffer(&bytes);
                buffer.open(QIODevice::WriteOnly);
                sheet.save(&buffer, "JPG", 80);
                auto result = Mcp::ToolResult::success(
                    QJsonObject{{"frames", frames},
                                {"columns", columns},
                                {"size",
                                 QStringLiteral("%1x%2").arg(sheet.width()).arg(sheet.height())}});
                result.extraContent.append(
                    QJsonObject{{"type", "image"},
                                {"data", QString::fromLatin1(bytes.toBase64())},
                                {"mimeType", "image/jpeg"}});
                return result;
            });
        });

    add("review_timeline",
        "Review timeline",
        "Checks the edit like an editor would before exporting and lists what to fix, each "
        "with its time and how to fix it: black frames (nothing on the video tracks), flash "
        "cuts (very short clips), texts too short to read or shown at the same time, sound "
        "after the picture ends or music that stops early, muted or hidden tracks with clips, "
        "very loud clips and an ending without a fade. Then look with render_preview.",
        R"json({"type": "object", "properties": {}, "additionalProperties": false})json",
        readOnly(),
        [this](const QJsonObject &) {
            return run([]() {
                if (!MAIN.isMultitrackValid() || !MAIN.multitrack())
                    return failure(QStringLiteral("The timeline is empty: add clips first."));
                const double fps = framesPerSecond();
                const int duration = MAIN.multitrack()->get_length();
                QJsonArray issues;
                auto issue = [&](const char *severity,
                                 const char *type,
                                 int start,
                                 int end,
                                 const QString &where,
                                 const QString &message,
                                 const QString &fix) {
                    QJsonObject json{{"severity", severity},
                                     {"type", type},
                                     {"start", secondsOf(start)},
                                     {"message", message},
                                     {"fix", fix}};
                    if (end > start)
                        json["end"] = secondsOf(end);
                    if (!where.isEmpty())
                        json["where"] = where;
                    issues.append(json);
                };
                auto isTitle = [](int track, int clip) {
                    auto info = multitrack()->getClipInfo(track, clip);
                    return info && info->producer
                           && QString::fromUtf8(info->producer->parent().get("mlt_service"))
                                  == QLatin1String("color")
                           && QString::fromUtf8(info->producer->parent().get("resource"))
                                  .endsWith(QLatin1String("00000000"));
                };
                // What the picture shows, track by track.
                QList<QPair<int, int>> covered;
                QList<QPair<int, int>> titles;
                QStringList titleTexts;
                int videoEnd = 0, audioEnd = 0;
                for (int track = 0; track < trackCount(); ++track) {
                    const auto index = multitrack()->index(track);
                    const bool audio = index.data(MultitrackModel::IsAudioRole).toBool();
                    const auto code = trackCode(track);
                    int clips = 0;
                    for (int clip = 0; clip < clipCountOf(track); ++clip) {
                        const auto clipIndex = clipModelIndex(track, clip);
                        if (clipIndex.data(MultitrackModel::IsBlankRole).toBool())
                            continue;
                        ++clips;
                        const int start = clipIndex.data(MultitrackModel::StartRole).toInt();
                        const int length = clipIndex.data(MultitrackModel::DurationRole).toInt();
                        const auto where = QStringLiteral("%1 clip %2").arg(code).arg(clip);
                        if (audio) {
                            audioEnd = qMax(audioEnd, start + length);
                        } else if (isTitle(track, clip)) {
                            titles.append({start, start + length});
                            QString text;
                            auto info = multitrack()->getClipInfo(track, clip);
                            for (int i = 0; info && i < info->producer->filter_count(); ++i) {
                                std::unique_ptr<Mlt::Filter> filter(info->producer->filter(i));
                                if (filter && QString::fromUtf8(filter->get("argument")).size())
                                    text = QString::fromUtf8(filter->get("argument"));
                            }
                            titleTexts << text;
                            const int words = text.split(QRegularExpression(QStringLiteral("\\s+")),
                                                         Qt::SkipEmptyParts)
                                                  .size();
                            const double readable = qMax(1.5, 0.5 + words / 3.0);
                            if (length < qRound(readable * fps))
                                issue("warning",
                                      "text_too_short",
                                      start,
                                      start + length,
                                      where,
                                      QStringLiteral("\"%1\" is on screen %2 s; %3 words need "
                                                     "about %4 s to read.")
                                          .arg(text.left(40))
                                          .arg(secondsOf(length))
                                          .arg(words)
                                          .arg(round3(readable)),
                                      QStringLiteral("Make it longer (trim_clip with negative "
                                                     "values) or shorter."));
                        } else if (!index.data(MultitrackModel::IsHiddenRole).toBool()) {
                            covered.append({start, start + length});
                            videoEnd = qMax(videoEnd, start + length);
                            if (!clipIndex.data(MultitrackModel::IsTransitionRole).toBool()
                                && length < qRound(0.4 * fps))
                                issue("warning",
                                      "flash_cut",
                                      start,
                                      start + length,
                                      where,
                                      QStringLiteral("A clip of %1 s flashes by.")
                                          .arg(secondsOf(length)),
                                      QStringLiteral(
                                          "Remove it (remove_clip) or make it at least 0.5 s."));
                        }
                        // Very loud clips.
                        auto info = multitrack()->getClipInfo(track, clip);
                        for (int i = 0;
                             info && info->producer && i < info->producer->filter_count();
                             ++i) {
                            std::unique_ptr<Mlt::Filter> filter(info->producer->filter(i));
                            if (filter
                                && QString::fromUtf8(filter->get(kShotcutFilterProperty))
                                       == QLatin1String("audioGain")
                                && filter->get_double("level") > 6.0)
                                issue("warning",
                                      "too_loud",
                                      start,
                                      start + length,
                                      where,
                                      QStringLiteral("The volume is raised %1 dB: it may distort.")
                                          .arg(round3(filter->get_double("level"))),
                                      QStringLiteral("Use normalize_audio instead of a big gain."));
                        }
                    }
                    if (clips > 0 && index.data(MultitrackModel::IsMuteRole).toBool())
                        issue("warning",
                              "muted_track",
                              0,
                              0,
                              code,
                              QStringLiteral(
                                  "Track %1 is muted: its sound will not be in the video.")
                                  .arg(code),
                              QStringLiteral("Unmute it with set_track if it should be heard."));
                    if (clips > 0 && !audio && index.data(MultitrackModel::IsHiddenRole).toBool())
                        issue("warning",
                              "hidden_track",
                              0,
                              0,
                              code,
                              QStringLiteral("Track %1 is hidden: its clips will not be seen.")
                                  .arg(code),
                              QStringLiteral("Show it with set_track if it should be seen."));
                }
                // Black: moments that no visible video clip covers.
                std::sort(covered.begin(), covered.end());
                int cursor = 0;
                for (const auto &range : covered) {
                    if (range.first > cursor)
                        issue("error",
                              "black",
                              cursor,
                              range.first,
                              QString(),
                              QStringLiteral("The picture is black from %1 to %2 s.")
                                  .arg(secondsOf(cursor))
                                  .arg(secondsOf(range.first)),
                              QStringLiteral("Close the gap (move_clip) or put a clip there."));
                    cursor = qMax(cursor, range.second);
                }
                if (cursor < duration && cursor > 0)
                    issue("error",
                          "black",
                          cursor,
                          duration,
                          QString(),
                          QStringLiteral("The picture is black at the end, from %1 s.")
                              .arg(secondsOf(cursor)),
                          QStringLiteral(
                              "Trim the sound or the texts that go on after the video."));
                // Texts at the same time.
                for (int i = 0; i < titles.size(); ++i) {
                    for (int j = i + 1; j < titles.size(); ++j) {
                        const int from = qMax(titles.at(i).first, titles.at(j).first);
                        const int to = qMin(titles.at(i).second, titles.at(j).second);
                        if (to > from)
                            issue("info",
                                  "texts_together",
                                  from,
                                  to,
                                  QString(),
                                  QStringLiteral("\"%1\" and \"%2\" are on screen together.")
                                      .arg(titleTexts.at(i).left(30), titleTexts.at(j).left(30)),
                                  QStringLiteral(
                                      "Check that they do not cover each other (render_preview)."));
                    }
                }
                // Sound and picture end together.
                if (audioEnd > videoEnd + qRound(0.5 * fps))
                    issue("warning",
                          "sound_after_picture",
                          videoEnd,
                          audioEnd,
                          QString(),
                          QStringLiteral("The sound goes on %1 s after the picture ends.")
                              .arg(secondsOf(audioEnd - videoEnd)),
                          QStringLiteral("Trim the audio to end with the video, with a fade out."));
                else if (audioEnd > 0 && audioEnd < videoEnd - qRound(fps))
                    issue("info",
                          "music_ends_early",
                          audioEnd,
                          videoEnd,
                          QString(),
                          QStringLiteral("The audio tracks stop %1 s before the end.")
                              .arg(secondsOf(videoEnd - audioEnd)),
                          QStringLiteral(
                              "Make the music last to the end, or fade it out on purpose."));
                // The ending.
                bool fadedEnd = false;
                for (int track = 0; track < videoTrackCount(); ++track) {
                    for (int clip = 0; clip < clipCountOf(track); ++clip) {
                        const auto clipIndex = clipModelIndex(track, clip);
                        if (!clipIndex.data(MultitrackModel::IsBlankRole).toBool()
                            && clipIndex.data(MultitrackModel::StartRole).toInt()
                                       + clipIndex.data(MultitrackModel::DurationRole).toInt()
                                   >= videoEnd
                            && clipIndex.data(MultitrackModel::FadeOutRole).toInt() > 0)
                            fadedEnd = true;
                    }
                }
                if (videoEnd > 0 && !fadedEnd)
                    issue("info",
                          "hard_ending",
                          videoEnd,
                          videoEnd,
                          QString(),
                          QStringLiteral("The video ends without a fade."),
                          QStringLiteral("A fade out of about 1 s (set_fade) ends it softly."));
                QJsonObject counts{{"error", 0}, {"warning", 0}, {"info", 0}};
                for (const auto &value : issues) {
                    const auto severity = value.toObject().value("severity").toString();
                    counts[severity] = counts.value(severity).toInt() + 1;
                }
                const QJsonArray
                    checklist{"The first 3 seconds show what the video is about.",
                              "Every text is readable and stays long enough.",
                              "No black frames, jumps or cuts in the middle of a word.",
                              "The voice is clear; the music stays under it.",
                              "It ends cleanly: a fade, a final title or a call to action."};
                return Mcp::ToolResult::success(
                    QJsonObject{{"duration", timeJson(duration)},
                                {"issues", issues},
                                {"counts", counts},
                                {"verdict",
                                 counts.value("error").toInt() > 0
                                     ? QStringLiteral("Fix the errors before exporting.")
                                     : QStringLiteral("No errors; look at the warnings and the "
                                                      "checklist with render_preview.")},
                                {"checklist", checklist}});
            });
        });

    add("add_subtitles",
        "Add subtitles",
        "Adds subtitles to the video, burned in with a style: a new subtitle track (Subtitles "
        "panel) and Shotcut's Subtitle Burn In filter on the output. The items are timeline "
        "times, for example the segments of transcribe from shotcut-analysis (move them if "
        "the clip does not start at 0 or was cut). words_per_item splits them into short "
        "pieces, as reels do (1 to 3 words). Styles: classic, bold (big yellow, for reels), "
        "boxed and minimal.",
        R"json({"type": "object",
                "properties": {
                  "items": {"type": "array", "minItems": 1, "items": {"type": "object",
                    "properties": {"start": {"type": ["number", "string"]}, "end": {"type": ["number", "string"]},
                      "text": {"type": "string"}},
                    "required": ["start", "end", "text"], "additionalProperties": false}},
                  "style": {"type": "string", "enum": ["classic", "bold", "boxed", "minimal"]},
                  "position": {"type": "string", "enum": ["bottom", "center", "top"], "description": "Default bottom."},
                  "words_per_item": {"type": "integer", "minimum": 1, "maximum": 20},
                  "name": {"type": "string", "description": "Name of the subtitle track."},
                  "language": {"type": "string", "description": "Such as es or en."}},
                "required": ["items"], "additionalProperties": false})json",
        editing(),
        [this](const QJsonObject &arguments) {
            return edit(tr("Add subtitles"), [&]() {
                if (!MAIN.isMultitrackValid())
                    return failure(QStringLiteral("The timeline is empty: add clips first."));
                auto model = timeline()->subtitlesModel();
                if (!model->isValid())
                    return failure(QStringLiteral("The project cannot have subtitles yet."));
                const auto style = arguments.value("style").toString(QStringLiteral("classic"));
                if (!textStyle(style))
                    return failure(QStringLiteral("Unknown style: use %1.")
                                       .arg(textStyleIds().join(QStringLiteral(", "))));
                const double fps = framesPerSecond();
                const int perItem = arguments.value("words_per_item").toInt(0);
                struct Piece
                {
                    qint64 start;
                    qint64 end;
                    QString text;
                };
                QList<Piece> pieces;
                const auto items = arguments.value("items").toArray();
                for (int i = 0; i < items.size(); ++i) {
                    const auto item = items.at(i).toObject();
                    int start = 0, end = 0;
                    QString error;
                    if (!parseTime(item.value("start"), start, error)
                        || !parseTime(item.value("end"), end, error))
                        return failure(QStringLiteral("items[%1]: %2").arg(i).arg(error));
                    const auto text = item.value("text").toString().simplified();
                    if (text.isEmpty() || end <= start)
                        continue;
                    const qint64 from = qRound64(start * 1000.0 / fps);
                    const qint64 to = qRound64(end * 1000.0 / fps);
                    const auto words = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                    if (perItem <= 0 || words.size() <= perItem) {
                        pieces.append({from, to, text});
                        continue;
                    }
                    // Short pieces, timed by their share of the letters.
                    const double total = text.size();
                    double offset = 0.0;
                    for (int w = 0; w < words.size(); w += perItem) {
                        const auto piece = words.mid(w, perItem).join(QLatin1Char(' '));
                        const double share = (piece.size() + 1) / (total + 1);
                        const qint64 pieceStart = from + qRound64(offset * (to - from));
                        offset = qMin(1.0, offset + share);
                        const qint64 pieceEnd = w + perItem >= words.size()
                                                    ? to
                                                    : from + qRound64(offset * (to - from));
                        pieces.append({pieceStart, qMax(pieceStart + 1, pieceEnd), piece});
                    }
                }
                if (pieces.isEmpty())
                    return failure(QStringLiteral("No item has text and an end after its start."));
                std::sort(pieces.begin(), pieces.end(), [](const Piece &a, const Piece &b) {
                    return a.start < b.start;
                });
                QList<Subtitles::SubtitleItem> subtitleItems;
                for (int i = 0; i < pieces.size(); ++i) {
                    auto end = pieces.at(i).end;
                    if (i + 1 < pieces.size())
                        end = qMin(end, pieces.at(i + 1).start); // no overlap
                    if (end <= pieces.at(i).start)
                        continue;
                    subtitleItems.append({pieces.at(i).start, end, pieces.at(i).text.toStdString()});
                }
                auto base = arguments.value("name").toString().trimmed();
                if (base.isEmpty())
                    base = tr("Subtitles");
                auto name = base;
                for (int n = 2; model->getTrackIndex(name) >= 0; ++n)
                    name = QStringLiteral("%1 %2").arg(base).arg(n);
                SubtitlesModel::SubtitleTrack track{name, arguments.value("language").toString()};
                showProjectInPlayer();
                model->importSubtitlesToNewTrack(track, subtitleItems);
                model->commitPendingChanges();
                if (model->getTrackIndex(name) < 0)
                    return failure(QStringLiteral("Shotcut could not add the subtitle track."));
                const auto position = arguments.value("position").toString(QStringLiteral("bottom"));
                QString geometry = QStringLiteral("10%/76%:80%x18%"),
                        valign = QStringLiteral("bottom");
                if (position == QLatin1String("center")) {
                    geometry = QStringLiteral("10%/41%:80%x18%");
                    valign = QStringLiteral("middle");
                } else if (position == QLatin1String("top")) {
                    geometry = QStringLiteral("10%/6%:80%x18%");
                    valign = QStringLiteral("top");
                }
                auto parameters = textStyleParameters(style, QColor(), -1);
                parameters.insert("feed", name);
                parameters.insert("geometry", geometry);
                parameters.insert("valign", valign);
                parameters.insert("halign", "center");
                parameters.insert("shotcut:usePointSize", 1);
                // Subtitles are smaller than titles: a thinner outline reads better.
                parameters.insert("size",
                                  MLT.profile().height()
                                      / (style == QLatin1String("bold") ? 10 : 18));
                parameters.insert("outline", qMin(4, parameters.value("outline").toInt()));
                QString error;
                if (addOutputFilter(QStringLiteral("subtitles"), parameters, error) < 0)
                    return failure(error);
                return Mcp::ToolResult::success(QJsonObject{{"track", name},
                                                            {"items", subtitleItems.size()},
                                                            {"style", style},
                                                            {"position", position}});
            });
        });

    add("reframe_vertical",
        "Reframe vertical",
        "Makes a vertical (9:16) version of the project for Reels, Shorts or TikTok: a new "
        "project file next to the current one, where each clip fills the vertical frame "
        "(cropping the sides), and opens it. With follow, the crop of each video clip "
        "follows its subject (what moves, people) like a camera operator: calm, with a jump "
        "only at a cut; otherwise it is centered. The current project is not changed; it "
        "must be saved first (save_project). Then move a clip's framing with "
        "set_filter_param on its Size, Position & Rotate filter.",
        R"json({"type": "object",
                "properties": {
                  "name": {"type": "string", "description": "File name of the new project (default: the current name + \" (9x16)\")."},
                  "follow": {"type": "boolean", "description": "Follow the subject of each video clip (default false: centered). Takes a few seconds per minute of video."},
                  "overwrite": {"type": "boolean"}},
                "additionalProperties": false})json",
        editing(false, true),
        [this](const QJsonObject &arguments) {
            return run([&]() {
                if (!MAIN.isMultitrackValid())
                    return failure(QStringLiteral("The timeline is empty: add clips first."));
                const QFileInfo current(MAIN.fileName());
                if (MAIN.fileName().isEmpty() || !current.isFile() || MAIN.isWindowModified())
                    return failure(QStringLiteral(
                        "Save the project first (save_project, with the user's OK): the vertical "
                        "version is made from the saved file, which stays as it is."));
                const int width = MLT.profile().width(), height = MLT.profile().height();
                if (height >= width)
                    return failure(QStringLiteral("The project is already vertical or square."));
                auto name = QFileInfo(arguments.value("name").toString().trimmed()).fileName();
                if (name.isEmpty())
                    name = current.completeBaseName() + QStringLiteral(" (9x16)");
                if (!name.endsWith(QLatin1String(".mlt"), Qt::CaseInsensitive))
                    name += QStringLiteral(".mlt");
                const auto target = current.dir().absoluteFilePath(name);
                if (QFileInfo(target) == current)
                    return failure(
                        QStringLiteral("Give another name: the current project stays as it is."));
                if (QFileInfo::exists(target) && !arguments.value("overwrite").toBool())
                    return failure(
                        QStringLiteral("%1 already exists: pass overwrite true, or another name.")
                            .arg(QDir::toNativeSeparators(target)));
                QFile file(current.absoluteFilePath());
                QDomDocument dom;
                if (!file.open(QIODevice::ReadOnly) || !dom.setContent(&file))
                    return failure(QStringLiteral("Could not read the project file."));
                file.close();
                // The frame: as tall as the old one was wide (1920x1080 -> 1080x1920).
                const int newWidth = height, newHeight = width;
                const auto profiles = dom.elementsByTagName("profile");
                if (profiles.isEmpty())
                    return failure(QStringLiteral("The project file has no video mode."));
                for (int i = 0; i < profiles.size(); ++i) {
                    auto profile = profiles.at(i).toElement();
                    profile.setAttribute("width", newWidth);
                    profile.setAttribute("height", newHeight);
                    profile.setAttribute("sample_aspect_num", 1);
                    profile.setAttribute("sample_aspect_den", 1);
                    const int divisor = std::gcd(newWidth, newHeight);
                    profile.setAttribute("display_aspect_num", newWidth / divisor);
                    profile.setAttribute("display_aspect_den", newHeight / divisor);
                    profile
                        .setAttribute("description",
                                      QStringLiteral("%1x%2 vertical").arg(newWidth).arg(newHeight));
                }
                // The clips of the video tracks fill the frame.
                QSet<QString> videoProducers;
                // The parts of each producer that the timeline uses (frames), to follow.
                QHash<QString, QList<QPair<int, int>>> ranges;
                Mlt::Producer timeline(MLT.profile(), "color", "black");
                const bool follow = arguments.value("follow").toBool();
                int followed = 0;
                const auto playlists = dom.elementsByTagName("playlist");
                for (int i = 0; i < playlists.size(); ++i) {
                    const auto playlist = playlists.at(i).toElement();
                    bool audio = false;
                    for (auto property = playlist.firstChildElement("property"); !property.isNull();
                         property = property.nextSiblingElement("property")) {
                        if (property.attribute("name") == QLatin1String(kAudioTrackProperty)
                            && property.text() == QLatin1String("1"))
                            audio = true;
                    }
                    if (audio)
                        continue;
                    for (auto entry = playlist.firstChildElement("entry"); !entry.isNull();
                         entry = entry.nextSiblingElement("entry")) {
                        videoProducers.insert(entry.attribute("producer"));
                        ranges[entry.attribute("producer")].append(
                            {timeline.time_to_frames(entry.attribute("in").toUtf8().constData()),
                             timeline.time_to_frames(entry.attribute("out").toUtf8().constData())});
                    }
                }
                auto property = [&dom](const QString &name, const QString &value) {
                    auto element = dom.createElement("property");
                    element.setAttribute("name", name);
                    element.appendChild(dom.createTextNode(value));
                    return element;
                };
                int reframed = 0;
                for (const char *tag : {"producer", "chain"}) {
                    const auto elements = dom.elementsByTagName(tag);
                    for (int i = 0; i < elements.size(); ++i) {
                        auto element = elements.at(i).toElement();
                        if (!videoProducers.contains(element.attribute("id")))
                            continue;
                        QHash<QString, QString> properties;
                        for (auto child = element.firstChildElement("property"); !child.isNull();
                             child = child.nextSiblingElement("property"))
                            properties.insert(child.attribute("name"), child.text());
                        if (properties.value("mlt_service") == QLatin1String("color"))
                            continue; // titles and backgrounds already fill the frame
                        // With fill, the picture is scaled into the rectangle keeping its
                        // shape: a rectangle as tall as the frame (as wide, for a picture
                        // narrower than 9:16) covers it, and its x chooses what is seen.
                        // (Without fill, an export keeps the picture at its own size.)
                        double aspect = double(width) / height;
                        const double mediaWidth = properties.value("meta.media.width").toDouble();
                        const double mediaHeight = properties.value("meta.media.height").toDouble();
                        if (mediaWidth > 0 && mediaHeight > 0) {
                            const double num
                                = properties.value("meta.media.sample_aspect_num").toDouble();
                            const double den
                                = properties.value("meta.media.sample_aspect_den").toDouble();
                            aspect = mediaWidth * (num > 0 && den > 0 ? num / den : 1.0)
                                     / mediaHeight;
                        }
                        const double pictureWidth = qMax(double(newWidth), newHeight * aspect);
                        const double pictureHeight = pictureWidth / aspect;
                        // The rectangle that puts \a center (0 to 1 of the picture's width) in
                        // the middle of the vertical frame, with the picture covering it.
                        auto rectFor = [&](double center) {
                            const double x = qBound(newWidth - pictureWidth,
                                                    newWidth / 2.0 - center * pictureWidth,
                                                    0.0);
                            return QStringLiteral("%1 %2 %3 %4 1")
                                .arg(round3(x))
                                .arg(round3((newHeight - pictureHeight) / 2.0))
                                .arg(round3(pictureWidth))
                                .arg(round3(pictureHeight));
                        };
                        auto rect = rectFor(0.5);
                        int filterIn = -1, filterOut = -1;
                        const auto service = properties.value("mlt_service");
                        if (follow && !ranges.value(element.attribute("id")).isEmpty()
                            && service != QLatin1String("qimage")
                            && service != QLatin1String("pixbuf")) {
                            QString resource = properties.value("resource");
                            if (service != QLatin1String("timewarp")
                                && QFileInfo(resource).isRelative())
                                resource = current.dir().absoluteFilePath(resource);
                            const auto keyframes
                                = followSubject(service == QLatin1String("timewarp")
                                                    ? QStringLiteral("timewarp:") + resource
                                                    : resource,
                                                ranges.value(element.attribute("id")),
                                                newWidth / pictureWidth,
                                                rectFor,
                                                filterIn,
                                                filterOut);
                            if (!keyframes.isEmpty()) {
                                rect = keyframes;
                                ++followed;
                            }
                        }
                        auto filter = dom.createElement("filter");
                        if (filterIn >= 0) {
                            filter.setAttribute("in", filterIn);
                            filter.setAttribute("out", filterOut);
                        }
                        filter.appendChild(property("mlt_service", "affine"));
                        filter.appendChild(property(kShotcutFilterProperty, "affineSizePosition"));
                        filter.appendChild(property("transition.fill", "1"));
                        filter.appendChild(property("transition.distort", "0"));
                        filter.appendChild(property("transition.rect", rect));
                        filter.appendChild(property("transition.valign", "middle"));
                        filter.appendChild(property("transition.halign", "center"));
                        filter.appendChild(property("transition.threads", "0"));
                        element.appendChild(filter);
                        ++reframed;
                    }
                }
                QFile out(target);
                if (!out.open(QIODevice::WriteOnly))
                    return failure(
                        QStringLiteral("Cannot write %1.").arg(QDir::toNativeSeparators(target)));
                out.write(dom.toByteArray(2));
                out.close();
                MAIN.open(target);
                if (QFileInfo(MAIN.fileName()).absoluteFilePath()
                    != QFileInfo(target).absoluteFilePath())
                    return failure(QStringLiteral("Shotcut could not open %1.")
                                       .arg(QDir::toNativeSeparators(target)));
                QJsonObject
                    result{{"file", QDir::toNativeSeparators(target)},
                           {"original", QDir::toNativeSeparators(current.absoluteFilePath())},
                           {"size", QStringLiteral("%1x%2").arg(newWidth).arg(newHeight)},
                           {"clips_reframed", reframed},
                           {"next",
                            QStringLiteral(
                                "Check it with render_preview; export with the same profiles "
                                "(the size follows the shape).")}};
                if (follow)
                    result["clips_following_the_subject"] = followed;
                return Mcp::ToolResult::success(result);
            });
        });
}

// ---------------------------------------------------------------------------------------
// For people who do not edit video: what the server tells the AI, and ready-made requests.

QString AiTools::stepPrefix()
{
    return tr("AI: %1").arg(QString());
}

QString AiTools::instructions()
{
    return QStringLiteral(
        "Shotcut AI is a video editor that is open on this computer: every tool acts on it "
        "live and the user sees the result at once. Start with get_state, then get_timeline "
        "or get_playlist. Times are seconds (or a timecode such as 00:01:02.500). Tracks are "
        "0-based indices from the top of the timeline, or names such as \"V1\" or \"A1\"; "
        "clips are 0-based indices within their track from get_timeline, or their uuid. Each "
        "edit is one undoable step named \"AI: ...\" (the undo tool reverts it). Use get_frame "
        "to look at the video after a change, and list_actions with run_action for anything "
        "else that Shotcut can do. To finish a video: add_transition, add_title, set_volume, "
        "normalize_audio and add_marker; export_video renders it (draft for a quick look, "
        "youtube_1080p when it is done) and get_jobs follows the export. To build or rebuild "
        "a whole edit, prefer one EditPlan: apply_edit_plan (with dry_run first to check it) "
        "places clips, crossfades, fades, volume, filters, texts, markers and the export in "
        "one call and one undo step, and export_edit_plan gives the current edit as a plan "
        "to change and apply again. Before saying that a video is done, check it with "
        "review_timeline and look at it with render_preview. add_subtitles burns in "
        "subtitles with a style (classic, bold, boxed or minimal, like titles) and "
        "reframe_vertical makes a 9:16 copy for reels (follow: true keeps each subject in the "
        "frame); ken_burns moves slowly over a photo and picture_in_picture puts a clip in a "
        "corner over another. set_clip_speed gives a clip slow "
        "motion or plays it faster, speed_ramp changes its speed gradually, and adjust_color "
        "corrects or grades the color of a clip or of the whole video (a plan has speed and "
        "grade for each clip too).\n\n"
        "The user may never have edited a video. Answer in the user's language, in plain "
        "words, and explain any editing term that you use. Look at the material before "
        "editing (with the shotcut-analysis server when it is connected). Before a big "
        "change (more than a few clips, removing material, starting over) say your plan in 3 "
        "to 5 short points and wait for the user's OK. Never delete the user's files and "
        "never overwrite a project file without asking. Every step can be undone with Ctrl+Z "
        "in Shotcut AI or from its AI Assistant panel; say so when it helps. When you finish, "
        "say in a few lines what changed and suggest what the user could ask next. The "
        "prompts of this server are ready-made requests for common jobs.");
}

namespace {

QString argumentOr(const QJsonObject &arguments, const char *name, const QString &fallback)
{
    const auto value = arguments.value(QLatin1String(name)).toString().trimmed();
    return value.isEmpty() ? fallback : value;
}

/// How the AI works with someone who does not edit video, added to every recipe.
QString beginnerWay()
{
    return AiTools::tr(
        "I do not know how to edit video: talk to me in plain words. First look at the "
        "material, then tell me your plan in 3 to 5 short points and wait for my OK. When "
        "you finish, tell me what changed and what I could ask next.");
}

} // namespace

QList<AiTools::Recipe> AiTools::recipes()
{
    QList<Recipe> list;
    list.append({QStringLiteral("make_video"),
                 tr("Make a video with my clips"),
                 tr("Picks the best moments of your clips and puts them in order."),
                 {{QStringLiteral("folder"),
                   tr("The folder with the clips (empty: the clips already in the project)"),
                   false},
                  {QStringLiteral("duration"), tr("How long, for example 1 minute"), false},
                  {QStringLiteral("style"), tr("The feel, for example calm, fast or funny"), false}},
                 [](const QJsonObject &arguments) {
                     return tr("Make a video of %1 with %2. Style: %3. Pick the best moments, put "
                               "them in a good order and leave out what does not work (shaky, too "
                               "dark, long silences).")
                                .arg(argumentOr(arguments, "duration", tr("about 1 minute")),
                                     arguments.contains("folder")
                                         ? tr("the clips in the folder %1")
                                               .arg(arguments.value("folder").toString())
                                         : tr("the clips in my project"),
                                     argumentOr(arguments, "style", tr("natural")))
                            + QLatin1Char(' ') + beginnerWay();
                 }});
    list.append({QStringLiteral("remove_silences"),
                 tr("Remove silences and pauses"),
                 tr("Cuts out long pauses when people speak, between words."),
                 {},
                 [](const QJsonObject &) {
                     return tr("Remove the long silences and pauses from the speech in my "
                               "project. Cut between words, never in the middle of one, and "
                               "keep short natural pauses.")
                            + QLatin1Char(' ') + beginnerWay();
                 }});
    list.append(
        {QStringLiteral("cut_to_music"),
         tr("Add music and cut to the beat"),
         tr("Adds a song and makes the cuts follow its rhythm."),
         {{QStringLiteral("music"), tr("The music file (empty: the one in the project)"), false}},
         [](const QJsonObject &arguments) {
             return tr("Add the music %1 to my video and make the cuts follow its beat. When "
                       "someone speaks, the music must be quieter so the voice is clear.")
                        .arg(argumentOr(arguments, "music", tr("that is in my project")))
                    + QLatin1Char(' ') + beginnerWay();
         }});
    list.append({QStringLiteral("transcribe_speech"),
                 tr("Write down what is said"),
                 tr("Transcribes the speech, with times and a subtitle file."),
                 {},
                 [](const QJsonObject &) {
                     return tr("Transcribe what is said in my video. Give me the text with "
                               "times, and an SRT subtitle file that I can open in the "
                               "Subtitles panel of Shotcut AI.")
                            + QLatin1Char(' ') + beginnerWay();
                 }});
    list.append({QStringLiteral("explain_project"),
                 tr("Explain my project"),
                 tr("Tells you what is in your project, without changing anything."),
                 {},
                 [](const QJsonObject &) {
                     return tr("Explain to me in plain words what is in my project now: the "
                               "clips, how long it is and what each track does. Do not change "
                               "anything.");
                 }});
    list.append({QStringLiteral("review_video"),
                 tr("Review my video"),
                 tr("Watches your video like an editor and says what to improve."),
                 {},
                 [](const QJsonObject &) {
                     return tr("Watch my video as an editor would and tell me what to improve: "
                               "black gaps, cuts in the middle of a word, sound that is too "
                               "loud or too quiet, clips that are too long. Do not change "
                               "anything until I choose the fixes I want.");
                 }});
    list.append(
        {QStringLiteral("prepare_for_youtube"),
         tr("Get it ready for YouTube"),
         tr("Checks the format, the sound and the start for YouTube."),
         {},
         [](const QJsonObject &) {
             return tr("Get my video ready for YouTube (16:9, 1080p): check the format of the "
                       "project, that the sound is about -14 LUFS and never clips, that the "
                       "first seconds are strong and that there are no black gaps. Then export "
                       "it with export_video (youtube_1080p) and tell me where the file is.")
                    + QLatin1Char(' ') + beginnerWay();
         }});
    return list;
}

void AiTools::registerPrompts(Mcp::Server &server)
{
    for (const auto &recipe : recipes())
        server.addPrompt(Mcp::Prompt{recipe.name,
                                     recipe.title,
                                     recipe.description,
                                     recipe.arguments,
                                     recipe.text});
}
