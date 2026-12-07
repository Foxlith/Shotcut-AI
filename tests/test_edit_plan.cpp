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

#include "ai/editplan.h"

#include <QJsonArray>
#include <QtTest>

// The checks of an EditPlan v1 without the application: files are made up, 25 fps.
class TestEditPlan : public QObject
{
    Q_OBJECT

private:
    EditPlan::Context context(bool hasClips = false) const
    {
        EditPlan::Context context;
        context.fps = 25.0;
        context.width = 1920;
        context.height = 1080;
        context.timelineHasClips = hasClips;
        context.resolveMedia = [](const QString &reference) {
            if (reference == QLatin1String("m1"))
                return QStringLiteral("/media/a.mp4");
            return reference.startsWith(QLatin1Char('/')) ? reference : QString();
        };
        context.probe = [](const QString &path, EditPlan::MediaInfo &info, QString &error) {
            if (path == QLatin1String("/media/a.mp4")) {
                info.length = 150; // 6 s
                return true;
            }
            if (path == QLatin1String("/media/b.mp4")) {
                info.length = 200; // 8 s
                return true;
            }
            if (path == QLatin1String("/media/photo.jpg")) {
                info.length = 100;
                info.still = true;
                return true;
            }
            error = QStringLiteral("File not found: %1").arg(path);
            return false;
        };
        context.hasFilter = [](const QString &id) {
            return id == QLatin1String("brightness") || id == QLatin1String("audioGain");
        };
        context.exportProfiles = QStringList{"youtube_1080p", "youtube_4k", "draft"};
        return context;
    }

    static QJsonObject plan(const QJsonArray &tracks, const QJsonObject &more = {})
    {
        QJsonObject json{{"version", 1},
                         {"media",
                          QJsonObject{{"a", QJsonObject{{"path", "/media/a.mp4"}}},
                                      {"b", "/media/b.mp4"}}},
                         {"tracks", tracks}};
        for (auto it = more.begin(); it != more.end(); ++it)
            json.insert(it.key(), it.value());
        return json;
    }

    static bool mentions(const QStringList &errors, const QString &where, const QString &text)
    {
        for (const auto &error : errors) {
            if (error.startsWith(where) && error.contains(text))
                return true;
        }
        qWarning() << errors;
        return false;
    }

private slots:
    void parsesTimes()
    {
        int frames = -1;
        QString error;
        QVERIFY(EditPlan::parseTime(QJsonValue(2.5), 25.0, frames, error));
        QCOMPARE(frames, 63); // 62.5 rounds up
        QVERIFY(EditPlan::parseTime(QJsonValue("01:02.5"), 25.0, frames, error));
        QCOMPARE(frames, 1563);
        QVERIFY(EditPlan::parseTime(QJsonValue("48f"), 25.0, frames, error));
        QCOMPARE(frames, 48);
        QVERIFY(!EditPlan::parseTime(QJsonValue(-1), 25.0, frames, error));
        QVERIFY(!EditPlan::parseTime(QJsonValue("soon"), 25.0, frames, error));
    }

    void laysOutClipsInSequence()
    {
        const auto json = plan(QJsonArray{
            QJsonObject{{"type", "video"},
                        {"items",
                         QJsonArray{QJsonObject{{"media", "a"}, {"in", 1}, {"out", 4}},
                                    QJsonObject{{"media", "b"},
                                                {"out", 3},
                                                {"transition_in",
                                                 QJsonObject{{"type", "crossfade"},
                                                             {"duration", 0.4}}}},
                                    QJsonObject{{"media", "m1"}, {"start", 10}, {"duration", 2}}}}},
            QJsonObject{{"type", "audio"},
                        {"items",
                         QJsonArray{QJsonObject{{"media", "/media/b.mp4"}, {"volume_db", -6}}}}}});
        EditPlan::Plan result;
        QStringList errors;
        QVERIFY2(EditPlan::parse(json, context(), result, errors), qPrintable(errors.join('\n')));
        QCOMPARE(result.mode, QStringLiteral("replace"));
        QCOMPARE(result.tracks.size(), 2);
        const auto &video = result.tracks.at(0);
        QCOMPARE(video.code, QStringLiteral("V1"));
        QCOMPARE(video.items.size(), 3);
        QCOMPARE(video.items.at(0).start, 0);
        QCOMPARE(video.items.at(0).in, 25);
        QCOMPARE(video.items.at(0).out, 99);
        QCOMPARE(video.items.at(0).length, 75);
        // The crossfade starts the clip 10 frames before the end of the previous one.
        QCOMPARE(video.items.at(1).crossfade, 10);
        QCOMPARE(video.items.at(1).start, 65);
        QCOMPARE(video.items.at(1).length, 75);
        QCOMPARE(video.items.at(2).start, 250);
        QCOMPARE(video.items.at(2).path, QStringLiteral("/media/a.mp4"));
        QCOMPARE(video.items.at(2).length, 50);
        QCOMPARE(result.tracks.at(1).code, QStringLiteral("A1"));
        QCOMPARE(result.tracks.at(1).items.at(0).length, 200);
        QVERIFY(result.tracks.at(1).items.at(0).hasVolume);
        QCOMPARE(result.duration, 300);
        const auto summary = EditPlan::summary(result, 25.0);
        QCOMPARE(summary.value("duration").toDouble(), 12.0);
        QCOMPARE(summary.value("tracks").toArray().size(), 2);
    }

