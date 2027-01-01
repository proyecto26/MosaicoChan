#!/usr/bin/env python3
"""Add the MosaicoChan board to a xiaozhi-esp32 checkout.

Copies firmware/boards/mosaicochan into main/boards/proyecto26/mosaicochan and
registers it in main/Kconfig.projbuild and main/CMakeLists.txt, right after the
ESP-Mosaico board it is based on, with the driver of the pulse counter that the
neck reads its button with. It also adds the offline start to
main/application.cc: on this board, with no update server set, the robot
contacts no outside server and starts no protocol. Safe to run again: the copy
is refreshed and each change is only added once.
"""
import shutil
import sys
from pathlib import Path

BOARD_SRC = Path(__file__).resolve().parent.parent / "boards" / "mosaicochan"
BOARD_DIR = "proyecto26/mosaicochan"
SYMBOL = "BOARD_TYPE_PROYECTO26_MOSAICOCHAN"

KCONFIG_ANCHOR = (
    "    config BOARD_TYPE_ESP_MOSAICO\n"
    '        bool "Espressif ESP-Mosaico"\n'
    "        depends on IDF_TARGET_ESP32S31\n"
)
KCONFIG_ENTRY = (
    f"    config {SYMBOL}\n"
    '        bool "Proyecto26 MosaicoChan (ESP-Mosaico)"\n'
    "        depends on IDF_TARGET_ESP32S31\n"
)

CMAKE_ANCHOR = "elseif(CONFIG_BOARD_TYPE_ESP_MOSAICO)\n"
CMAKE_ENTRY = (
    f"elseif(CONFIG_{SYMBOL})\n"
    f'    set(BOARD_DIR "{BOARD_DIR}")\n'
    "    set(BUILTIN_TEXT_FONT font_noto_sans_basic_30_4)\n"
    "    set(BUILTIN_ICON_FONT font_material_symbols_30_4)\n"
    "    set(DEFAULT_EMOJI_COLLECTION noto-color-emoji_64)\n"
)
REQUIRES_ANCHOR = 'set(MAIN_PRIV_REQUIRES_EXTRA "")\n'
REQUIRES_ENTRY = "list(APPEND MAIN_PRIV_REQUIRES_EXTRA esp_driver_pcnt)\n"


# The board sets CONFIG_OTA_URL to "" (config.json), so a build has no default
# server. Upstream would retry an empty URL ten times with doubling waits and
# then start MQTT with whatever an earlier firmware left in NVS. On this board
# an empty URL means: stay offline, contact no outside server, start no
# protocol. Reflexes and the setup portal keep working.
APP_ANCHOR = (
    "    // Check for new firmware version\n"
    "    CheckNewVersion();\n"
)
APP_ENTRY = (
    "#if CONFIG_BOARD_TYPE_PROYECTO26_MOSAICOCHAN\n"
    "    // MosaicoChan: no update server set, so stay offline (firmware/README.md, Server).\n"
    "    if (ota_->GetCheckVersionUrl().empty()) {\n"
    '        ESP_LOGW(TAG, "No server set: staying offline. Set one in the setup portal.");\n'
    "        Schedule([this]() {\n"
    "            ota_.reset();\n"
    "            SetDeviceState(kDeviceStateIdle);\n"
    "            Board::GetInstance().SetPowerSaveLevel(PowerSaveLevel::LOW_POWER);\n"
    "            // Runs after the idle handler, which clears the chat message.\n"
    "            Schedule([]() {\n"
    "                auto display = Board::GetInstance().GetDisplay();\n"
    '                display->SetStatus("Offline");\n'
    '                display->SetChatMessage("system", "No server set. Press the button to open setup.");\n'
    "            });\n"
    "        });\n"
    "        return;\n"
    "    }\n"
    "#endif\n"
    "\n"
)


# CheckAssetsVersion runs before the activation guard. A download queued by
# an earlier session must not contact its host when the server is unset.
ASSETS_ANCHOR = '    std::string download_url = settings.GetString("download_url");\n'
ASSETS_ENTRY = (
    "#if CONFIG_BOARD_TYPE_PROYECTO26_MOSAICOCHAN\n"
    "    if (!download_url.empty() && (!ota_ || ota_->GetCheckVersionUrl().empty())) {\n"
    '        settings.EraseKey("download_url");\n'
    "        download_url.clear();\n"
    "    }\n"
    "#endif\n"
)


def insert_once(path: Path, anchor: str, entry: str, after: bool) -> None:
    text = path.read_text(encoding="utf-8")
    if entry in text:
        return
    if anchor not in text:
        sys.exit(f"{path}: anchor not found, the pinned xiaozhi commit may have moved:\n{anchor}")
    replacement = anchor + entry if after else entry + anchor
    path.write_text(text.replace(anchor, replacement, 1), encoding="utf-8")


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit("usage: add_board.py <xiaozhi-esp32 checkout>")
    root = Path(sys.argv[1])
    main_dir = root / "main"

    dest = main_dir / "boards" / BOARD_DIR
    if dest.exists():
        shutil.rmtree(dest)
    # Ninja must rebuild the board even when a checkout supplied older files.
    # copy2 preserves those timestamps and can leave stale objects in the image.
    shutil.copytree(BOARD_SRC, dest, copy_function=shutil.copy)

    insert_once(main_dir / "Kconfig.projbuild", KCONFIG_ANCHOR, KCONFIG_ENTRY, after=True)
    insert_once(main_dir / "CMakeLists.txt", CMAKE_ANCHOR, CMAKE_ENTRY, after=False)
    insert_once(main_dir / "CMakeLists.txt", REQUIRES_ANCHOR, REQUIRES_ENTRY, after=True)
    insert_once(main_dir / "application.cc", APP_ANCHOR, APP_ENTRY, after=False)
    insert_once(main_dir / "application.cc", ASSETS_ANCHOR, ASSETS_ENTRY, after=True)
    print(f"Added {BOARD_DIR} as CONFIG_{SYMBOL}")


if __name__ == "__main__":
    main()
