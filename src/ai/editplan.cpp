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

#include "editplan.h"

#include <cmath>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>

namespace EditPlan {

namespace {

const int kMaxErrors = 20;

double seconds(int frames, double fps)
{
    return std::round(frames / fps * 1000.0) / 1000.0;
}

QString secondsText(int frames, double fps)
{
    return QString::number(seconds(frames, fps)) + QStringLiteral(" s");
}

bool isColor(const QString &text)
{
    static const QRegularExpression color(QStringLiteral("^#([0-9A-Fa-f]{6}|[0-9A-Fa-f]{8})$"));
    return color.match(text).hasMatch();
}

/// Collects the problems of a plan.
class Checker
{
public:
    Checker(const Context &context, QStringList &errors)
        : m_context(context)
        , m_errors(errors)
    {}

    void fail(const QString &where, const QString &message)
    {
        if (m_errors.size() < kMaxErrors)
            m_errors << (where.isEmpty() ? message : QStringLiteral("%1: %2").arg(where, message));
        else if (m_errors.size() == kMaxErrors)
            m_errors << QStringLiteral("... and more problems: fix these first.");
    }

    /// Checks that \a object only has the \a allowed keys. \a unsupported explains keys of
    /// the draft format that v1 does not take.
    void checkKeys(const QJsonObject &object,
                   const QString &where,
                   const QStringList &allowed,
                   const QHash<QString, QString> &unsupported = {})
    {
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            if (allowed.contains(it.key()))
                continue;
            const auto at = where.isEmpty() ? it.key() : where + QLatin1Char('.') + it.key();
            if (unsupported.contains(it.key()))
                fail(at, unsupported.value(it.key()));
            else
                fail(at,
                     QStringLiteral("unknown key; the keys here are %1.")
                         .arg(allowed.join(QStringLiteral(", "))));
        }
    }

    bool time(const QJsonObject &object, const char *key, const QString &where, int &frames)
    {
        QString error;
        if (!parseTime(object.value(QLatin1String(key)), m_context.fps, frames, error)) {
            fail(where + QLatin1Char('.') + QLatin1String(key), error);
            return false;
        }
        return true;
    }

    bool number(const QJsonObject &object,
                const char *key,
                const QString &where,
                double minimum,
                double maximum,
                double &value)
    {
        const auto json = object.value(QLatin1String(key));
        if (!json.isDouble() || json.toDouble() < minimum || json.toDouble() > maximum) {
            fail(where + QLatin1Char('.') + QLatin1String(key),
                 QStringLiteral("must be a number from %1 to %2.").arg(minimum).arg(maximum));
            return false;
        }
        value = json.toDouble();
        return true;
    }

    bool boolean(const QJsonObject &object, const char *key, const QString &where, bool &value)
    {
        const auto json = object.value(QLatin1String(key));
        if (!json.isBool()) {
            fail(where + QLatin1Char('.') + QLatin1String(key),
                 QStringLiteral("must be true or false."));
            return false;
        }
        value = json.toBool();
        return true;
    }

    /// The file of a media reference, opened once.
    bool media(const QString &reference, const QString &where, QString &path, MediaInfo &info)
    {
        path = m_mediaTable.value(reference);
        if (path.isEmpty() && m_context.resolveMedia)
            path = m_context.resolveMedia(reference);
        if (path.isEmpty()) {
            fail(where,
                 QStringLiteral("unknown media \"%1\": add it to the plan's \"media\" table, use "
                                "an id from get_timeline or get_playlist (m1...), or an absolute "
                                "path.")
                     .arg(reference));
            return false;
        }
        return probe(path, where, info);
    }

    bool probe(const QString &path, const QString &where, MediaInfo &info)
    {
        if (m_probed.contains(path)) {
            info = m_probed.value(path);
            return true;
        }
        if (m_unusable.contains(path)) {
            fail(where, m_unusable.value(path));
            return false;
        }
        QString error;
        if (!m_context.probe || !m_context.probe(path, info, error)) {
            if (error.isEmpty())
                error = QStringLiteral("cannot open %1.").arg(path);
            m_unusable.insert(path, error);
            fail(where, error);
            return false;
        }
        m_probed.insert(path, info);
        return true;
    }

