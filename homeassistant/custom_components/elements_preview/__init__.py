"""Authenticated Home Assistant proxy and card for ESPHome Elements."""

from __future__ import annotations

import asyncio
import logging
from pathlib import Path
import re
from typing import Any
from urllib.parse import urlsplit

from aiohttp import ClientError, ClientTimeout, web
import voluptuous as vol

from homeassistant.components.frontend import add_extra_js_url
from homeassistant.components.http import HomeAssistantView, StaticPathConfig
from homeassistant.config_entries import ConfigEntry
from homeassistant.const import (
    EVENT_HOMEASSISTANT_STARTED,
    EVENT_HOMEASSISTANT_STOP,
)
from homeassistant.core import CoreState, Event, HomeAssistant
from homeassistant.helpers import config_validation as cv
from homeassistant.helpers.aiohttp_client import async_get_clientsession
from homeassistant.helpers.typing import ConfigType
from homeassistant.util import slugify

from .const import (
    CARD_FILENAME,
    CARD_URL,
    CONF_DEVICES,
    DEFAULT_FPS,
    DOMAIN,
    ESPHOME_DOMAIN,
    FRONTEND_URL_BASE,
    MAX_FPS,
    STREAM_CONNECT_TIMEOUT,
    STREAM_READ_TIMEOUT,
    VERSION,
)

__all__ = [
    "CARD_FILENAME",
    "CARD_URL",
    "CONF_DEVICES",
    "CONFIG_SCHEMA",
    "DEFAULT_FPS",
    "DOMAIN",
    "ESPHOME_DOMAIN",
    "FRONTEND_URL_BASE",
    "MAX_FPS",
    "STREAM_CONNECT_TIMEOUT",
    "STREAM_READ_TIMEOUT",
    "VERSION",
    "ElementsPreviewDevicesView",
    "ElementsPreviewStreamView",
    "async_remove_entry",
    "async_setup",
    "async_setup_entry",
    "async_unload_entry",
    "discover_esphome_devices",
    "host_to_device_url",
    "normalize_device_url",
    "parse_fps",
    "resolve_device_list",
    "resolve_device_url",
    "validate_device_id",
]

DEVICE_ID_RE = re.compile(r"^[a-z0-9_-]+$")
_LOGGER = logging.getLogger(__name__)


def validate_device_id(value: Any) -> str:
    """Validate a YAML device override key (lowercase slug or ESPHome name)."""
    if not isinstance(value, str) or not DEVICE_ID_RE.fullmatch(value):
        raise vol.Invalid(
            "Device ID must contain only lowercase letters, digits, '_' or '-'"
        )
    return value


def normalize_device_url(value: Any) -> str:
    """Validate and normalize an Elements device base URL."""
    raw = cv.string(value).strip()
    parts = urlsplit(raw)
    if parts.scheme not in ("http", "https"):
        raise vol.Invalid("Device URL must use http or https")
    if not parts.hostname:
        raise vol.Invalid("Device URL must include a hostname")
    if parts.query or parts.fragment:
        raise vol.Invalid("Device URL must not include query or fragment")
    if parts.username is not None or parts.password is not None:
        raise vol.Invalid("Device URL must not include credentials")
    path = parts.path.rstrip("/")
    return f"{parts.scheme}://{parts.netloc}{path}"


def host_to_device_url(host: str) -> str:
    """Convert an ESPHome config entry host into a normalized HTTP base URL."""
    if not isinstance(host, str):
        raise vol.Invalid("Device host must be a string")
    stripped = host.strip()
    if (
        not stripped
        or any(ch.isspace() for ch in stripped)
        or any(ch in stripped for ch in ("/", "\\", "@", "?", "#"))
    ):
        raise vol.Invalid("Device host contains invalid characters")
    if ":" in stripped and not stripped.startswith("["):
        candidate = f"http://[{stripped}]"
    else:
        candidate = f"http://{stripped}"
    return normalize_device_url(candidate)


