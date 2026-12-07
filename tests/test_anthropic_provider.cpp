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

#include "coproducer/anthropicprovider.h"

#include <QJsonDocument>
#include <QtTest>

// The Claude provider of the chat panel without the network: the request it builds and
// how it reads a recorded stream.
class TestAnthropicProvider : public QObject
{
    Q_OBJECT

private:
    static QByteArray event(const char *type, const QJsonObject &data)
    {
        return QByteArray("event: ") + type
               + "\ndata: " + QJsonDocument(data).toJson(QJsonDocument::Compact) + "\n\n";
    }

    // A turn that thinks, says one sentence and asks for a tool, with the input of the tool
    // in two fragments, as the API streams it.
    static QByteArray toolTurn(const QString &secondFragment)
    {
        QByteArray stream;
        stream
            += event("message_start",
                     QJsonObject{{"type", "message_start"},
                                 {"message",
                                  QJsonObject{{"id", "msg_1"},
                                              {"usage",
                                               QJsonObject{{"input_tokens", 20},
                                                           {"cache_read_input_tokens", 3000},
                                                           {"cache_creation_input_tokens", 0}}}}}});
        stream += event("content_block_start",
                        QJsonObject{{"type", "content_block_start"},
                                    {"index", 0},
                                    {"content_block",
                                     QJsonObject{{"type", "thinking"},
                                                 {"thinking", ""},
                                                 {"signature", ""}}}});
        stream += event("content_block_delta",
                        QJsonObject{{"type", "content_block_delta"},
                                    {"index", 0},
                                    {"delta",
                                     QJsonObject{{"type", "thinking_delta"},
                                                 {"thinking", "Cut at 3 s."}}}});
        stream += event("content_block_delta",
                        QJsonObject{{"type", "content_block_delta"},
                                    {"index", 0},
                                    {"delta",
                                     QJsonObject{{"type", "signature_delta"},
                                                 {"signature", "sig=="}}}});
        stream += event("content_block_stop",
                        QJsonObject{{"type", "content_block_stop"}, {"index", 0}});
        stream += event("content_block_start",
                        QJsonObject{{"type", "content_block_start"},
                                    {"index", 1},
                                    {"content_block", QJsonObject{{"type", "text"}, {"text", ""}}}});
        stream += event("content_block_delta",
                        QJsonObject{{"type", "content_block_delta"},
                                    {"index", 1},
                                    {"delta",
                                     QJsonObject{{"type", "text_delta"}, {"text", "Voy a "}}}});
        stream += event("content_block_delta",
                        QJsonObject{{"type", "content_block_delta"},
                                    {"index", 1},
                                    {"delta",
                                     QJsonObject{{"type", "text_delta"}, {"text", "cortar."}}}});
        stream += event("content_block_stop",
                        QJsonObject{{"type", "content_block_stop"}, {"index", 1}});
        stream += event("content_block_start",
                        QJsonObject{{"type", "content_block_start"},
                                    {"index", 2},
                                    {"content_block",
                                     QJsonObject{{"type", "tool_use"},
                                                 {"id", "toolu_1"},
                                                 {"name", "split_clip"},
                                                 {"input", QJsonObject()}}}});
        stream += event("content_block_delta",
                        QJsonObject{{"type", "content_block_delta"},
                                    {"index", 2},
                                    {"delta",
                                     QJsonObject{{"type", "input_json_delta"},
                                                 {"partial_json", "{\"track\": \"V1\", "}}}});
        stream += event("content_block_delta",
                        QJsonObject{{"type", "content_block_delta"},
                                    {"index", 2},
                                    {"delta",
                                     QJsonObject{{"type", "input_json_delta"},
                                                 {"partial_json", secondFragment}}}});
        stream += event("content_block_stop",
                        QJsonObject{{"type", "content_block_stop"}, {"index", 2}});
        stream += event("message_delta",
                        QJsonObject{{"type", "message_delta"},
                                    {"delta", QJsonObject{{"stop_reason", "tool_use"}}},
                                    {"usage", QJsonObject{{"output_tokens", 42}}}});
        stream += event("message_stop", QJsonObject{{"type", "message_stop"}});
        return stream;
    }

private slots:
    void readsAToolTurnInPieces()
    {
        const auto stream = toolTurn("\"clip\": 0, \"position\": 3}");
        Coproducer::ClaudeStream reader;
        QString visible;
        // Bytes arrive in arbitrary pieces.
        for (int i = 0; i < stream.size(); i += 37)
            visible += reader.feed(stream.mid(i, 37));
        QVERIFY(reader.finished());
        QCOMPARE(visible, QStringLiteral("Voy a cortar."));
        QCOMPARE(reader.text(), QStringLiteral("Voy a cortar."));
        QCOMPARE(reader.stopReason(), QStringLiteral("tool_use"));
        QCOMPARE(reader.usage().promptTokens, 3020);
        QCOMPARE(reader.usage().completionTokens, 42);
        QCOMPARE(reader.cacheReadTokens(), 3000);
        const auto calls = reader.toolCalls();
        QCOMPARE(calls.size(), 1);
        QCOMPARE(calls.at(0).id, QStringLiteral("toolu_1"));
        QCOMPARE(calls.at(0).name, QStringLiteral("split_clip"));
        const auto arguments = QJsonDocument::fromJson(calls.at(0).arguments.toUtf8()).object();
        QCOMPARE(arguments.value("track").toString(), QStringLiteral("V1"));
        QCOMPARE(arguments.value("position").toInt(), 3);
        // The thinking block goes back unchanged, with its signature.
        const auto content = reader.content();
        QCOMPARE(content.size(), 3);
        QCOMPARE(content.at(0).toObject().value("type").toString(), QStringLiteral("thinking"));
        QCOMPARE(content.at(0).toObject().value("signature").toString(), QStringLiteral("sig=="));
        QCOMPARE(content.at(2).toObject().value("input").toObject().value("clip").toInt(), 0);
    }