    void addMediaEntry(const QString &key, const QString &path) { m_mediaTable.insert(key, path); }

private:
    const Context &m_context;
    QStringList &m_errors;
    QHash<QString, QString> m_mediaTable;
    QHash<QString, MediaInfo> m_probed;
    QHash<QString, QString> m_unusable;
};

void parseClip(Checker &check,
               const Context &context,
               const QJsonObject &json,
               Item &item,
               const Item *previous,
               int trackEnd)
{
    const double fps = context.fps;
    const auto &where = item.where;
    check.checkKeys(json,
                    where,
                    {"media",
                     "in",
                     "out",
                     "duration",
                     "start",
                     "transition_in",
                     "fade_in",
                     "fade_out",
                     "volume_db",
                     "loudness_lufs",
                     "filters",
                     "grade",
                     "speed",
                     "keep_pitch"},
                    {{"duck_under", "not in EditPlan v1: lower the music with volume_db instead."},
                     {"end",
                      "clips take in and out (seconds of the file) or duration; start places "
                      "them on the timeline."}});
    const auto reference = json.value("media").toString().trimmed();
    if (reference.isEmpty()) {
        check.fail(where + ".media",
                   "each clip needs \"media\": a key of the \"media\" table, an id such as m1 "
                   "or an absolute path (a text item needs \"text\").");
        return;
    }
    MediaInfo info;
    if (!check.media(reference, where + ".media", item.path, info))
        return;
    item.still = info.still;

    int in = 0;
    if (json.contains("in") && !check.time(json, "in", where, in))
        return;
    int end = 0; // exclusive, in the file
    if (json.contains("out") && json.contains("duration")) {
        check.fail(where, "give out or duration, not both.");
        return;
    } else if (json.contains("out")) {
        if (!check.time(json, "out", where, end))
            return;
    } else if (json.contains("duration")) {
        int duration = 0;
        if (!check.time(json, "duration", where, duration))
            return;
        end = in + duration;
    } else {
        end = info.length;
    }
    if (!info.still) {
        // Rounding seconds to frames may pass the end by one frame.
        if (end == info.length + 1)
            end = info.length;
        if (in >= info.length) {
            check.fail(where + ".in",
                       QStringLiteral("%1 is past the end of %2 (%3 long).")
                           .arg(secondsText(in, fps),
                                QFileInfo(item.path).fileName(),
                                secondsText(info.length, fps)));
            return;
        }
        if (end > info.length) {
            check.fail(where + (json.contains("duration") ? ".duration" : ".out"),
                       QStringLiteral("the clip would end at %1 but %2 is %3 long: use out %4 "
                                      "or less.")
                           .arg(secondsText(end, fps),
                                QFileInfo(item.path).fileName(),
                                secondsText(info.length, fps),
                                QString::number(seconds(info.length, fps))));
            return;
        }
    }
    if (end <= in) {
        check.fail(where, "out must come after in (the clip needs at least one frame).");
        return;
    }
    item.in = in;
    item.out = end - 1;
    item.length = end - in;
    if (json.contains("speed")) {
        if (!check.number(json, "speed", where, kMinSpeed, kMaxSpeed, item.speed))
            return;
        if (info.still && !qFuzzyCompare(item.speed, 1.0)) {
            check.fail(where + ".speed",
                       "a still image has no speed: give it the duration it should last.");
            return;
        }
        // in and out stay times of the file; on the timeline the clip lasts less or more.
        item.length = qMax(1, int(std::lround((end - in) / item.speed)));
    }
    if (json.contains("keep_pitch"))
        check.boolean(json, "keep_pitch", where, item.keepPitch);

    if (json.contains("transition_in")) {
        const auto transition = json.value("transition_in").toObject();
        const auto at = where + ".transition_in";
        check.checkKeys(transition, at, {"type", "duration"});
        const auto type = transition.value("type").toString(QStringLiteral("crossfade"));
        if (type == QLatin1String("crossfade")) {
            int duration = qRound(fps / 2.0);
            if (transition.contains("duration") && !check.time(transition, "duration", at, duration))
                return;
            if (!previous || previous->isText) {
                check.fail(at, "a crossfade needs a clip just before this one on the same track.");
                return;
            }
            if (json.contains("start")) {
                check.fail(where + ".start",
                           "an item with a crossfade follows the previous clip: remove start.");
                return;
            }
            if (previous->fadeOut > 0) {
                check.fail(QStringLiteral("%1.fade_out").arg(previous->where),
                           "remove the fade out: the crossfade of the next clip already "
                           "blends them.");
                return;
            }
            if (duration < 1 || duration >= item.length
                || duration + previous->crossfade >= previous->length) {
                check.fail(at + ".duration",
                           "the crossfade must be at least one frame and shorter than both "
                           "clips.");
                return;
            }
            item.crossfade = duration;
        } else if (type != QLatin1String("cut")) {
            check.fail(at + ".type", "use crossfade or cut.");
            return;
        }
    }

    if (item.crossfade > 0) {
        item.start = trackEnd - item.crossfade;
    } else if (json.contains("start")) {
        if (!check.time(json, "start", where, item.start))
            return;
        if (item.start < trackEnd) {
            check.fail(where + ".start",
                       QStringLiteral("%1 overlaps what comes before on this track (it ends at "
                                      "%2). Items of a track go in time order; put the clip on "
                                      "another track to layer it.")
                           .arg(secondsText(item.start, fps), secondsText(trackEnd, fps)));
            return;
        }
    } else {
        item.start = trackEnd;
    }

    if (json.contains("fade_in") && !check.time(json, "fade_in", where, item.fadeIn))
        return;
    if (json.contains("fade_out") && !check.time(json, "fade_out", where, item.fadeOut))
        return;
    if (item.fadeIn + item.fadeOut > item.length) {
        check.fail(where, "fade_in and fade_out together are longer than the clip.");
        return;
    }
    if (json.contains("volume_db"))
        item.hasVolume = check.number(json, "volume_db", where, -70.0, 24.0, item.volumeDb);
    if (json.contains("loudness_lufs"))
        item.hasLoudness
            = check.number(json, "loudness_lufs", where, -40.0, -5.0, item.loudnessLufs);
    if (json.contains("grade")) {
        QString error;
        if (!json.value("grade").isObject())
            check.fail(where + ".grade",
                       "must be an object such as {\"saturation\": 20, \"temperature\": 5500}.");
        else if (!colorFilters(json.value("grade").toObject(), item.filters, error))
            check.fail(where + ".grade." + error.section(QLatin1Char(':'), 0, 0),
                       error.section(QLatin1Char(':'), 1).trimmed());
        for (const auto &filter : item.filters) {
            if (context.hasFilter && !context.hasFilter(filter.id))
                check.fail(where + ".grade",
                           QStringLiteral("this Shotcut has no %1 filter.").arg(filter.id));
        }
    }
    const auto filters = json.value("filters");
    if (!filters.isUndefined() && !filters.isArray()) {
        check.fail(where + ".filters", "must be a list of {\"id\", \"params\"}.");
    } else {
        const auto list = filters.toArray();
        for (int i = 0; i < list.size(); ++i) {
            const auto at = QStringLiteral("%1.filters[%2]").arg(where).arg(i);
            const auto object = list.at(i).toObject();
            check.checkKeys(object, at, {"id", "params"});
            Filter filter;
            filter.id = object.value("id").toString();
            filter.params = object.value("params").toObject();
            if (filter.id.isEmpty() || (context.hasFilter && !context.hasFilter(filter.id))) {
                check.fail(at + ".id",
                           QStringLiteral("unknown filter \"%1\": use an id from list_filters.")
                               .arg(filter.id));
                continue;
            }
            bool scalars = true;
            for (const auto &value : filter.params)
                scalars = scalars && (value.isString() || value.isDouble() || value.isBool());
            if (!scalars) {
                check.fail(at + ".params", "the values must be strings, numbers or booleans.");
                continue;
            }
            item.filters << filter;
        }
    }
}

void parseText(
    Checker &check, const Context &context, const QJsonObject &json, Item &item, int trackEnd)
{
    const auto &where = item.where;
    item.isText = true;
    check.checkKeys(json,
                    where,
                    {"text", "start", "end", "duration", "position", "color", "background", "style"});
    item.text = json.value("text").toString();
    if (item.text.trimmed().isEmpty()) {
        check.fail(where + ".text", "the text is empty.");
        return;
    }
    if (!json.contains("start")) {
        check.fail(where + ".start", "a text needs start (when it appears).");
        return;
    }
    if (!check.time(json, "start", where, item.start))
        return;
    if (json.contains("end") && json.contains("duration")) {
        check.fail(where, "give end or duration, not both.");
        return;
    } else if (json.contains("end")) {
        int end = 0;
        if (!check.time(json, "end", where, end))
            return;
        item.length = end - item.start;
    } else if (json.contains("duration")) {
        if (!check.time(json, "duration", where, item.length))
            return;
    } else {
        item.length = qRound(3 * context.fps);
    }
    if (item.length < 1) {
        check.fail(where, "the text must last at least one frame (end after start).");
        return;
    }
    if (item.start < trackEnd) {
        check.fail(where + ".start",
                   QStringLiteral("%1 overlaps what comes before on this track (it ends at %2). "
                                  "Texts of a track go in time order; put texts that show "
                                  "together on two text tracks.")
                       .arg(secondsText(item.start, context.fps),
                            secondsText(trackEnd, context.fps)));
        return;
    }
    item.position = json.value("position").toString(QStringLiteral("center"));
    if (!QStringList{"top", "center", "bottom"}.contains(item.position))
        check.fail(where + ".position", "use top, center or bottom.");
    item.color = json.value("color").toString();
    if (json.contains("color") && !isColor(item.color))
        check.fail(where + ".color", "use a color such as #FFFFFF.");
    if (json.contains("background"))
        item.hasBackground = check.boolean(json, "background", where, item.background);
    item.style = json.value("style").toString(QStringLiteral("classic"));
    if (!context.textStyles.isEmpty() && !context.textStyles.contains(item.style))
        check.fail(where + ".style",
                   QStringLiteral("use %1.").arg(context.textStyles.join(QStringLiteral(", "))));
}

} // namespace