def parse_fps(raw: str | None) -> int:
    """Parse an optional fps query parameter strictly within 1..MAX_FPS."""
    if raw is None:
        return DEFAULT_FPS
    if isinstance(raw, bool) or not isinstance(raw, str):
        raise ValueError("Invalid fps parameter.")
    if not raw or not raw.isascii() or not raw.isdigit():
        raise ValueError("Invalid fps parameter.")
    fps = int(raw, 10)
    if fps < 1 or fps > MAX_FPS:
        raise ValueError("Invalid fps parameter.")
    return fps


CONFIG_SCHEMA = vol.Schema(
    {
        DOMAIN: vol.Any(
            None,
            vol.Schema(
                {
                    vol.Optional(CONF_DEVICES, default={}): vol.Schema(
                        {validate_device_id: normalize_device_url}
                    )
                }
            ),
        )
    },
    extra=vol.ALLOW_EXTRA,
)


def discover_esphome_devices(
    hass: HomeAssistant,
) -> tuple[dict[str, str], dict[str, str]]:
    """Discover enabled ESPHome config entries and build canonical/alias maps."""
    canonical: dict[str, str] = {}
    aliases: dict[str, str] = {}

    for entry in hass.config_entries.async_entries(ESPHOME_DOMAIN):
        if getattr(entry, "disabled_by", None) is not None:
            continue
        host = entry.data.get("host")
        if not isinstance(host, str) or not host.strip():
            continue
        try:
            url = host_to_device_url(host)
        except vol.Invalid:
            continue

        device_name = entry.data.get("device_name")
        title_slug = slugify(entry.title or "")
        if isinstance(device_name, str) and device_name.strip():
            primary_key = device_name.strip().lower()
        else:
            primary_key = title_slug
        if not primary_key:
            continue

        canonical.setdefault(primary_key, url)
        for alias in (
            primary_key,
            slugify(primary_key),
            title_slug,
            getattr(entry, "entry_id", ""),
        ):
            if alias:
                aliases.setdefault(alias, url)

    return canonical, aliases


def resolve_device_list(
    hass: HomeAssistant, overrides: dict[str, str]
) -> list[str]:
    """Return merged list of auto-discovered and YAML-overridden device IDs."""
    canonical, _ = discover_esphome_devices(hass)
    return list(dict.fromkeys([*canonical.keys(), *overrides.keys()]))


def resolve_device_url(
    hass: HomeAssistant, device_id: str, overrides: dict[str, str]
) -> str | None:
    """Resolve a device ID to its base URL, preferring YAML overrides."""
    if device_id in overrides:
        return overrides[device_id]
    lowered = device_id.lower()
    if lowered in overrides:
        return overrides[lowered]

    _, aliases = discover_esphome_devices(hass)
    for key in (device_id, lowered, slugify(device_id)):
        if key and key in aliases:
            return aliases[key]
    return None


def _get_state(hass: HomeAssistant) -> dict[str, Any]:
    """Get or initialize shared integration runtime state on hass.data."""
    return hass.data.setdefault(
        DOMAIN,
        {
            "overrides": {},
            "yaml_configured": False,
            "entry_configured": False,
            "registered": False,
            "register_lock": asyncio.Lock(),
            "stop_event": asyncio.Event(),
            "active_tasks": set(),
        },
    )


def _is_enabled(state: dict[str, Any]) -> bool:
    """Return True when enabled via config entry or YAML."""
    return bool(state["yaml_configured"] or state["entry_configured"])


def _get_lovelace_storage_resources(hass: HomeAssistant) -> Any | None:
    """Return Lovelace's ResourceStorageCollection when running in storage mode."""
    lovelace = hass.data.get("lovelace")
    if lovelace is None:
        return None
    if isinstance(lovelace, dict):
        resources = lovelace.get("resources")
        mode = lovelace.get("resource_mode", lovelace.get("mode"))
    else:
        resources = getattr(lovelace, "resources", None)
        mode = getattr(
            lovelace, "resource_mode", getattr(lovelace, "mode", None)
        )
    if mode != "storage" or resources is None:
        return None
    for attr in (
        "async_items",
        "async_create_item",
        "async_update_item",
        "async_delete_item",
    ):
        if not callable(getattr(resources, attr, None)):
            return None
    return resources


