#!/usr/bin/env python3
"""
test_stage5_in_app_chat_verification.py

Stage 5 of docs/analisis-y-rutas-2026-12.md: ask for the video in the app itself, without
Claude Desktop ("quita los silencios y exporta").

- P1: a Claude provider for the chat panel (Coproducer): Messages API with streaming, API
      version 2026-10-21, prompt caching, thinking blocks sent back in the tool loop, tool
      inputs checked strictly, nothing run on max_tokens or refusal (unit tested by
      tests/test_anthropic_provider.cpp)
- T1: the chat runs the 43 tools of Shotcut AI in the app (one undo step each, shown in the
      chat and in What the AI changed) and, with Claude, the media analysis tools of
      shotcut-analysis over stdio; smaller models get 15 core tools
- K1: the key is kept encrypted on Windows (DPAPI) and never sent to another provider
- D1: settings dialog, Spanish texts and documentation
"""

import re
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SRC = PROJECT_ROOT / "src"
PROVIDER = SRC / "coproducer" / "anthropicprovider.cpp"
DOCK = SRC / "docks" / "coproducerdock.cpp"
DIALOG = SRC / "dialogs" / "coproducersettingsdialog.cpp"


def read(path):
    return Path(path).read_text(encoding="utf-8")


def flat(text):
    return re.sub(r"\s+", " ", text)


def function(source, signature):
    start = source.index(signature)
    return flat(source[start:source.index("\n}\n", start)])


class TestP1Provider(unittest.TestCase):
    def setUp(self):
        self.source = read(PROVIDER)
        self.header = read(SRC / "coproducer" / "anthropicprovider.h")

    def test_messages_api(self):
        self.assertIn('return QStringLiteral("claude-opus-5-5");', self.header)
        self.assertIn('return QByteArrayLiteral("2026-10-21");', self.header)
        self.assertIn('"https://api.anthropic.com/v1/messages"', self.source)
        send = function(self.source, "void AnthropicProvider::sendMessage(")
        self.assertIn('request.setRawHeader("x-api-key", m_apiKey.toUtf8());', send)
        self.assertIn('request.setRawHeader("anthropic-version", apiVersion());', send)
        body = function(self.source, "QJsonObject AnthropicProvider::requestBody(")
        self.assertIn('{"stream", true}', body)
        self.assertNotIn("temperature", body)
        self.assertNotIn("budget_tokens", body)
        # Caching: the tools and instructions, then the conversation.
        self.assertIn('{"cache_control", QJsonObject{{"type", "ephemeral"}}}', body)
        self.assertIn('{"eager_input_streaming", true}', body)
        self.assertIn("m_toolCallsAllowed ? QStringLiteral(\"auto\") : QStringLiteral(\"none\")", body)

    def test_tool_loop_safety(self):
        finished = function(self.source, "void AnthropicProvider::onFinished(")
        self.assertIn('stop == QLatin1String("refusal")', finished)
        self.assertIn('stop == QLatin1String("max_tokens")', finished)
        self.assertIn("m_assistantContent.insert(calls.first().id, m_stream.content());", finished)
        stop = function(self.source, "void ClaudeStream::handleEvent(")
        self.assertIn("QJsonDocument::fromJson(json.toUtf8(), &error)", stop)
        self.assertIn('signature_delta', stop)
        self.assertIn('{"INVALID_JSON", m_invalidJson.value(i)}', flat(self.source))
        # The test server address only works on this computer.
        url = function(self.source, "QUrl messagesUrl()")
        self.assertIn('custom.host() == QLatin1String("127.0.0.1")', url)
        cmake = read(PROJECT_ROOT / "tests" / "CMakeLists.txt")
        self.assertIn("add_test(NAME anthropic_provider COMMAND test_anthropic_provider)", cmake)
        test = read(PROJECT_ROOT / "tests" / "test_anthropic_provider.cpp")
        for case in ("readsAToolTurnInPieces", "invalidToolInputIsNotRun", "buildsTheRequest"):
            self.assertIn("void %s()" % case, test)