bool parseTime(const QJsonValue &value, double fps, int &frames, QString &error)
{
    if (fps <= 0.0)
        fps = 25.0;
    if (value.isDouble()) {
        const double number = value.toDouble();
        if (!std::isfinite(number) || number < 0.0) {
            error = QStringLiteral("a time must be 0 or more seconds.");
            return false;
        }
        frames = qRound(number * fps);
        return true;
    }
    if (value.isString()) {
        const auto text = value.toString().trimmed();
        bool ok = false;
        if (text.endsWith(QLatin1Char('f'), Qt::CaseInsensitive)) {
            frames = text.chopped(1).trimmed().toInt(&ok);
            if (ok && frames >= 0)
                return true;
        } else {
            const auto parts = text.split(QLatin1Char(':'));
            double total = 0.0;
            ok = parts.size() <= 3;
            for (const auto &part : parts) {
                if (!ok)
                    break;
                total = total * 60.0 + part.toDouble(&ok);
            }
            if (ok && std::isfinite(total) && total >= 0.0) {
                frames = qRound(total * fps);
                return true;
            }
        }
    }
    error = QStringLiteral("a time is seconds (a number) or a timecode such as \"01:02.5\".");
    return false;
}

bool parse(const QJsonObject &json, const Context &context, Plan &plan, QStringList &errors)
{
    errors.clear();
    plan = Plan();
    Checker check(context, errors);
    const double fps = context.fps > 0.0 ? context.fps : 25.0;

    check.checkKeys(json,
                    QString(),
                    {"version", "mode", "project", "media", "tracks", "markers", "export"},
                    {{"subtitles",
                      "subtitles are not in EditPlan v1 yet: after applying the plan, create "
                      "them in the Subtitles panel (Speech to Text)."}});
    if (json.value("version").toInt(-1) != kVersion || !json.value("version").isDouble())
        check.fail("version", QStringLiteral("must be %1.").arg(kVersion));

    plan.mode = json.value("mode").toString();
    if (plan.mode.isEmpty()) {
        if (context.timelineHasClips)
            check.fail("mode",
                       "the timeline has clips: pass \"replace\" (the plan becomes the whole "
                       "edit; one undo brings back the current one) or \"add\" (it adds to the "
                       "timeline).");
        plan.mode = QStringLiteral("replace");
    } else if (plan.mode != QLatin1String("replace") && plan.mode != QLatin1String("add")) {
        check.fail("mode", "use replace or add.");
    }
    const bool add = plan.mode == QLatin1String("add");

    int targetDuration = -1;
    if (json.contains("project")) {
        const auto project = json.value("project").toObject();
        check.checkKeys(project, "project", {"width", "height", "fps", "target_duration"});
        if (project.contains("target_duration"))
            check.time(project, "target_duration", "project", targetDuration);
        // The video mode is a setting of the project; a plan does not change it.
        const int width = project.value("width").toInt(context.width);
        const int height = project.value("height").toInt(context.height);
        const double planFps = project.value("fps").toDouble(fps);
        if (width != context.width || height != context.height || std::abs(planFps - fps) > 0.01)
            plan.warnings << QStringLiteral(
                                 "the plan asks for %1x%2 at %3 fps but the project is %4x%5 at "
                                 "%6 fps: a plan does not change the video mode (Settings > "
                                 "Video Mode).")
                                 .arg(width)
                                 .arg(height)
                                 .arg(planFps)
                                 .arg(context.width)
                                 .arg(context.height)
                                 .arg(std::round(fps * 1000.0) / 1000.0);
    }

    const auto media = json.value("media");
    if (!media.isUndefined() && !media.isObject())
        check.fail("media", "must be an object such as {\"c1\": {\"path\": \"...\"}}.");
    const auto table = media.toObject();
    for (auto it = table.constBegin(); it != table.constEnd(); ++it) {
        const auto at = QStringLiteral("media.%1").arg(it.key());
        auto path = it.value().isString() ? it.value().toString()
                                          : it.value().toObject().value("path").toString();
        if (it.value().isObject())
            check.checkKeys(it.value().toObject(), at, {"path"});
        if (path.trimmed().isEmpty()) {
            check.fail(at, "give the file as {\"path\": \"...\"}.");
            continue;
        }
        if (context.resolveMedia) {
            const auto resolved = context.resolveMedia(path);
            if (!resolved.isEmpty())
                path = resolved;
        }
        check.addMediaEntry(it.key(), path);
    }

    const auto tracksValue = json.value("tracks");
    if (!tracksValue.isArray()) {
        if (!add || !tracksValue.isUndefined())
            check.fail("tracks", "must be a list of tracks.");
    }
    const auto tracks = tracksValue.toArray();
    if (tracks.isEmpty() && !add)
        check.fail("tracks", "the plan needs at least one track.");

    int videoTracks = 0, audioTracks = 0;
    for (const auto &code : context.trackCodes) {
        if (add && code.startsWith(QLatin1Char('V')))
            ++videoTracks;
        else if (add && code.startsWith(QLatin1Char('A')))
            ++audioTracks;
    }
    QSet<QString> usedCodes;
    for (int t = 0; t < tracks.size(); ++t) {
        Track track;
        track.where = QStringLiteral("tracks[%1]").arg(t);
        const auto object = tracks.at(t).toObject();
        check.checkKeys(object, track.where, {"type", "track", "name", "muted", "hidden", "items"});
        track.type = object.value("type").toString();
        if (!QStringList{"video", "audio", "text"}.contains(track.type)) {
            check.fail(track.where + ".type", "use video, audio or text.");
            continue;
        }
        const bool audio = track.type == QLatin1String("audio");
        int trackEnd = 0;
        if (object.contains("track")) {
            const auto code = object.value("track").toString().trimmed().toUpper();
            const int index = context.trackCodes.indexOf(code);
            if (!add) {
                check.fail(track.where + ".track",
                           "only with mode add; with replace the tracks are V1, V2... and A1, "
                           "A2... in the order of the plan.");
                continue;
            }
            if (index < 0 || code.startsWith(QLatin1Char('A')) != audio) {
                check.fail(track.where + ".track",
                           QStringLiteral("use a %1 track of the timeline: %2.")
                               .arg(audio ? "audio" : "video",
                                    context.trackCodes
                                        .filter(QRegularExpression(audio ? "^A" : "^V"))
                                        .join(", ")));
                continue;
            }
            if (usedCodes.contains(code)) {
                check.fail(track.where + ".track", "another track of the plan already uses it.");
                continue;
            }
            track.code = code;
            track.existing = true;
            trackEnd = context.trackEnds.value(index);
        } else {
            track.code = audio ? QStringLiteral("A%1").arg(++audioTracks)
                               : QStringLiteral("V%1").arg(++videoTracks);
        }
        usedCodes.insert(track.code);
        if (object.contains("name"))
            track.name = object.value("name").toString();
        if (object.contains("muted"))
            track.hasMuted = check.boolean(object, "muted", track.where, track.muted);
        if (object.contains("hidden")) {
            if (audio)
                check.fail(track.where + ".hidden", "audio tracks cannot be hidden; use muted.");
            else
                track.hasHidden = check.boolean(object, "hidden", track.where, track.hidden);
        }

        // In mode add, the first clip can crossfade with the last clip of the track.
        Item lastClip;
        if (track.existing) {
            lastClip.where = QStringLiteral("the last clip of %1").arg(track.code);
            lastClip.length = context.trackLastClips.value(context.trackCodes.indexOf(track.code));
        }
        const auto items = object.value("items").toArray();
        if (!object.value("items").isArray())
            check.fail(track.where + ".items", "must be a list of items.");
        for (int i = 0; i < items.size(); ++i) {
            Item item;
            item.where = QStringLiteral("%1.items[%2]").arg(track.where).arg(i);
            const auto itemJson = items.at(i).toObject();
            if (itemJson.contains("text")) {
                if (audio) {
                    check.fail(item.where, "texts go on a video or text track, not on audio.");
                    continue;
                }
                parseText(check, context, itemJson, item, trackEnd);
            } else {
                if (track.type == QLatin1String("text")) {
                    check.fail(item.where,
                               "a text track only takes texts (\"text\"); put clips on a video "
                               "track.");
                    continue;
                }
                parseClip(check,
                          context,
                          itemJson,
                          item,
                          !track.items.isEmpty() ? &track.items.last()
                          : lastClip.length > 0  ? &lastClip
                                                 : nullptr,
                          trackEnd);
            }
            if (item.length <= 0)
                continue;
            trackEnd = item.start + item.length;
            track.items << item;
        }
        plan.duration = qMax(plan.duration, trackEnd);
        plan.tracks << track;
    }

    const auto markers = json.value("markers").toArray();
    for (int i = 0; i < markers.size(); ++i) {
        const auto where = QStringLiteral("markers[%1]").arg(i);
        const auto object = markers.at(i).toObject();
        check.checkKeys(object,
                        where,
                        {"time", "end", "text", "color"},
                        {{"note", "call it text."}});
        Marker marker;
        if (!check.time(object, "time", where, marker.start))
            continue;
        marker.end = marker.start;
        if (object.contains("end") && !check.time(object, "end", where, marker.end))
            continue;
        if (marker.end < marker.start) {
            check.fail(where + ".end", "must come after time.");
            continue;
        }
        marker.text = object.value("text").toString();
        marker.color = object.value("color").toString();
        if (!marker.color.isEmpty() && !isColor(marker.color)) {
            check.fail(where + ".color", "use a color such as #FF7A45.");
            continue;
        }
        plan.markers << marker;
    }

    if (json.contains("export")) {
        const auto object = json.value("export").toObject();
        check.checkKeys(object, "export", {"profile", "path", "overwrite"});
        plan.hasExport = true;
        plan.exportProfile = object.value("profile").toString();
        plan.exportPath = object.value("path").toString();
        plan.exportOverwrite = object.value("overwrite").toBool();
        if (!context.exportProfiles.contains(plan.exportProfile))
            check.fail("export.profile",
                       QStringLiteral("use %1.").arg(context.exportProfiles.join(", ")));
    }

    if (targetDuration >= 0 && std::abs(plan.duration - targetDuration) > qRound(fps / 2.0))
        plan.warnings << QStringLiteral("the plan lasts %1, not the target_duration of %2.")
                             .arg(secondsText(plan.duration, fps), secondsText(targetDuration, fps));
    if (add && plan.tracks.isEmpty() && plan.markers.isEmpty())
        check.fail("tracks", "the plan adds nothing: give tracks or markers.");
    return errors.isEmpty();
}

