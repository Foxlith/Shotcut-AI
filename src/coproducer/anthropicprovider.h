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

#ifndef ANTHROPICPROVIDER_H
#define ANTHROPICPROVIDER_H

#include "chatprovider.h"

#include <QHash>
#include <QJsonArray>
#include <QNetworkAccessManager>

class QNetworkReply;

namespace Coproducer {

/// Reads the Server-Sent Events of a streamed request to the Claude Messages API and
/// rebuilds the message: text, thinking blocks (kept to send back in a tool loop) and
/// tool calls. It needs no network, so it is unit tested with recorded streams.
class ClaudeStream
{
public:
    void reset();
    /// Feeds bytes as they arrive; returns the new visible text, if any.
    QString feed(const QByteArray &bytes);

    bool finished() const { return m_finished; }
    QString stopReason() const { return m_stopReason; }
    /// An error event of the stream, or an empty string.
    QString errorMessage() const { return m_errorMessage; }
    /// The text of the message (its text blocks).
    QString text() const;
    /// The content blocks of the message, as the API wants them sent back.
    QJsonArray content() const;
    /// The tool calls; an input that is not valid JSON becomes {"INVALID_JSON": "..."} so
    /// that the tool refuses it and Claude can try again.
    QList<ToolCall> toolCalls() const;
    Usage usage() const { return m_usage; }
    int cacheReadTokens() const { return m_cacheRead; }

private:
    void handleEvent(const QJsonObject &event, QString &visible);

    QByteArray m_buffer;
    QList<QJsonObject> m_blocks;
    QHash<int, QString> m_partialJson;
    QHash<int, QString> m_invalidJson;
    QString m_stopReason;
    QString m_errorMessage;
    Usage m_usage;
    int m_cacheRead = 0;
    bool m_finished = false;
};

/// The Claude provider of the chat panel: the Messages API over HTTPS with streaming,
/// tool use (the tools of the panel run in Shotcut AI) and prompt caching.
class AnthropicProvider : public ChatProvider
{
    Q_OBJECT

public:
    static QString defaultModel() { return QStringLiteral("claude-opus-5-5"); }
    static QByteArray apiVersion() { return QByteArrayLiteral("2026-10-21"); }

    explicit AnthropicProvider(const QString &apiKey,
                               const QString &model,
                               QObject *parent = nullptr);

    QString name() const override { return QStringLiteral("Claude"); }
    void sendMessage(const QList<ChatMessage> &history) override;
    void cancel() override;

    /// The body of a request for \a history with the tools set by setTools(). Public for
    /// the unit test.
    QJsonObject requestBody(const QList<ChatMessage> &history) const;

private slots:
    void onReadyRead();
    void onFinished(QNetworkReply *reply);

private:
    QString errorText(int status, const QByteArray &body, const QString &fallback) const;

    QNetworkAccessManager m_network;
    QString m_apiKey;
    QString m_model;
    QNetworkReply *m_reply = nullptr;
    bool m_canceled = false;
    QByteArray m_errorBody;
    ClaudeStream m_stream;
    /// The content blocks of the assistant turns that asked for tools, by the id of their
    /// first call: thinking blocks must go back unchanged while the tool loop runs.
    QHash<QString, QJsonArray> m_assistantContent;
};

} // namespace Coproducer

#endif // ANTHROPICPROVIDER_H