class TestT1Tools(unittest.TestCase):
    def setUp(self):
        self.dock = read(DOCK)

    def test_edit_tools_in_the_app(self):
        self.assertIn("m_editTools->registerTools(m_editServer);", self.dock)
        run = function(self.dock, "void CoproducerDock::runEditTool()")
        self.assertIn("m_editServer.callTool(m_activeToolCall.name, document.object())", run)
        self.assertIn("QTimer::singleShot(0, this, &CoproducerDock::runEditTool);", flat(self.dock))
        self.assertIn('QStringLiteral("✓ %1").arg(command->text())', flat(self.dock))
        self.assertIn("const int kMaxEditRounds = 40;", self.dock)
        self.assertIn("m_aiAssistantDock->watchTools(m_coproducerDock->editTools());",
                      read(SRC / "mainwindow.cpp"))
        core = re.search(r"const QStringList kCoreEditTools\{(.*?)\};", self.dock, re.S).group(1)
        self.assertEqual(len(re.findall(r'"[a-z_]+"', core)), 17)

    def test_analysis_tools(self):
        self.assertIn("m_analysis->start(AIAgentServer::pythonPath(), {script});", flat(self.dock))
        definitions = function(self.dock, "QList<Coproducer::ToolDefinition> CoproducerDock::analysisToolDefinitions()")
        self.assertIn('tool.name = QStringLiteral("analysis_") + tool.name;', definitions)
        client = read(SRC / "coproducer" / "stdiomcpclient.cpp")
        self.assertIn('send(QStringLiteral("tools/list"), QJsonObject())', client)
        self.assertIn('notify(QStringLiteral("notifications/initialized"));', client)

    def test_claude_is_the_default(self):
        self.assertIn('settings.value("coproducer/provider", "claude")', read(SRC / "settings.cpp"))
        self.assertIn('if (provider == QStringLiteral("claude")) {', self.dock)


class TestK1Key(unittest.TestCase):
    def test_encrypted_on_windows(self):
        tools = flat(read(SRC / "windowstools.cpp"))
        self.assertIn("CryptProtectData( &in, L\"Shotcut AI\"", tools)
        self.assertIn("CryptUnprotectData(", tools)
        self.assertIn("crypt32", read(SRC / "CMakeLists.txt"))
        settings = function(read(SRC / "settings.cpp"), "QString ShotcutSettings::coproducerClaudeApiKey()")
        self.assertIn('qEnvironmentVariable("ANTHROPIC_API_KEY")', settings)

    def test_key_not_sent_to_openai(self):
        dialog = read(DIALOG)
        refresh = function(dialog, "void CoproducerSettingsDialog::refreshOpenAiModels(")
        self.assertIn('m_providerCombo->currentData().toString() != QStringLiteral("openai")', refresh)
        auto = function(dialog, "void CoproducerSettingsDialog::maybeAutoRefreshOpenAiModels()")
        self.assertIn('!= QStringLiteral("openai")', auto)


class TestD1Texts(unittest.TestCase):
    def test_spanish_and_docs(self):
        spanish = read(PROJECT_ROOT / "translations" / "shotcut_es.ts")
        self.assertIn("<name>Coproducer::AnthropicProvider</name>", spanish)
        self.assertIn("<translation>Editando: %1...</translation>", spanish)
        self.assertIn("Pide a la IA que edite tu vídeo", spanish)
        self.assertIn('tr("Claude (Anthropic)")', read(DIALOG))
        self.assertIn("## Chat dentro de la app (Etapa 5)", read(PROJECT_ROOT / "docs" / "ai-mcp.md"))
        self.assertIn("## 7. Sin Claude Desktop", read(PROJECT_ROOT / "docs" / "guia-principiante.md"))
        analysis = read(PROJECT_ROOT / "docs" / "analisis-y-rutas-2026-12.md")
        for item in ("5.1", "5.2", "5.3"):
            self.assertIn("- [x] **%s**" % item, analysis)


if __name__ == "__main__":
    unittest.main(verbosity=2)