async def _ensure_resources_loaded(resources: Any) -> None:
    """Ensure lazy Lovelace resources are loaded from storage before mutating."""
    if not getattr(resources, "loaded", True):
        if callable(getattr(resources, "async_load", None)):
            await resources.async_load()
        elif callable(getattr(resources, "async_get_info", None)):
            await resources.async_get_info()


async def _async_register_lovelace_resource(hass: HomeAssistant) -> bool:
    """Register or update the card module in Lovelace storage resources."""
    resources = _get_lovelace_storage_resources(hass)
    if resources is None:
        return False

    base_url = f"{FRONTEND_URL_BASE}/{CARD_FILENAME}"
    try:
        await _ensure_resources_loaded(resources)
        matching = [
            item
            for item in resources.async_items()
            if str(item.get("url", "")).split("?", 1)[0] == base_url
        ]
        if matching:
            existing = matching[0]
            if (
                existing.get("url") != CARD_URL
                or existing.get("type") != "module"
            ):
                await resources.async_update_item(
                    existing["id"], {"res_type": "module", "url": CARD_URL}
                )
        else:
            await resources.async_create_item(
                {"res_type": "module", "url": CARD_URL}
            )
    except Exception as err:
        _LOGGER.warning(
            "Failed to register Lovelace resource %s: %s", CARD_URL, err
        )
        return False
    return True


async def _async_unregister_lovelace_resource(hass: HomeAssistant) -> None:
    """Remove the card module from Lovelace storage resources."""
    resources = _get_lovelace_storage_resources(hass)
    if resources is None:
        return

    base_url = f"{FRONTEND_URL_BASE}/{CARD_FILENAME}"
    try:
        await _ensure_resources_loaded(resources)
        matching = [
            item
            for item in resources.async_items()
            if str(item.get("url", "")).split("?", 1)[0] == base_url
        ]
        for item in matching:
            await resources.async_delete_item(item["id"])
    except Exception as err:
        _LOGGER.warning(
            "Failed to unregister Lovelace resource %s: %s", base_url, err
        )


async def _async_ensure_registered(
    hass: HomeAssistant, state: dict[str, Any]
) -> None:
    """Register static assets, JS resource, shutdown hook, and views once."""
    if state["registered"]:
        return
    async with state["register_lock"]:
        if state["registered"]:
            return

        frontend_dir = Path(__file__).parent / "frontend"
        await hass.http.async_register_static_paths(
            [
                StaticPathConfig(
                    url_path=FRONTEND_URL_BASE,
                    path=str(frontend_dir),
                    cache_headers=True,
                )
            ]
        )

        async def _register_frontend(_event: Event | None = None) -> None:
            if not await _async_register_lovelace_resource(hass):
                add_extra_js_url(hass, CARD_URL)

        if getattr(hass, "state", None) == CoreState.running:
            await _register_frontend()
        else:
            add_extra_js_url(hass, CARD_URL)
            hass.bus.async_listen_once(
                EVENT_HOMEASSISTANT_STARTED, _register_frontend
            )

        stop_event: asyncio.Event = state["stop_event"]
        active_tasks: set[asyncio.Task[Any]] = state["active_tasks"]

        def _on_stop(_event: Event) -> None:
            stop_event.set()
            for task in list(active_tasks):
                task.cancel()

        hass.bus.async_listen_once(EVENT_HOMEASSISTANT_STOP, _on_stop)
        hass.http.register_view(ElementsPreviewDevicesView(hass, state))
        hass.http.register_view(ElementsPreviewStreamView(hass, state))
        state["registered"] = True


class ElementsPreviewDevicesView(HomeAssistantView):
    """Return available Elements device IDs for the frontend card."""

    url = "/api/elements_preview/devices"
    name = "api:elements_preview:devices"
    requires_auth = True

    def __init__(self, hass: HomeAssistant, state: dict[str, Any]) -> None:
        """Store Home Assistant reference and shared integration state."""
        self._hass = hass
        self._state = state

    async def get(self, request: web.Request) -> web.Response:
        """Return merged list of discovered and overridden device IDs."""
        if self._state["stop_event"].is_set():
            return web.Response(status=503, text="Home Assistant is stopping.")
        if not _is_enabled(self._state):
            return web.Response(
                status=503, text="Elements preview is unavailable."
            )
        devices = resolve_device_list(self._hass, self._state["overrides"])
        return self.json({"devices": devices})


