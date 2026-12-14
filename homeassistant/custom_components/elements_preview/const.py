"""Constants for the ESPHome Elements Preview integration."""

from __future__ import annotations

DOMAIN = "elements_preview"
VERSION = "1.1.3"
CONF_DEVICES = "devices"
DEFAULT_FPS = 25
MAX_FPS = 50
FRONTEND_URL_BASE = "/elements_preview"
CARD_FILENAME = "elements-preview-card.js"
CARD_URL = f"{FRONTEND_URL_BASE}/{CARD_FILENAME}?v={VERSION}"
STREAM_CONNECT_TIMEOUT = 5
STREAM_READ_TIMEOUT = 15
ESPHOME_DOMAIN = "esphome"