bool colorFilters(const QJsonObject &color, QList<Filter> &filters, QString &error)
{
    static const QStringList keys{"brightness", "contrast", "saturation", "temperature", "lut"};
    for (auto it = color.constBegin(); it != color.constEnd(); ++it) {
        if (!keys.contains(it.key())) {
            error = QStringLiteral("%1: unknown; use %2.").arg(it.key(), keys.join(", "));
            return false;
        }
    }
    auto number = [&](const char *key, double minimum, double maximum, double &value) {
        const auto json = color.value(QLatin1String(key));
        if (!json.isDouble() || json.toDouble() < minimum || json.toDouble() > maximum) {
            error = QStringLiteral("%1: must be a number from %2 to %3.")
                        .arg(QLatin1String(key))
                        .arg(minimum)
                        .arg(maximum);
            return false;
        }
        value = json.toDouble();
        return true;
    };
    // The values as each filter's panel sets them (src/qml/filters/*/ui*.qml).
    double value = 0.0;
    if (color.contains("brightness")) {
        if (!number("brightness", -100, 100, value))
            return false;
        filters.append({"brightness", {{"level", 1.0 + value / 100.0}}});
    }
    if (color.contains("contrast")) {
        if (!number("contrast", -100, 100, value))
            return false;
        // 0.5 is unchanged; gamma (1 - v) * 2 and gain v * 2.
        const double level = 0.5 + value / 200.0;
        QJsonObject parameters;
        for (const char *channel : {"r", "g", "b"}) {
            parameters[QStringLiteral("gamma_%1").arg(QLatin1String(channel))] = (1.0 - level)
                                                                                 * 2.0;
            parameters[QStringLiteral("gain_%1").arg(QLatin1String(channel))] = level * 2.0;
        }
        filters.append({"contrast", parameters});
    }
    if (color.contains("saturation")) {
        if (!number("saturation", -100, 200, value))
            return false;
        // The percentage divided by 800.
        filters.append({"frei0r.saturat0r", {{"0", (100.0 + value) / 800.0}}});
    }
    if (color.contains("temperature")) {
        if (!number("temperature", 1000, 15000, value))
            return false;
        // A gray neutral color and the Kelvin divided by 15000.
        filters.append({"frei0r.colgate", {{"0", "#7f7f7f"}, {"1", value / 15000.0}}});
    }
    if (color.contains("lut")) {
        const auto path = color.value("lut").toString().trimmed();
        if (path.isEmpty() || !QFileInfo(path).isFile()) {
            error = QStringLiteral("lut: the file %1 does not exist (a .cube or .3dl file).")
                        .arg(path);
            return false;
        }
        filters.append(
            {"avfilter.lut3d",
             {{"av.file", QFileInfo(path).absoluteFilePath()}, {"av.interp", "tetrahedral"}}});
    }
    return true;
}

