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

#include "anthropicprovider.h"

#include "Logger.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace {

const char *kMessagesUrl = "https://api.anthropic.com/v1/messages";
// Room for the thinking and the answer of one turn; tool calls are short.
const int kMaxTokens = 16000;
// Streams send pings, so a silent connection this long is broken.
const int kTransferTimeoutMs = 5 * 60 * 1000;

/// The Messages API, or for tests a server on this computer (SHOTCUT_AI_CLAUDE_URL, only
/// http://127.0.0.1 or http://localhost, so that the key cannot be sent elsewhere).
QUrl messagesUrl()
{
    const QUrl custom(qEnvironmentVariable("SHOTCUT_AI_CLAUDE_URL"));
    if (custom.isValid() && custom.scheme() == QLatin1String("http")
        && (custom.host() == QLatin1String("127.0.0.1")
            || custom.host() == QLatin1String("localhost")))
        return custom;
    return QUrl(QString::fromLatin1(kMessagesUrl));
}

QJsonObject textBlock(const QString &text)
{
    return QJsonObject{{"type", "text"}, {"text", text}};
}

/// An MCP image block ({"type": "image", "data", "mimeType"}) as a Messages API one.
QJsonObject imageBlock(const QJsonObject &image)
{
    return QJsonObject{{"type", "image"},
                       {"source",
                        QJsonObject{{"type", "base64"},
                                    {"media_type",
                                     image.value("mimeType").toString(QStringLiteral("image/jpeg"))},
                                    {"data", image.value("data").toString()}}}};
}

/// Adds a message, joining it to the previous one when both are from the same role (the
/// results of several tools go back in one user message).
void appendMessage(QJsonArray &messages, const QString &role, const QJsonArray &content)
{
    if (content.isEmpty())
        return;
    if (!messages.isEmpty()) {
        auto last = messages.last().toObject();
        if (last.value("role").toString() == role) {
            auto joined = last.value("content").toArray();
            for (const auto &block : content)
                joined.append(block);
            last["content"] = joined;
            messages[messages.size() - 1] = last;
            return;
        }
    }
    messages.append(QJsonObject{{"role", role}, {"content", content}});
}

} // namespace