    void invalidToolInputIsNotRun()
    {
        Coproducer::ClaudeStream reader;
        reader.feed(toolTurn("\"clip\": 0, \"position\": "));
        const auto calls = reader.toolCalls();
        QCOMPARE(calls.size(), 1);
        const auto arguments = QJsonDocument::fromJson(calls.at(0).arguments.toUtf8()).object();
        QVERIFY(arguments.contains("INVALID_JSON"));
        QVERIFY(arguments.value("INVALID_JSON").toString().startsWith("{\"track\""));
    }

    void errorEvent()
    {
        Coproducer::ClaudeStream reader;
        reader.feed(event("error",
                          QJsonObject{{"type", "error"},
                                      {"error",
                                       QJsonObject{{"type", "overloaded_error"},
                                                   {"message", "Overloaded"}}}}));
        QVERIFY(reader.finished());
        QCOMPARE(reader.errorMessage(), QStringLiteral("Overloaded"));
    }

    void buildsTheRequest()
    {
        Coproducer::AnthropicProvider provider(QStringLiteral("key"), QString());
        provider.setTools({{"split_clip",
                            "Splits a clip.",
                            QJsonObject{{"type", "object"}, {"properties", QJsonObject()}}}});
        Coproducer::ChatMessage assistant;
        assistant.role = Coproducer::ChatMessage::Assistant;
        assistant.content = QStringLiteral("Voy a cortar.");
        assistant.toolCalls = {{"toolu_1", "split_clip", "{\"track\": \"V1\"}"},
                               {"toolu_2", "get_frame", "{}"}};
        Coproducer::ChatMessage first;
        first.role = Coproducer::ChatMessage::Tool;
        first.toolCallId = QStringLiteral("toolu_1");
        first.content = QStringLiteral("{\"clips\": 2}");
        Coproducer::ChatMessage second;
        second.role = Coproducer::ChatMessage::Tool;
        second.toolCallId = QStringLiteral("toolu_2");
        second.content = QStringLiteral("frame");
        second.images = QJsonArray{
            QJsonObject{{"type", "image"}, {"data", "AAAA"}, {"mimeType", "image/jpeg"}}};
        second.isError = true;
        const auto body = provider.requestBody(
            {{Coproducer::ChatMessage::System, QStringLiteral("You edit videos.")},
             {Coproducer::ChatMessage::User, QStringLiteral("Corta el clip")},
             assistant,
             first,
             second});
        QCOMPARE(body.value("model").toString(), QStringLiteral("claude-opus-5-5"));
        QVERIFY(body.value("stream").toBool());
        QVERIFY(!body.contains("temperature")); // refused by API version 2026-10-21
        QVERIFY(!body.contains("thinking"));    // always on for this model
        // Caching: a breakpoint after the tools and instructions, and the automatic one.
        const auto system = body.value("system").toArray().at(0).toObject();
        QCOMPARE(system.value("text").toString(), QStringLiteral("You edit videos."));
        QCOMPARE(system.value("cache_control").toObject().value("type").toString(),
                 QStringLiteral("ephemeral"));
        QVERIFY(body.contains("cache_control"));
        const auto tool = body.value("tools").toArray().at(0).toObject();
        QCOMPARE(tool.value("input_schema").toObject().value("type").toString(),
                 QStringLiteral("object"));
        QVERIFY(tool.value("eager_input_streaming").toBool());
        QCOMPARE(body.value("tool_choice").toObject().value("type").toString(),
                 QStringLiteral("auto"));
        const auto messages = body.value("messages").toArray();
        QCOMPARE(messages.size(), 3); // user, assistant, one user with both results
        const auto calls = messages.at(1).toObject().value("content").toArray();
        QCOMPARE(calls.size(), 3);
        QCOMPARE(calls.at(1).toObject().value("type").toString(), QStringLiteral("tool_use"));
        QCOMPARE(calls.at(1).toObject().value("input").toObject().value("track").toString(),
                 QStringLiteral("V1"));
        const auto results = messages.at(2).toObject().value("content").toArray();
        QCOMPARE(results.size(), 2);
        const auto image = results.at(1).toObject();
        QVERIFY(image.value("is_error").toBool());
        const auto imageBlock = image.value("content").toArray().at(1).toObject();
        QCOMPARE(imageBlock.value("source").toObject().value("media_type").toString(),
                 QStringLiteral("image/jpeg"));

        // At the round limit the model must answer.
        provider.setTools({{"split_clip", "Splits a clip.", QJsonObject{{"type", "object"}}}},
                          false);
        QCOMPARE(provider.requestBody({{Coproducer::ChatMessage::User, QStringLiteral("x")}})
                     .value("tool_choice")
                     .toObject()
                     .value("type")
                     .toString(),
                 QStringLiteral("none"));
    }
};

QTEST_GUILESS_MAIN(TestAnthropicProvider)
#include "test_anthropic_provider.moc"