    void textsAndMarkers()
    {
        const auto json
            = plan(QJsonArray{QJsonObject{{"type", "video"},
                                          {"items", QJsonArray{QJsonObject{{"media", "a"}}}}},
                              QJsonObject{{"type", "text"},
                                          {"items",
                                           QJsonArray{QJsonObject{{"text", "Hola"},
                                                                  {"start", 0.5},
                                                                  {"end", 2.5},
                                                                  {"position", "top"}},
                                                      QJsonObject{{"text", "Fin"}, {"start", 4}}}}}},
                   QJsonObject{{"markers", QJsonArray{QJsonObject{{"time", 3}, {"text", "beat"}}}},
                               {"export", QJsonObject{{"profile", "draft"}}}});
        EditPlan::Plan result;
        QStringList errors;
        QVERIFY2(EditPlan::parse(json, context(), result, errors), qPrintable(errors.join('\n')));
        const auto &texts = result.tracks.at(1);
        QCOMPARE(texts.code, QStringLiteral("V2"));
        QVERIFY(texts.items.at(0).isText);
        QCOMPARE(texts.items.at(0).start, 13);
        QCOMPARE(texts.items.at(0).length, 50);
        QCOMPARE(texts.items.at(1).length, 75);     // 3 s by default
        QVERIFY(texts.items.at(1).color.isEmpty()); // the style's
        QCOMPARE(texts.items.at(1).style, QStringLiteral("classic"));
        QCOMPARE(result.markers.size(), 1);
        QCOMPARE(result.markers.at(0).start, 75);
        QVERIFY(result.hasExport);
    }

    void stillImagesTakeAnyLength()
    {
        const auto json = plan(
            QJsonArray{QJsonObject{{"type", "video"},
                                   {"items",
                                    QJsonArray{QJsonObject{{"media", "/media/photo.jpg"},
                                                           {"duration", 20}}}}}});
        EditPlan::Plan result;
        QStringList errors;
        QVERIFY2(EditPlan::parse(json, context(), result, errors), qPrintable(errors.join('\n')));
        QCOMPARE(result.tracks.at(0).items.at(0).length, 500);
    }

    void reportsEveryProblemWithItsPlace()
    {
        const auto json
            = plan(QJsonArray{QJsonObject{{"type", "video"},
                                          {"items",
                                           QJsonArray{QJsonObject{{"media", "a"}, {"out", 9}},
                                                      QJsonObject{{"media", "/media/nope.mp4"}},
                                                      QJsonObject{{"media", "a"}, {"fadein", 1}},
                                                      QJsonObject{{"media", "b"}, {"start", 1}},
                                                      QJsonObject{{"text", "Hola"}}}}},
                              QJsonObject{{"type", "audio"},
                                          {"items", QJsonArray{QJsonObject{{"text", "no"}}}}},
                              QJsonObject{{"type", "subtitles"}, {"items", QJsonArray{}}}},
                   QJsonObject{{"subtitles", QJsonObject{}},
                               {"export", QJsonObject{{"profile", "reel"}}}});
        EditPlan::Plan result;
        QStringList errors;
        QVERIFY(!EditPlan::parse(json, context(), result, errors));
        QVERIFY(mentions(errors, "tracks[0].items[0].out", "use out 6 or less"));
        QVERIFY(mentions(errors, "tracks[0].items[1].media", "File not found"));
        QVERIFY(mentions(errors, "tracks[0].items[2].fadein", "unknown key"));
        QVERIFY(mentions(errors, "tracks[0].items[3].start", "overlaps"));
        QVERIFY(mentions(errors, "tracks[0].items[4].start", "a text needs start"));
        QVERIFY(mentions(errors, "tracks[1].items[0]", "not on audio"));
        QVERIFY(mentions(errors, "tracks[2].type", "video, audio or text"));
        QVERIFY(mentions(errors, "subtitles", "not in EditPlan v1"));
        QVERIFY(mentions(errors, "export.profile", "youtube_1080p"));
    }

