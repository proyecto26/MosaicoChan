"""Check the board overlay when an older checkout replaces newer build inputs."""
import os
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
            cmake.write_text(add_board.CMAKE_ANCHOR)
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