QJsonObject summary(const Plan &plan, double fps)
{
    QJsonArray tracks;
    int steps = 0;
    for (const auto &track : plan.tracks) {
        QJsonArray items;
        for (const auto &item : track.items) {
            QJsonObject json{{"start", seconds(item.start, fps)},
                             {"end", seconds(item.start + item.length, fps)}};
            if (item.isText) {
                json["text"] = item.text;
            } else {
                json["file"] = QFileInfo(item.path).fileName();
                json["in"] = seconds(item.in, fps);
                json["out"] = seconds(item.out + 1, fps);
                if (item.crossfade)
                    json["crossfade"] = seconds(item.crossfade, fps);
                if (!qFuzzyCompare(item.speed, 1.0))
                    json["speed"] = item.speed;
                steps += (item.crossfade ? 1 : 0) + (item.fadeIn ? 1 : 0) + (item.fadeOut ? 1 : 0)
                         + (item.hasVolume ? 1 : 0) + (item.hasLoudness ? 1 : 0)
                         + item.filters.size();
            }
            ++steps;
            items.append(json);
        }
        QJsonObject json{{"code", track.code}, {"type", track.type}, {"items", items}};
        json["action"] = track.existing ? QStringLiteral("add to the existing track")
                                        : QStringLiteral("new track");
        if (!track.name.isEmpty())
            json["name"] = track.name;
        tracks.append(json);
    }
    QJsonObject result{{"mode", plan.mode},
                       {"duration", seconds(plan.duration, fps)},
                       {"tracks", tracks},
                       {"markers", plan.markers.size()},
                       {"steps", steps + int(plan.markers.size())}};
    if (plan.hasExport)
        result["export"] = QJsonObject{{"profile", plan.exportProfile}, {"path", plan.exportPath}};
    if (!plan.warnings.isEmpty())
        result["warnings"] = QJsonArray::fromStringList(plan.warnings);
    return result;
}