    void crossfadeRules()
    {
        auto crossfade = [](double duration) {
            return QJsonObject{{"type", "crossfade"}, {"duration", duration}};
        };
        EditPlan::Plan result;
        QStringList errors;
        // First item: nothing to blend with.
        QVERIFY(!EditPlan::parse(plan(QJsonArray{
                                     QJsonObject{{"type", "video"},
                                                 {"items",
                                                  QJsonArray{QJsonObject{{"media", "a"},
                                                                         {"transition_in",
                                                                          crossfade(0.5)}}}}}}),
                                 context(),
                                 result,
                                 errors));
        QVERIFY(mentions(errors, "tracks[0].items[0].transition_in", "a clip just before"));
        // Longer than the clips.
        QVERIFY(!EditPlan::parse(plan(QJsonArray{
                                     QJsonObject{{"type", "video"},
                                                 {"items",
                                                  QJsonArray{QJsonObject{{"media", "a"}, {"out", 1}},
                                                             QJsonObject{{"media", "b"},
                                                                         {"transition_in",
                                                                          crossfade(2)}}}}}}),
                                 context(),
                                 result,
                                 errors));
        QVERIFY(mentions(errors, "tracks[0].items[1].transition_in.duration", "shorter than both"));
        // A fade out before a crossfade.
        QVERIFY(!EditPlan::parse(plan(QJsonArray{QJsonObject{
                                     {"type", "video"},
                                     {"items",
                                      QJsonArray{QJsonObject{{"media", "a"}, {"fade_out", 1}},
                                                 QJsonObject{{"media", "b"},
                                                             {"transition_in", crossfade(0.5)}}}}}}),
                                 context(),
                                 result,
                                 errors));
        QVERIFY(mentions(errors, "tracks[0].items[0].fade_out", "remove the fade out"));
    }

    void modeIsNeededWhenTheTimelineHasClips()
    {
        const auto json = plan(QJsonArray{
            QJsonObject{{"type", "video"}, {"items", QJsonArray{QJsonObject{{"media", "a"}}}}}});
        EditPlan::Plan result;
        QStringList errors;
        QVERIFY(!EditPlan::parse(json, context(true), result, errors));
        QVERIFY(mentions(errors, "mode", "replace"));
    }

    void addModeContinuesTracks()
    {
        auto addContext = context(true);
        addContext.trackCodes = QStringList{"V2", "V1", "A1"};
        addContext.trackEnds = QList<int>{0, 150, 100};
        addContext.trackLastClips = QList<int>{0, 150, 100};
        const auto json
            = plan(QJsonArray{QJsonObject{{"type", "video"},
                                          {"track", "V1"},
                                          {"items",
                                           QJsonArray{
                                               QJsonObject{{"media", "b"},
                                                           {"out", 2},
                                                           {"transition_in",
                                                            QJsonObject{{"type", "crossfade"}}}}}}},
                              QJsonObject{{"type", "audio"},
                                          {"items", QJsonArray{QJsonObject{{"media", "a"}}}}},
                              QJsonObject{{"type", "text"},
                                          {"items",
                                           QJsonArray{QJsonObject{{"text", "Fin"}, {"start", 1}}}}}},
                   QJsonObject{{"mode", "add"}});
        EditPlan::Plan result;
        QStringList errors;
        QVERIFY2(EditPlan::parse(json, addContext, result, errors), qPrintable(errors.join('\n')));
        QVERIFY(result.tracks.at(0).existing);
        QCOMPARE(result.tracks.at(0).items.at(0).start, 150 - 13);
        QCOMPARE(result.tracks.at(1).code, QStringLiteral("A2"));
        QVERIFY(!result.tracks.at(1).existing);
        QCOMPARE(result.tracks.at(2).code, QStringLiteral("V3"));

        // An unknown track, and a track code with mode replace.
        auto wrong = json;
        auto tracks = wrong.value("tracks").toArray();
        auto first = tracks.at(0).toObject();
        first["track"] = "A1";
        tracks[0] = first;
        wrong["tracks"] = tracks;
        QVERIFY(!EditPlan::parse(wrong, addContext, result, errors));
        QVERIFY(mentions(errors, "tracks[0].track", "use a video track"));
        wrong["mode"] = "replace";
        QVERIFY(!EditPlan::parse(wrong, addContext, result, errors));
        QVERIFY(mentions(errors, "tracks[0].track", "only with mode add"));
    }

    void warnsAboutTheVideoMode()
    {
        const auto json
            = plan(QJsonArray{QJsonObject{{"type", "video"},
                                          {"items", QJsonArray{QJsonObject{{"media", "a"}}}}}},
                   QJsonObject{
                       {"project",
                        QJsonObject{{"width", 1080}, {"height", 1920}, {"target_duration", 30}}}});
        EditPlan::Plan result;
        QStringList errors;
        QVERIFY2(EditPlan::parse(json, context(), result, errors), qPrintable(errors.join('\n')));
        QCOMPARE(result.warnings.size(), 2);
        QVERIFY(result.warnings.at(0).contains("1080x1920"));
        QVERIFY(result.warnings.at(1).contains("target_duration"));
    }

    void schemaForTheTool()
    {
        const auto strict = EditPlan::schema();
        QCOMPARE(strict.value("required").toArray().size(), 2);
        const auto relaxed = EditPlan::inputSchema();
        QVERIFY(!relaxed.contains("required"));
        const auto mode = relaxed.value("properties").toObject().value("mode").toObject();
        QVERIFY(!mode.contains("enum"));
        QVERIFY(mode.value("description").toString().contains("One of: replace, add."));
    }
};

QTEST_GUILESS_MAIN(TestEditPlan)
#include "test_edit_plan.moc"