namespace Coproducer {

// --- ClaudeStream ----------------------------------------------------------------------

void ClaudeStream::reset()
{
    *this = ClaudeStream();
}

QString ClaudeStream::feed(const QByteArray &bytes)
{
    QString visible;
    m_buffer += bytes;
    int newline;
    while ((newline = m_buffer.indexOf('\n')) >= 0) {
        const auto line = m_buffer.left(newline).trimmed();
        m_buffer.remove(0, newline + 1);
        // Each event is an "event:" line and a "data:" line with JSON that also says its
        // type, so the data lines are enough.
        if (!line.startsWith("data:"))
            continue;
        const auto event = QJsonDocument::fromJson(line.mid(5).trimmed()).object();
        if (!event.isEmpty())
            handleEvent(event, visible);
    }
    return visible;
}

void ClaudeStream::handleEvent(const QJsonObject &event, QString &visible)
{
    const auto type = event.value("type").toString();
    if (type == QLatin1String("message_start")) {
        const auto usage = event.value("message").toObject().value("usage").toObject();
        m_cacheRead = usage.value("cache_read_input_tokens").toInt();
        m_usage.promptTokens = usage.value("input_tokens").toInt() + m_cacheRead
                               + usage.value("cache_creation_input_tokens").toInt();
    } else if (type == QLatin1String("content_block_start")) {
        const int index = event.value("index").toInt();
        while (m_blocks.size() <= index)
            m_blocks.append(QJsonObject());
        m_blocks[index] = event.value("content_block").toObject();
    } else if (type == QLatin1String("content_block_delta")) {
        const int index = event.value("index").toInt();
        if (index < 0 || index >= m_blocks.size())
            return;
        auto &block = m_blocks[index];
        const auto delta = event.value("delta").toObject();
        const auto kind = delta.value("type").toString();
        if (kind == QLatin1String("text_delta")) {
            const auto text = delta.value("text").toString();
            block["text"] = block.value("text").toString() + text;
            visible += text;
        } else if (kind == QLatin1String("thinking_delta")) {
            block["thinking"] = block.value("thinking").toString()
                                + delta.value("thinking").toString();
        } else if (kind == QLatin1String("signature_delta")) {
            block["signature"] = block.value("signature").toString()
                                 + delta.value("signature").toString();
        } else if (kind == QLatin1String("input_json_delta")) {
            m_partialJson[index] += delta.value("partial_json").toString();
        }
    } else if (type == QLatin1String("content_block_stop")) {
        const int index = event.value("index").toInt();
        if (index < 0 || index >= m_blocks.size())
            return;
        auto &block = m_blocks[index];
        if (block.value("type").toString() != QLatin1String("tool_use"))
            return;
        // The input streams as JSON fragments that the API does not check: parse it
        // strictly.
        const auto json = m_partialJson.value(index).trimmed();
        QJsonObject input;
        if (!json.isEmpty()) {
            QJsonParseError error;
            const auto document = QJsonDocument::fromJson(json.toUtf8(), &error);
            if (error.error == QJsonParseError::NoError && document.isObject())
                input = document.object();
            else
                m_invalidJson.insert(index, json);
        }
        block["input"] = input;
    } else if (type == QLatin1String("message_delta")) {
        const auto stop = event.value("delta").toObject().value("stop_reason").toString();
        if (!stop.isEmpty())
            m_stopReason = stop;
        const auto usage = event.value("usage").toObject();
        if (usage.contains("output_tokens"))
            m_usage.completionTokens = usage.value("output_tokens").toInt();
    } else if (type == QLatin1String("message_stop")) {
        m_finished = true;
    } else if (type == QLatin1String("error")) {
        const auto error = event.value("error").toObject();
        m_errorMessage = error.value("message").toString(error.value("type").toString());
        m_finished = true;
    }
}

QString ClaudeStream::text() const
{
    QString text;
    for (const auto &block : m_blocks) {
        if (block.value("type").toString() == QLatin1String("text"))
            text += block.value("text").toString();
    }
    return text;
}

QJsonArray ClaudeStream::content() const
{
    QJsonArray content;
    for (const auto &block : m_blocks) {
        // An empty text block is refused when sent back.
        if (block.isEmpty()
            || (block.value("type").toString() == QLatin1String("text")
                && block.value("text").toString().isEmpty()))
            continue;
        content.append(block);
    }
    return content;
}

QList<ToolCall> ClaudeStream::toolCalls() const
{
    QList<ToolCall> calls;
    for (int i = 0; i < m_blocks.size(); ++i) {
        const auto &block = m_blocks.at(i);
        if (block.value("type").toString() != QLatin1String("tool_use"))
            continue;
        ToolCall call;
        call.id = block.value("id").toString();
        call.name = block.value("name").toString();
        const auto input = m_invalidJson.contains(i)
                               ? QJsonObject{{"INVALID_JSON", m_invalidJson.value(i)}}
                               : block.value("input").toObject();
        call.arguments = QString::fromUtf8(QJsonDocument(input).toJson(QJsonDocument::Compact));
        calls.append(call);
    }
    return calls;
}

// --- AnthropicProvider -----------------------------------------------------------------

AnthropicProvider::AnthropicProvider(const QString &apiKey, const QString &model, QObject *parent)
    : ChatProvider(parent)
    , m_apiKey(apiKey.trimmed())
    , m_model(model.trimmed().isEmpty() ? defaultModel() : model.trimmed())
{
    connect(&m_network, &QNetworkAccessManager::finished, this, &AnthropicProvider::onFinished);
}

QJsonObject AnthropicProvider::requestBody(const QList<ChatMessage> &history) const
{
    QStringList system;
    QJsonArray messages;
    for (const auto &message : history) {
        switch (message.role) {
        case ChatMessage::System:
            system << message.content;
            break;
        case ChatMessage::User:
            if (!message.content.trimmed().isEmpty())
                appendMessage(messages,
                              QStringLiteral("user"),
                              QJsonArray{textBlock(message.content)});
            break;
        case ChatMessage::Assistant: {
            QJsonArray content;
            if (!message.toolCalls.isEmpty())
                content = m_assistantContent.value(message.toolCalls.first().id);
            if (content.isEmpty()) {
                // Earlier answers go back as text; their thinking is not needed any more.
                if (!message.content.trimmed().isEmpty())
                    content.append(textBlock(message.content));
                for (const auto &call : message.toolCalls) {
                    content.append(
                        QJsonObject{{"type", "tool_use"},
                                    {"id", call.id},
                                    {"name", call.name},
                                    {"input",
                                     QJsonDocument::fromJson(call.arguments.toUtf8()).object()}});
                }
            }
            appendMessage(messages, QStringLiteral("assistant"), content);
            break;
        }
        case ChatMessage::Tool: {
            QJsonArray result{textBlock(message.content.isEmpty() ? QStringLiteral("(no output)")
                                                                  : message.content)};
            for (const auto &image : message.images)
                result.append(imageBlock(image.toObject()));
            QJsonObject block{{"type", "tool_result"},
                              {"tool_use_id", message.toolCallId},
                              {"content", result}};
            if (message.isError)
                block["is_error"] = true;
            appendMessage(messages, QStringLiteral("user"), QJsonArray{block});
            break;
        }
        }
    }

    QJsonObject body{{"model", m_model},
                     {"max_tokens", kMaxTokens},
                     {"stream", true},
                     // The conversation is cached as it grows (automatic breakpoint)...
                     {"cache_control", QJsonObject{{"type", "ephemeral"}}},
                     {"messages", messages}};
    if (!system.isEmpty()) {
        // ...and the tools and the instructions, which never change, have their own.
        body["system"] = QJsonArray{
            QJsonObject{{"type", "text"},
                        {"text", system.join(QStringLiteral("\n\n"))},
                        {"cache_control", QJsonObject{{"type", "ephemeral"}}}}};
    }
    if (!m_tools.isEmpty()) {
        QJsonArray tools;
        for (const auto &tool : m_tools) {
            auto schema = tool.parameters;
            if (!schema.contains("type"))
                schema["type"] = QStringLiteral("object");
            tools.append(QJsonObject{{"name", tool.name},
                                     {"description", tool.description},
                                     {"input_schema", schema},
                                     // Inputs stream as they are written (an EditPlan can
                                     // be long); ClaudeStream checks them.
                                     {"eager_input_streaming", true}});
        }
        body["tools"] = tools;
        body["tool_choice"] = QJsonObject{
            {"type", m_toolCallsAllowed ? QStringLiteral("auto") : QStringLiteral("none")}};
    }
    return body;
}

void AnthropicProvider::sendMessage(const QList<ChatMessage> &history)
{
    if (m_apiKey.isEmpty()) {
        emit errorOccurred(tr("No Claude API key is configured. Open the settings of this panel "
                              "(the gear button) and paste your key from console.anthropic.com."));
        return;
    }
    QNetworkRequest request{messagesUrl()};
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("x-api-key", m_apiKey.toUtf8());
    request.setRawHeader("anthropic-version", apiVersion());
    request.setTransferTimeout(kTransferTimeoutMs);
    const auto payload = QJsonDocument(requestBody(history)).toJson(QJsonDocument::Compact);
    LOG_DEBUG() << "Coproducer: sending" << history.size() << "message(s) to Claude, model"
                << m_model << "payload bytes=" << payload.size();
    m_stream.reset();
    m_errorBody.clear();
    m_canceled = false;
    m_reply = m_network.post(request, payload);
    connect(m_reply, &QNetworkReply::readyRead, this, &AnthropicProvider::onReadyRead);
    emit responseStarted();
}

void AnthropicProvider::cancel()
{
    if (m_reply) {
        m_canceled = true;
        m_reply->abort();
    }
}

void AnthropicProvider::onReadyRead()
{
    if (!m_reply)
        return;
    const auto bytes = m_reply->readAll();
    // An error comes as one JSON body, not as a stream.
    if (m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() >= 400) {
        m_errorBody += bytes;
        return;
    }
    const auto text = m_stream.feed(bytes);
    if (!text.isEmpty())
        emit tokenReceived(text);
}

QString AnthropicProvider::errorText(int status,
                                     const QByteArray &body,
                                     const QString &fallback) const
{
    const auto error = QJsonDocument::fromJson(body).object().value("error").toObject();
    auto details = error.value("message").toString();
    if (details.isEmpty())
        details = fallback;
    QString message;
    switch (status) {
    case 401:
        message = tr("The Claude API key is not valid. Check it in the settings of this panel.");
        break;
    case 403:
        message = tr("This Claude API key cannot use %1.").arg(m_model);
        break;
    case 404:
        message
            = tr("The model %1 was not found. Choose another one in the settings of this panel.")
                  .arg(m_model);
        break;
    case 429:
        message = tr(
            "Too many requests to Claude, or no credit left. Wait a minute and try again.");
        break;
    case 500:
    case 502:
    case 503:
    case 529:
        message = tr("Claude is busy right now. Try again in a moment.");
        break;
    default:
        message = tr("Claude could not answer.");
        break;
    }
    return details.isEmpty() ? message : message + QStringLiteral("\n\n") + details;
}

void AnthropicProvider::onFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply != m_reply)
        return;
    m_reply = nullptr;
    if (m_canceled) {
        // The user canceled; CoproducerDock already reset itself.
        m_canceled = false;
        m_stream.reset();
        return;
    }
    if (reply->error() == QNetworkReply::OperationCanceledError && !m_stream.finished()) {
        emit errorOccurred(tr("Claude did not answer in time. Check the Internet connection "
                              "and try again."));
        return;
    }
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status >= 400 || (reply->error() != QNetworkReply::NoError && !m_stream.finished())) {
        m_errorBody += reply->readAll();
        const auto message = errorText(status, m_errorBody, reply->errorString());
        LOG_ERROR() << "Coproducer: Claude request failed:" << status << message;
        emit errorOccurred(message);
        return;
    }
    const auto text = m_stream.feed(reply->readAll() + '\n');
    if (!text.isEmpty())
        emit tokenReceived(text);

    if (!m_stream.errorMessage().isEmpty()) {
        emit errorOccurred(tr("Claude stopped with an error: %1").arg(m_stream.errorMessage()));
        return;
    }
    const auto stop = m_stream.stopReason();
    LOG_DEBUG() << "Coproducer: Claude stop reason" << stop << "tokens in"
                << m_stream.usage().promptTokens << "cached" << m_stream.cacheReadTokens() << "out"
                << m_stream.usage().completionTokens;
    if (stop == QLatin1String("refusal")) {
        // A refusal can cut a tool call off: never run that turn's tools.
        emit errorOccurred(tr("Claude declined this request."));
        return;
    }
    const auto calls = m_stream.toolCalls();
    if (stop == QLatin1String("max_tokens")) {
        // A cut tool input usually still parses: do not run it.
        emit errorOccurred(tr("Claude's answer was too long and was cut off. Ask for a smaller "
                              "step."));
        return;
    }
    if (!calls.isEmpty()) {
        m_assistantContent.insert(calls.first().id, m_stream.content());
        emit toolCallsRequested(calls, m_stream.text());
        return;
    }
    if (m_stream.text().trimmed().isEmpty()) {
        emit errorOccurred(tr("Claude returned an empty answer."));
        return;
    }
    emit responseReceived(m_stream.text(), m_stream.usage());
}

} // namespace Coproducer
