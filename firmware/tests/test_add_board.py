"""Check the board overlay and the board's no-server default."""
import json
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import add_board


class BoardOverlayTest(unittest.TestCase):
    def test_older_source_refreshes_build_input(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            main = root / "main"
            main.mkdir()
            config = main / "Kconfig.projbuild"
            cmake = main / "CMakeLists.txt"
            config.write_text(add_board.KCONFIG_ANCHOR)
            cmake.write_text(add_board.CMAKE_ANCHOR + add_board.REQUIRES_ANCHOR)
            (main / "application.cc").write_text(ACTIVATION_TASK)
            source = root / "source"
            source.mkdir()
            board = source / "board.cc"
            board.write_text("first")
            with patch.object(add_board, "BOARD_SRC", source), patch.object(
                sys, "argv", ["add_board.py", str(root)]
            ):
                add_board.main()
                obj = root / "board.o"
                obj.touch()
                os.utime(obj, (2000, 2000))
                board.write_text("second")
                os.utime(board, (1000, 1000))
                add_board.main()

            copied = main / "boards" / add_board.BOARD_DIR / board.name
            self.assertEqual(copied.read_text(), "second")
            self.assertGreater(copied.stat().st_mtime, obj.stat().st_mtime)
            self.assertEqual(config.read_text().count(add_board.KCONFIG_ENTRY), 1)
            self.assertEqual(cmake.read_text().count(add_board.CMAKE_ENTRY), 1)
            self.assertEqual(cmake.read_text().count(add_board.REQUIRES_ENTRY), 1)


BOARD_DIR = Path(__file__).resolve().parents[1] / "boards" / "mosaicochan"

# The start of upstream's ActivationTask at the pinned commit, around the anchor.
ACTIVATION_TASK = (
    "void Application::ActivationTask() {\n"
    "    // Create OTA object for activation process\n"
    "    ota_ = std::make_unique<Ota>();\n"
    "\n"
    "    // Check for new assets version\n"
    "    CheckAssetsVersion();\n"
    "\n"
    + add_board.APP_ANCHOR
    + "\n"
    "    // Initialize the protocol\n"
    "    InitializeProtocol();\n"
    "}\n"
    "void Application::CheckAssetsVersion() {\n"
    '    std::string download_url = settings.GetString("download_url");\n'
    "    if (!download_url.empty()) {\n"
    "        assets.Download(download_url, callback);\n"
    "    }\n"
    "    assets.Apply();\n"
    "}\n"
)


class NoServerTest(unittest.TestCase):
    def run_add_board(self, application_text):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        main = root / "main"
        main.mkdir()
        (main / "Kconfig.projbuild").write_text(add_board.KCONFIG_ANCHOR)
        (main / "CMakeLists.txt").write_text(
            add_board.CMAKE_ANCHOR + add_board.REQUIRES_ANCHOR
        )
        app = main / "application.cc"
        app.write_text(application_text)
        with patch.object(sys, "argv", ["add_board.py", str(root)]):
            add_board.main()
            add_board.main()
        return app.read_text()

    def test_every_build_sets_no_server(self):
        builds = json.loads((BOARD_DIR / "config.json").read_text())["builds"]
        self.assertGreater(len(builds), 0)
        for build in builds:
            lines = [line for line in build["sdkconfig_append"] if line.startswith("CONFIG_OTA_URL=")]
            self.assertEqual(lines, ['CONFIG_OTA_URL=""'], build["name"])

    def test_console_stays_on_uart0(self):
        # USB Serial/JTAG shares GPIO33 with camera D2 and does not reach the
        # Type-C port, so no build may route the console, primary or
        # secondary, to it. The secondary console is a Kconfig choice, so it
        # must be set to NONE; "SECONDARY_USB_SERIAL_JTAG=n" is ignored.
        builds = json.loads((BOARD_DIR / "config.json").read_text())["builds"]
        for build in builds:
            lines = build["sdkconfig_append"]
            self.assertIn("CONFIG_ESP_CONSOLE_UART_DEFAULT=y", lines, build["name"])
            self.assertIn("CONFIG_ESP_CONSOLE_SECONDARY_NONE=y", lines, build["name"])
            self.assertIn("CONFIG_USJ_ENABLE_USB_SERIAL_JTAG=n", lines, build["name"])
            self.assertFalse([l for l in lines if "SERIAL_JTAG=y" in l], build["name"])

    def test_empty_url_skips_version_check_and_protocol(self):
        text = self.run_add_board(ACTIVATION_TASK)
        self.assertEqual(text.count(add_board.APP_ENTRY), 1)
        offline = text.index("if (ota_->GetCheckVersionUrl().empty())")
        end = text.index("#endif", offline)
        branch = text[offline:end]
        # The offline branch returns before the version check and the protocol.
        self.assertIn("return;", branch)
        self.assertNotIn("CheckNewVersion", branch)
        self.assertNotIn("InitializeProtocol", branch)
        self.assertNotIn("MAIN_EVENT_ACTIVATION_DONE", branch)
        self.assertLess(end, text.index("    CheckNewVersion();"))
        self.assertLess(end, text.index("    InitializeProtocol();"))
        # A server that is set takes the upstream path unchanged.
        self.assertIn(add_board.APP_ANCHOR, text)
        # Other boards build the upstream code.
        self.assertTrue(text[text.index("#if"):].startswith("#if CONFIG_BOARD_TYPE_PROYECTO26_MOSAICOCHAN"))

    def test_offline_skips_pending_download_but_applies_local_assets(self):
        text = self.run_add_board(ACTIVATION_TASK)
        assets = text.split("void Application::CheckAssetsVersion()", 1)[1]
        self.assertEqual(assets.count("download_url.clear();"), 1)
        guard = assets.index("#if CONFIG_BOARD_TYPE_PROYECTO26_MOSAICOCHAN")
        server = assets.index("ota_->GetCheckVersionUrl().empty()", guard)
        clear = assets.index("download_url.clear();", server)
        end = assets.index("#endif", clear)
        self.assertLess(end, assets.index("if (!download_url.empty())"))
        self.assertLess(assets.index("assets.Download("), assets.index("assets.Apply();"))

    def test_missing_anchor_fails_loudly(self):
        with self.assertRaises(SystemExit):
            self.run_add_board("void Application::ActivationTask() {}\n")

    def test_board_names_no_outside_host(self):
        sources = [p for p in BOARD_DIR.iterdir() if p.suffix in {".cc", ".h", ".json"}]
        self.assertGreater(len(sources), 0)
        for source in sources:
            found = re.findall(r"\b(?:https?|wss?|mqtts?)://[^\s\"']+", source.read_text())
            self.assertEqual(found, [], source.name)