QJsonObject schema()
{
    static const char *json = R"json({
  "type": "object",
  "description": "EditPlan v1: a whole edit. Times are seconds (or a timecode). Clips of a track go one after another unless they have start; texts always have start.",
  "properties": {
    "version": {"const": 1},
    "mode": {"type": "string", "enum": ["replace", "add"],
      "description": "replace: the plan becomes the whole edit (tracks V1, V2... and A1, A2... in plan order). add: adds to the timeline (a track with \"track\": \"V1\" continues that track; without it a new track is created). Required when the timeline has clips."},
    "project": {"type": "object", "description": "Optional; target_duration only gives a warning when the plan differs.",
      "properties": {"width": {"type": "integer"}, "height": {"type": "integer"},
        "fps": {"type": "number"}, "target_duration": {"type": "number"}}},
    "media": {"type": "object", "description": "Short keys for the files: {\"c1\": {\"path\": \"C:/Videos/beach.mp4\"}}.",
      "additionalProperties": {"type": ["object", "string"]}},
    "tracks": {"type": "array", "items": {"type": "object",
      "properties": {
        "type": {"type": "string", "enum": ["video", "audio", "text"]},
        "track": {"type": "string", "description": "Mode add only: an existing track (V1, A1...)."},
        "name": {"type": "string"}, "muted": {"type": "boolean"}, "hidden": {"type": "boolean"},
        "items": {"type": "array", "items": {"type": "object",
          "description": "A clip (media) or, on video and text tracks, a text (text).",
          "properties": {
            "media": {"type": "string", "description": "A key of media, an id such as m1 or an absolute path."},
            "in": {"type": ["number", "string"], "description": "Start in the file (default 0)."},
            "out": {"type": ["number", "string"], "description": "End in the file (default: its end)."},
            "duration": {"type": ["number", "string"], "description": "Instead of out (clips) or end (texts)."},
            "start": {"type": ["number", "string"], "description": "Timeline time; clips default to right after the previous item."},
            "transition_in": {"type": "object", "properties": {
              "type": {"type": "string", "enum": ["crossfade", "cut"]},
              "duration": {"type": ["number", "string"], "description": "Default 0.5 s."}}},
            "fade_in": {"type": ["number", "string"]}, "fade_out": {"type": ["number", "string"]},
            "volume_db": {"type": "number", "minimum": -70, "maximum": 24},
            "loudness_lufs": {"type": "number", "minimum": -40, "maximum": -5},
            "grade": {"type": "object", "description": "Color of the clip, as adjust_color: brightness, contrast (-100 to 100, 0 unchanged), saturation (-100 black and white to 200), temperature (Kelvin of the light of the shot: 6500 neutral, less is warmer, more is cooler) and lut (a .cube file).",
              "properties": {"brightness": {"type": "number"}, "contrast": {"type": "number"},
                "saturation": {"type": "number"}, "temperature": {"type": "number"}, "lut": {"type": "string"}}},
            "speed": {"type": "number", "minimum": 0.1, "maximum": 20,
              "description": "2 plays twice as fast, 0.5 is slow motion; in and out stay times of the file, so the clip lasts (out - in) / speed."},
            "keep_pitch": {"type": "boolean", "description": "With speed: voices keep their pitch (default true)."},
            "filters": {"type": "array", "items": {"type": "object",
              "properties": {"id": {"type": "string"}, "params": {"type": "object"}}, "required": ["id"]}},
            "text": {"type": "string"},
            "end": {"type": ["number", "string"]},
            "position": {"type": "string", "enum": ["top", "center", "bottom"]},
            "color": {"type": "string"}, "background": {"type": "boolean"},
            "style": {"type": "string", "enum": ["classic", "bold", "boxed", "minimal"]}}}}},
      "required": ["type", "items"]}},
    "markers": {"type": "array", "items": {"type": "object",
      "properties": {"time": {"type": ["number", "string"]}, "end": {"type": ["number", "string"]},
        "text": {"type": "string"}, "color": {"type": "string"}}, "required": ["time"]}},
    "export": {"type": "object", "properties": {
      "profile": {"type": "string", "enum": ["youtube_1080p", "youtube_4k", "draft"]},
      "path": {"type": "string"}, "overwrite": {"type": "boolean"}}, "required": ["profile"]}
  },
  "required": ["version", "tracks"]
})json";
    return QJsonDocument::fromJson(json).object();
}

