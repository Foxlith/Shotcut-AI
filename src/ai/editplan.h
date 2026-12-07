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

#ifndef EDITPLAN_H
#define EDITPLAN_H

#include <functional>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

/*!
  \namespace EditPlan
  \brief The EditPlan v1 format: a whole edit described in one JSON object.

  The AI writes the plan; parse() checks it and works out where every item goes, in frames,
  without touching the project. Shotcut AI then applies it as one undo step
  (apply_edit_plan) or describes the project as a plan (export_edit_plan). This file only
  needs Qt Core, so the checks are tested without the application.

  The errors name the place in the plan ("tracks[0].items[2].out") and say how to fix it,
  so that the AI can correct the plan and try again.
*/
namespace EditPlan {

constexpr int kVersion = 1;
/// The speeds a clip can take (the Speed field of Shotcut goes from 0.0025 to 50).
constexpr double kMinSpeed = 0.1;
constexpr double kMaxSpeed = 20.0;

/// A file used by the plan, as the application sees it.
struct MediaInfo
{
    /// Length in frames of the project.
    int length = 0;
    /// A still image: any length can be used.
    bool still = false;
};

/// What parse() needs to know about the application.
struct Context
{
    double fps = 25.0;
    /// The video mode of the project.
    int width = 0;
    int height = 0;
    /// The timeline has clips (then the plan must say its mode).
    bool timelineHasClips = false;
    /// The tracks of the timeline, with their codes (V1, A1...) and where each ends (frames).
    QStringList trackCodes;
    QList<int> trackEnds;
    /// The length of the last clip of each track when it is a media clip that ends the
    /// track (a crossfade of mode add can start over it), else 0.
    QList<int> trackLastClips;
    /// The file of a media reference that is not in the plan's "media" table (an id such as
    /// m1 known to the application, or a path), or an empty string.
    std::function<QString(const QString &reference)> resolveMedia;
    /// Opens a file: false with an error when it cannot be used.
    std::function<bool(const QString &path, MediaInfo &info, QString &error)> probe;
    /// Whether Shotcut has a filter with this id (list_filters).
    std::function<bool(const QString &id)> hasFilter;
    QStringList exportProfiles;
    /// The styles of texts (classic, bold...); empty takes any.
    QStringList textStyles;
};

struct Filter
{
    QString id;
    QJsonObject params;
};

struct Item
{
    /// Where it is in the plan, for messages ("tracks[0].items[2]").
    QString where;
    bool isText = false;
    /// Timeline frame where the item starts, and its length. A crossfade starts it inside
    /// the previous item.
    int start = 0;
    int length = 0;

    // A clip.
    QString path;
    int in = 0;
    int out = 0; // inclusive, in the file: length is the time on the timeline
    bool still = false;
    /// 2 plays twice as fast (the clip lasts half as long), 0.5 is slow motion.
    double speed = 1.0;
    bool keepPitch = true;
    int crossfade = 0;
    int fadeIn = 0;
    int fadeOut = 0;
    bool hasVolume = false;
    double volumeDb = 0.0;
    bool hasLoudness = false;
    double loudnessLufs = -14.0;
    QList<Filter> filters;

    // A text.
    QString text;
    QString position; // top, center or bottom
    QString color;    // #RRGGBB or #AARRGGBB; empty: the style's
    bool hasBackground = false;
    bool background = false;
    QString style; // classic, bold, boxed or minimal
};

struct Track
{
    QString where;
    /// video, audio or text (a video track with only texts).
    QString type;
    /// The code it gets in the timeline (V1, A2...).
    QString code;
    /// It is a track of the timeline already (mode add); otherwise it is created.
    bool existing = false;
    QString name;
    bool hasMuted = false;
    bool muted = false;
    bool hasHidden = false;
    bool hidden = false;
    QList<Item> items;
};

struct Marker
{
    int start = 0;
    int end = 0;
    QString text;
    QString color;
};

struct Plan
{
    /// replace: the plan becomes the whole edit; add: it adds to the timeline.
    QString mode;
    QList<Track> tracks;
    QList<Marker> markers;
    bool hasExport = false;
    QString exportProfile;
    QString exportPath;
    bool exportOverwrite = false;
    /// Frames of the longest track.
    int duration = 0;
    QStringList warnings;
};

/// The Shotcut filters for a "grade" object (adjust_color and the clips of a plan):
/// brightness, contrast and saturation from -100 to 100 (saturation up to 200), temperature
/// in Kelvin and lut, a .cube file. Returns false with the problem in \a error (the key
/// that is wrong first).
bool colorFilters(const QJsonObject &color, QList<Filter> &filters, QString &error);

/// Reads a time: seconds (number) or a timecode such as "01:02.5" or "120f".
bool parseTime(const QJsonValue &value, double fps, int &frames, QString &error);

/// Checks \a json and works out the plan. Returns false with every problem found (up to a
/// limit) in \a errors.
bool parse(const QJsonObject &json, const Context &context, Plan &plan, QStringList &errors);

/// What applying the plan would do, for dry_run and for the answer of apply_edit_plan.
QJsonObject summary(const Plan &plan, double fps);

/// The JSON Schema of the plan, for the tool's input schema and the documentation.
QJsonObject schema();
/// The schema for the input of apply_edit_plan: the same, with the allowed values only in
/// the descriptions, so that parse() can explain every problem at once.
QJsonObject inputSchema();

} // namespace EditPlan

#endif // EDITPLAN_H