class ElementsPreviewStreamView(HomeAssistantView):
    """Proxy the binary RGB565 stream from an Elements device over LAN."""

    url = "/api/elements_preview/stream/{device_id}"
    name = "api:elements_preview:stream"
    requires_auth = True

    def __init__(self, hass: HomeAssistant, state: dict[str, Any]) -> None:
        """Initialize the streaming proxy view."""
        self._hass = hass
        self._state = state

    async def get(
        self, request: web.Request, device_id: str
    ) -> web.StreamResponse:
        """Stream framed RGB565 packets from the resolved device."""
        stop_event: asyncio.Event = self._state["stop_event"]
        active_tasks: set[asyncio.Task[Any]] = self._state["active_tasks"]

        if stop_event.is_set():
            return web.Response(status=503, text="Home Assistant is stopping.")
        if not _is_enabled(self._state):
            return web.Response(
                status=503, text="Elements preview is unavailable."
            )

        base_url = resolve_device_url(
            self._hass, device_id, self._state["overrides"]
        )
        if base_url is None:
            return web.Response(status=404, text="Unknown elements device.")

        try:
            fps = parse_fps(request.query.get("fps"))
        except ValueError:
            return web.Response(status=400, text="Invalid fps parameter.")

        task = asyncio.current_task()
        if task is not None:
            active_tasks.add(task)

        response: web.StreamResponse | None = None
        try:
            session = async_get_clientsession(self._hass)
            timeout = ClientTimeout(
                total=None,
                connect=STREAM_CONNECT_TIMEOUT,
                sock_read=STREAM_READ_TIMEOUT,
            )
            target_url = f"{base_url}/stream?fps={fps}"
            async with session.get(target_url, timeout=timeout) as upstream:
                if upstream.status != 200:
                    body = await upstream.text()
                    return web.Response(
                        status=upstream.status,
                        text=body or f"Upstream returned HTTP {upstream.status}.",
                    )

                response = web.StreamResponse(
                    status=200,
                    headers={
                        "Content-Type": "application/octet-stream",
                        "Cache-Control": "no-store",
                        "X-Accel-Buffering": "no",
                    },
                )
                await response.prepare(request)

                async for chunk in upstream.content.iter_any():
                    if stop_event.is_set() or not _is_enabled(self._state):
                        break
                    if not chunk:
                        continue
                    await response.write(chunk)

                return response
        except TimeoutError:
            if response is not None and response.prepared:
                return response
            return web.Response(status=504, text="Device stream timed out.")
        except (ConnectionResetError, ClientError):
            if response is not None and response.prepared:
                return response
            return web.Response(status=502, text="Device unreachable.")
        except asyncio.CancelledError:
            if stop_event.is_set() or not _is_enabled(self._state):
                if response is not None and response.prepared:
                    return response
                return web.Response(
                    status=503,
                    text=(
                        "Home Assistant is stopping."
                        if stop_event.is_set()
                        else "Elements preview is unavailable."
                    ),
                )
            raise
        finally:
            if task is not None:
                active_tasks.discard(task)


async def async_setup(hass: HomeAssistant, config: ConfigType) -> bool:
    """Set up optional YAML overrides for the Elements Preview integration."""
    if DOMAIN not in config:
        return True

    state = _get_state(hass)
    domain_cfg = config[DOMAIN] or {}
    state["overrides"] = dict(domain_cfg.get(CONF_DEVICES, {}))
    state["yaml_configured"] = True
    await _async_ensure_registered(hass, state)
    return True


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Set up Elements Preview from a UI config entry."""
    state = _get_state(hass)
    state["entry_configured"] = True
    await _async_ensure_registered(hass, state)
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Unload the Elements Preview config entry."""
    state = _get_state(hass)
    state["entry_configured"] = False
    if not _is_enabled(state):
        for task in list(state["active_tasks"]):
            task.cancel()
    return True


async def async_remove_entry(hass: HomeAssistant, entry: ConfigEntry) -> None:
    """Remove the Elements Preview config entry and its Lovelace resource."""
    state = _get_state(hass)
    if not state["yaml_configured"]:
        await _async_unregister_lovelace_resource(hass)