namespace {

/// The schema without the checks that parse() makes, so that the server does not refuse a
/// plan for its first problem: parse() lists every problem with a hint. The allowed values
/// stay in the descriptions.
QJsonValue relaxed(const QJsonValue &value)
{
    if (value.isArray()) {
        QJsonArray array;
        for (const auto &item : value.toArray())
            array.append(relaxed(item));
        return array;
    }
    if (!value.isObject())
        return value;
    auto object = value.toObject();
    if (object.contains("enum") || object.contains("const")) {
        QStringList values;
        for (const auto &item : object.contains("enum") ? object.value("enum").toArray()
                                                        : QJsonArray{object.value("const")})
            values << item.toVariant().toString();
        auto description = object.value("description").toString();
        if (!description.isEmpty())
            description += QLatin1Char(' ');
        object["description"]
            = description + QStringLiteral("One of: %1.").arg(values.join(QStringLiteral(", ")));
    }
    for (const char *key : {"enum", "const", "required", "minimum", "maximum"})
        object.remove(QLatin1String(key));
    for (auto it = object.begin(); it != object.end(); ++it)
        it.value() = relaxed(it.value());
    return object;
}

} // namespace

QJsonObject inputSchema()
{
    auto plan = relaxed(schema()).toObject();
    if (!plan.contains("type"))
        plan["type"] = QStringLiteral("object");
    return plan;
}

} // namespace EditPlan
