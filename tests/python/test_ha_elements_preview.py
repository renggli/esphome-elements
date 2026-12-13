"""Unit tests for the Home Assistant elements_preview custom component."""

from __future__ import annotations

import asyncio
from dataclasses import dataclass, field
import importlib.util
import json
from pathlib import Path
import re
import sys
import types
import unittest
from unittest import mock

import voluptuous as vol

REPO_ROOT = Path(__file__).resolve().parents[2]
INTEGRATION_DIR = (
    REPO_ROOT / "homeassistant" / "custom_components" / "elements_preview"
)
MANIFEST_PATH = INTEGRATION_DIR / "manifest.json"
STRINGS_PATH = INTEGRATION_DIR / "strings.json"
TRANSLATIONS_EN_PATH = INTEGRATION_DIR / "translations" / "en.json"


class FakeClientError(Exception):
    """Stub aiohttp.ClientError."""


@dataclass
class FakeClientTimeout:
    """Stub aiohttp.ClientTimeout."""

    total: float | None = None
    connect: float | None = None
    sock_read: float | None = None


class FakeResponse:
    """Stub aiohttp.web.Response."""

    def __init__(
        self,
        *,
        status: int = 200,
        text: str = "",
        headers: dict[str, str] | None = None,
        json_data: object = None,
    ) -> None:
        self.status = status
        self.text = text
        self.headers = headers or {}
        self.json_data = json_data


class FakeStreamResponse:
    """Stub aiohttp.web.StreamResponse."""

    def __init__(
        self,
        *,
        status: int = 200,
        headers: dict[str, str] | None = None,
    ) -> None:
        self.status = status
        self.headers = headers or {}
        self.prepared = False
        self.chunks: list[bytes] = []

    async def prepare(self, _request: object) -> None:
        self.prepared = True

    async def write(self, chunk: bytes) -> None:
        self.chunks.append(chunk)


class FakeHomeAssistantView:
    """Stub HomeAssistantView."""

    url: str = ""
    name: str = ""
    requires_auth: bool = True

    def json(self, result: object, status_code: int = 200) -> FakeResponse:
        return FakeResponse(status=status_code, json_data=result)


@dataclass
class FakeStaticPathConfig:
    """Stub StaticPathConfig."""

    url_path: str
    path: str
    cache_headers: bool = True


@dataclass
class FakeConfigEntry:
    """Stub homeassistant.config_entries.ConfigEntry."""

    entry_id: str
    domain: str
    title: str = ""
    data: dict[str, object] = field(default_factory=dict)
    disabled_by: str | None = None


class FakeConfigFlow:
    """Stub homeassistant.config_entries.ConfigFlow."""

    domain: str | None = None

    def __init_subclass__(cls, domain: str | None = None, **kwargs: object) -> None:
        super().__init_subclass__(**kwargs)
        if domain is not None:
            cls.domain = domain

    def __init__(self, entries: list[FakeConfigEntry] | None = None) -> None:
        self._entries = entries or []

    def _async_current_entries(self) -> list[FakeConfigEntry]:
        return list(self._entries)

    def async_abort(self, *, reason: str) -> dict[str, object]:
        return {"type": "abort", "reason": reason}

    def async_create_entry(
        self, *, title: str, data: dict[str, object]
    ) -> dict[str, object]:
        return {"type": "create_entry", "title": title, "data": data}

    def async_show_form(self, *, step_id: str) -> dict[str, object]:
        return {"type": "form", "step_id": step_id}


class FakeConfigEntries:
    """Stub hass.config_entries registry."""

    def __init__(self, entries: list[FakeConfigEntry] | None = None) -> None:
        self.entries: list[FakeConfigEntry] = list(entries or [])

    def async_entries(self, domain: str | None = None) -> list[FakeConfigEntry]:
        if domain is None:
            return list(self.entries)
        return [entry for entry in self.entries if entry.domain == domain]


class FakeRequest:
    """Stub aiohttp.web.Request."""

    def __init__(self, query: dict[str, str] | None = None) -> None:
        self.query = query or {}


class FakeContent:
    """Stub upstream response content supporting iter_any()."""

    def __init__(self, items: list[object]) -> None:
        self._items = items
        self.iter_any_called = False

    async def iter_any(self):
        self.iter_any_called = True
        for item in self._items:
            if isinstance(item, BaseException):
                raise item
            if isinstance(item, asyncio.Future):
                yield await item
            else:
                yield item

    async def iter_chunked(self, _n: int):
        raise AssertionError("iter_chunked must not be used; use iter_any()")
        yield b""  # pragma: no cover


class FakeUpstreamResponse:
    """Stub aiohttp client response context manager."""

    def __init__(
        self,
        *,
        status: int = 200,
        text_body: str = "",
        chunks: list[object] | None = None,
        enter_error: BaseException | None = None,
    ) -> None:
        self.status = status
        self._text_body = text_body
        self.content = FakeContent(chunks or [])
        self._enter_error = enter_error
        self.closed = False

    async def text(self) -> str:
        return self._text_body

    async def __aenter__(self) -> FakeUpstreamResponse:
        if self._enter_error is not None:
            raise self._enter_error
        return self

    async def __aexit__(self, *_args: object) -> None:
        self.closed = True


class FakeSession:
    """Stub aiohttp ClientSession."""

    def __init__(self, factory) -> None:
        self._factory = factory
        self.calls: list[tuple[str, FakeClientTimeout]] = []

    def get(self, url: str, timeout: FakeClientTimeout) -> FakeUpstreamResponse:
        self.calls.append((url, timeout))
        return self._factory(url, timeout)


class FakeCoreState:
    """Stub homeassistant.core.CoreState."""

    starting = "starting"
    running = "running"


class FakeLovelaceResources:
    """Stub Lovelace ResourceStorageCollection."""

    def __init__(
        self,
        items: list[dict[str, str]] | None = None,
        *,
        loaded: bool = True,
    ) -> None:
        self.loaded = loaded
        self.load_calls = 0
        self._backing_items: list[dict[str, str]] = [
            dict(item) for item in (items or [])
        ]
        self._items: list[dict[str, str]] = (
            [dict(item) for item in self._backing_items] if loaded else []
        )
        self._next_id = len(self._backing_items) + 1

    async def async_load(self) -> None:
        self.load_calls += 1
        self.loaded = True
        self._items = [dict(item) for item in self._backing_items]

    def async_items(self) -> list[dict[str, str]]:
        return [dict(item) for item in self._items]

    async def async_create_item(self, data: dict[str, str]) -> dict[str, str]:
        if not self.loaded:
            raise AssertionError("async_create_item called before async_load")
        item = {
            "id": f"res_{self._next_id}",
            "url": data["url"],
            "type": data["res_type"],
        }
        self._next_id += 1
        self._items.append(item)
        self._backing_items = [dict(x) for x in self._items]
        return dict(item)

    async def async_update_item(
        self, item_id: str, updates: dict[str, str]
    ) -> dict[str, str]:
        if not self.loaded:
            raise AssertionError("async_update_item called before async_load")
        for item in self._items:
            if item["id"] == item_id:
                item["url"] = updates["url"]
                item["type"] = updates["res_type"]
                self._backing_items = [dict(x) for x in self._items]
                return dict(item)
        raise KeyError(item_id)

    async def async_delete_item(self, item_id: str) -> None:
        if not self.loaded:
            raise AssertionError("async_delete_item called before async_load")
        self._items = [item for item in self._items if item["id"] != item_id]
        self._backing_items = [dict(x) for x in self._items]


@dataclass
class FakeLovelaceData:
    """Stub hass.data['lovelace']."""

    resource_mode: str = "storage"
    resources: object = None


class FakeBus:
    """Stub Home Assistant event bus."""

    def __init__(self) -> None:
        self.listeners: dict[str, list[object]] = {}

    def async_listen_once(self, event_type: str, callback: object):
        self.listeners.setdefault(event_type, []).append(callback)
        return lambda: None

    def fire(self, event_type: str) -> None:
        for cb in self.listeners.pop(event_type, []):
            cb(types.SimpleNamespace(event_type=event_type))

    async def async_fire(self, event_type: str) -> None:
        for cb in self.listeners.pop(event_type, []):
            res = cb(types.SimpleNamespace(event_type=event_type))
            if asyncio.iscoroutine(res):
                await res


class FakeHttp:
    """Stub Home Assistant HTTP component."""

    def __init__(self) -> None:
        self.static_paths: list[FakeStaticPathConfig] = []
        self.views: list[FakeHomeAssistantView] = []

    async def async_register_static_paths(
        self, configs: list[FakeStaticPathConfig]
    ) -> None:
        self.static_paths.extend(configs)

    def register_view(self, view: FakeHomeAssistantView) -> None:
        self.views.append(view)


class FakeHass:
    """Stub HomeAssistant instance."""

    def __init__(
        self,
        session: FakeSession | None = None,
        entries: list[FakeConfigEntry] | None = None,
        state: str = FakeCoreState.running,
    ) -> None:
        self.http = FakeHttp()
        self.bus = FakeBus()
        self.data: dict[str, object] = {}
        self.config_entries = FakeConfigEntries(entries)
        self.session = session
        self.state = state
        self.extra_js_urls: list[str] = []


def _slug(value: object) -> str:
    if not isinstance(value, str) or not re.fullmatch(r"[a-z0-9_]+", value):
        raise vol.Invalid(f"invalid slug {value!r}")
    return value


def _string(value: object) -> str:
    if value is None or isinstance(value, (dict, list, bool)):
        raise vol.Invalid(f"invalid string {value!r}")
    return str(value)


def _slugify(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", str(text).lower()).strip("_")


def load_elements_preview():
    """Load elements_preview package with scoped aiohttp/homeassistant stubs."""
    aiohttp_mod = types.ModuleType("aiohttp")
    aiohttp_web_mod = types.ModuleType("aiohttp.web")
    aiohttp_web_mod.Request = FakeRequest
    aiohttp_web_mod.Response = FakeResponse
    aiohttp_web_mod.StreamResponse = FakeStreamResponse
    aiohttp_mod.ClientError = FakeClientError
    aiohttp_mod.ClientTimeout = FakeClientTimeout
    aiohttp_mod.web = aiohttp_web_mod

    ha_mod = types.ModuleType("homeassistant")
    ha_comp_mod = types.ModuleType("homeassistant.components")
    ha_frontend_mod = types.ModuleType("homeassistant.components.frontend")
    ha_frontend_mod.add_extra_js_url = (
        lambda hass, url: hass.extra_js_urls.append(url)
    )
    ha_http_mod = types.ModuleType("homeassistant.components.http")
    ha_http_mod.HomeAssistantView = FakeHomeAssistantView
    ha_http_mod.StaticPathConfig = FakeStaticPathConfig
    ha_ce_mod = types.ModuleType("homeassistant.config_entries")
    ha_ce_mod.ConfigEntry = FakeConfigEntry
    ha_ce_mod.ConfigFlow = FakeConfigFlow
    ha_ce_mod.ConfigFlowResult = dict
    ha_const_mod = types.ModuleType("homeassistant.const")
    ha_const_mod.EVENT_HOMEASSISTANT_STARTED = "homeassistant_started"
    ha_const_mod.EVENT_HOMEASSISTANT_STOP = "homeassistant_stop"
    ha_core_mod = types.ModuleType("homeassistant.core")
    ha_core_mod.CoreState = FakeCoreState
    ha_core_mod.Event = object
    ha_core_mod.HomeAssistant = FakeHass
    ha_helpers_mod = types.ModuleType("homeassistant.helpers")
    ha_cv_mod = types.ModuleType("homeassistant.helpers.config_validation")
    ha_cv_mod.string = _string
    ha_cv_mod.slug = _slug
    ha_aiohttp_mod = types.ModuleType("homeassistant.helpers.aiohttp_client")
    ha_aiohttp_mod.async_get_clientsession = lambda hass: hass.session
    ha_typing_mod = types.ModuleType("homeassistant.helpers.typing")
    ha_typing_mod.ConfigType = dict
    ha_util_mod = types.ModuleType("homeassistant.util")
    ha_util_mod.slugify = _slugify

    stubs: dict[str, types.ModuleType] = {
        "aiohttp": aiohttp_mod,
        "aiohttp.web": aiohttp_web_mod,
        "homeassistant": ha_mod,
        "homeassistant.components": ha_comp_mod,
        "homeassistant.components.frontend": ha_frontend_mod,
        "homeassistant.components.http": ha_http_mod,
        "homeassistant.config_entries": ha_ce_mod,
        "homeassistant.const": ha_const_mod,
        "homeassistant.core": ha_core_mod,
        "homeassistant.helpers": ha_helpers_mod,
        "homeassistant.helpers.config_validation": ha_cv_mod,
        "homeassistant.helpers.aiohttp_client": ha_aiohttp_mod,
        "homeassistant.helpers.typing": ha_typing_mod,
        "homeassistant.util": ha_util_mod,
    }

    pkg_name = "elements_preview"
    with mock.patch.dict(sys.modules, stubs):
        const_spec = importlib.util.spec_from_file_location(
            f"{pkg_name}.const", INTEGRATION_DIR / "const.py"
        )
        assert const_spec is not None and const_spec.loader is not None
        const_mod = importlib.util.module_from_spec(const_spec)

        pkg_spec = importlib.util.spec_from_file_location(
            pkg_name,
            INTEGRATION_DIR / "__init__.py",
            submodule_search_locations=[str(INTEGRATION_DIR)],
        )
        assert pkg_spec is not None and pkg_spec.loader is not None
        pkg_mod = importlib.util.module_from_spec(pkg_spec)

        flow_spec = importlib.util.spec_from_file_location(
            f"{pkg_name}.config_flow", INTEGRATION_DIR / "config_flow.py"
        )
        assert flow_spec is not None and flow_spec.loader is not None
        flow_mod = importlib.util.module_from_spec(flow_spec)

        stubs[pkg_name] = pkg_mod
        stubs[f"{pkg_name}.const"] = const_mod
        stubs[f"{pkg_name}.config_flow"] = flow_mod
        sys.modules[pkg_name] = pkg_mod
        sys.modules[f"{pkg_name}.const"] = const_mod
        sys.modules[f"{pkg_name}.config_flow"] = flow_mod

        const_spec.loader.exec_module(const_mod)
        pkg_spec.loader.exec_module(pkg_mod)
        flow_spec.loader.exec_module(flow_mod)

    return pkg_mod, flow_mod, stubs


class HaElementsPreviewTests(unittest.TestCase):
    """Tests for homeassistant/custom_components/elements_preview."""

    def test_manifest_and_localization_json_valid(self):
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
        self.assertEqual(manifest["domain"], "elements_preview")
        self.assertEqual(manifest["name"], "ESPHome Elements Preview")
        const_text = (INTEGRATION_DIR / "const.py").read_text(encoding="utf-8")
        self.assertRegex(manifest["version"], r"^\d+\.\d+\.\d+$")
        self.assertIn(f'VERSION = "{manifest["version"]}"', const_text)
        self.assertEqual(manifest["dependencies"], ["http", "frontend"])
        self.assertEqual(manifest["after_dependencies"], ["esphome", "lovelace"])
        self.assertTrue(manifest["config_flow"])
        self.assertTrue(manifest["single_config_entry"])
        self.assertEqual(manifest["iot_class"], "local_push")

        strings = json.loads(STRINGS_PATH.read_text(encoding="utf-8"))
        en = json.loads(TRANSLATIONS_EN_PATH.read_text(encoding="utf-8"))
        self.assertEqual(strings, en)
        self.assertIn("user", strings["config"]["step"])
        self.assertIn("single_instance_allowed", strings["config"]["abort"])

    def test_config_flow(self):
        pkg, flow_mod, _ = load_elements_preview()
        self.assertEqual(flow_mod.ElementsPreviewConfigFlow.domain, pkg.DOMAIN)

        flow = flow_mod.ElementsPreviewConfigFlow()
        step_form = asyncio.run(flow.async_step_user(None))
        self.assertEqual(step_form, {"type": "form", "step_id": "user"})

        created = asyncio.run(flow.async_step_user({}))
        self.assertEqual(
            created,
            {
                "type": "create_entry",
                "title": "ESPHome Elements Preview",
                "data": {},
            },
        )

        existing = FakeConfigEntry(entry_id="1", domain=pkg.DOMAIN)
        flow_dup = flow_mod.ElementsPreviewConfigFlow(entries=[existing])
        aborted = asyncio.run(flow_dup.async_step_user(None))
        self.assertEqual(
            aborted, {"type": "abort", "reason": "single_instance_allowed"}
        )

    def test_url_host_validation_and_config_schema(self):
        mod, _, _ = load_elements_preview()

        self.assertEqual(
            mod.normalize_device_url("  http://192.168.1.50/  "),
            "http://192.168.1.50",
        )
        self.assertEqual(
            mod.normalize_device_url("https://elements.local:8443/sub/"),
            "https://elements.local:8443/sub",
        )
        self.assertEqual(
            mod.host_to_device_url("192.168.1.50"), "http://192.168.1.50"
        )
        self.assertEqual(
            mod.host_to_device_url("fe80::1"), "http://[fe80::1]"
        )

        for bad in [
            "ftp://192.168.1.50",
            "http:///no-host",
            "http://192.168.1.50?fps=10",
            "http://192.168.1.50#frag",
            "http://user:pass@192.168.1.50",
            "http://@192.168.1.50",
            123,
        ]:
            with self.assertRaises(vol.Invalid, msg=f"expected failure for {bad!r}"):
                mod.normalize_device_url(bad)

        for bad_host in ["", "   ", "host/path", "user@host", "host?x=1"]:
            with self.assertRaises(vol.Invalid):
                mod.host_to_device_url(bad_host)

        self.assertEqual(mod.CONFIG_SCHEMA({"elements_preview": None})["elements_preview"], None)
        self.assertEqual(mod.CONFIG_SCHEMA({"elements_preview": {}})["elements_preview"], {"devices": {}})

        validated = mod.CONFIG_SCHEMA(
            {
                "elements_preview": {
                    "devices": {
                        "elements": "http://192.168.1.50/",
                        "living-room-screen": "http://screen.local",
                        "kitchen_clock": "http://clock.local:8080/",
                    }
                },
                "other_integration": {"x": 1},
            }
        )
        self.assertEqual(
            validated["elements_preview"]["devices"],
            {
                "elements": "http://192.168.1.50",
                "living-room-screen": "http://screen.local",
                "kitchen_clock": "http://clock.local:8080",
            },
        )

        for bad_key in ["Bad-Slug", "foo/bar", "bad slug"]:
            with self.assertRaises(vol.Invalid):
                mod.CONFIG_SCHEMA(
                    {"elements_preview": {"devices": {bad_key: "http://1.2.3.4"}}}
                )

    def test_parse_fps(self):
        mod, _, _ = load_elements_preview()

        self.assertEqual(mod.parse_fps(None), mod.DEFAULT_FPS)
        self.assertEqual(mod.parse_fps("1"), 1)
        self.assertEqual(mod.parse_fps("25"), 25)
        self.assertEqual(mod.parse_fps("50"), 50)

        for bad in ["", " ", "0", "51", "-5", "+10", "1.5", "abc", "25 ", True]:
            with self.assertRaises(ValueError, msg=f"expected failure for {bad!r}"):
                mod.parse_fps(bad)

    def test_dynamic_esphome_discovery_and_overrides(self):
        mod, _, stubs = load_elements_preview()
        with mock.patch.dict(sys.modules, stubs):
            esphome_entries = [
                FakeConfigEntry(
                    entry_id="esphome:8RMP",
                    domain="esphome",
                    title="Elements",
                    data={"device_name": "elements", "host": "192.168.1.50"},
                ),
                FakeConfigEntry(
                    entry_id="esphome:SCRN",
                    domain="esphome",
                    title="Living Room Screen",
                    data={
                        "device_name": "living-room-screen",
                        "host": "living-room-screen.local",
                    },
                ),
                FakeConfigEntry(
                    entry_id="esphome:IPV6",
                    domain="esphome",
                    title="Hallway Clock",
                    data={"device_name": "hallway_clock", "host": "fe80::42"},
                ),
                FakeConfigEntry(
                    entry_id="esphome:OFF",
                    domain="esphome",
                    title="Disabled Display",
                    data={"device_name": "disabled_disp", "host": "192.168.1.99"},
                    disabled_by="user",
                ),
                FakeConfigEntry(
                    entry_id="sun:491X",
                    domain="sun",
                    title="Sun",
                    data={},
                ),
            ]
            hass = FakeHass(entries=esphome_entries)
            preview_entry = FakeConfigEntry(
                entry_id="ep1", domain=mod.DOMAIN, title="ESPHome Elements Preview"
            )
            self.assertTrue(asyncio.run(mod.async_setup_entry(hass, preview_entry)))
            self.assertEqual(len(hass.http.static_paths), 1)
            self.assertEqual(len(hass.http.views), 2)
            for view in hass.http.views:
                self.assertTrue(view.requires_auth)

            devices_view = hass.http.views[0]
            resp = asyncio.run(devices_view.get(FakeRequest()))
            self.assertEqual(
                resp.json_data,
                {"devices": ["elements", "living-room-screen", "hallway_clock"]},
            )

            # Aliases resolve: device_name, slugify(device_name), slugify(title), entry_id
            self.assertEqual(
                mod.resolve_device_url(hass, "elements", {}),
                "http://192.168.1.50",
            )
            self.assertEqual(
                mod.resolve_device_url(hass, "living-room-screen", {}),
                "http://living-room-screen.local",
            )
            self.assertEqual(
                mod.resolve_device_url(hass, "living_room_screen", {}),
                "http://living-room-screen.local",
            )
            self.assertEqual(
                mod.resolve_device_url(hass, "esphome:SCRN", {}),
                "http://living-room-screen.local",
            )
            self.assertEqual(
                mod.resolve_device_url(hass, "hallway_clock", {}),
                "http://[fe80::42]",
            )
            self.assertIsNone(mod.resolve_device_url(hass, "disabled_disp", {}))

            # Newly added ESPHome entry is picked up dynamically without reload
            hass.config_entries.entries.append(
                FakeConfigEntry(
                    entry_id="esphome:NEW",
                    domain="esphome",
                    title="Desk Matrix",
                    data={"device_name": "desk-matrix", "host": "192.168.1.77"},
                )
            )
            resp2 = asyncio.run(devices_view.get(FakeRequest()))
            self.assertIn("desk-matrix", resp2.json_data["devices"])
            self.assertEqual(
                mod.resolve_device_url(hass, "desk-matrix", {}),
                "http://192.168.1.77",
            )

            # Optional YAML override takes precedence and avoids duplicate registration
            cfg = mod.CONFIG_SCHEMA(
                {
                    "elements_preview": {
                        "devices": {
                            "elements": "http://192.168.1.50:8080/",
                            "custom_matrix": "http://192.168.1.88/",
                        }
                    }
                }
            )
            self.assertTrue(asyncio.run(mod.async_setup(hass, cfg)))
            self.assertEqual(len(hass.http.static_paths), 1)
            self.assertEqual(len(hass.extra_js_urls), 1)
            self.assertEqual(len(hass.http.views), 2)
            overrides = hass.data[mod.DOMAIN]["overrides"]
            self.assertEqual(
                mod.resolve_device_url(hass, "elements", overrides),
                "http://192.168.1.50:8080",
            )
            self.assertEqual(
                mod.resolve_device_url(hass, "custom_matrix", overrides),
                "http://192.168.1.88",
            )
            resp3 = asyncio.run(devices_view.get(FakeRequest()))
            self.assertIn("custom_matrix", resp3.json_data["devices"])

    def test_unload_and_stream_view_success_and_error_paths(self):
        mod, _, stubs = load_elements_preview()

        async def run_cases():
            esphome_entries = [
                FakeConfigEntry(
                    entry_id="esphome:8RMP",
                    domain="esphome",
                    title="Elements",
                    data={"device_name": "elements", "host": "192.168.1.50"},
                )
            ]
            upstream_ok = FakeUpstreamResponse(
                status=200, chunks=[b"pkt1", b"", b"pkt2"]
            )
            session = FakeSession(lambda _url, _timeout: upstream_ok)
            hass = FakeHass(session=session, entries=esphome_entries)
            entry = FakeConfigEntry(entry_id="ep1", domain=mod.DOMAIN)
            await mod.async_setup_entry(hass, entry)
            # Re-setup does not duplicate views or static paths
            await mod.async_setup_entry(hass, entry)
            self.assertEqual(len(hass.http.static_paths), 1)
            self.assertEqual(len(hass.http.views), 2)

            devices_view, stream_view = hass.http.views

            # 1. Successful immediate streaming via iter_any()
            resp = await stream_view.get(FakeRequest({"fps": "30"}), "elements")
            self.assertIsInstance(resp, FakeStreamResponse)
            self.assertTrue(resp.prepared)
            self.assertEqual(resp.headers["Content-Type"], "application/octet-stream")
            self.assertEqual(resp.headers["Cache-Control"], "no-store")
            self.assertEqual(resp.headers["X-Accel-Buffering"], "no")
            self.assertEqual(resp.chunks, [b"pkt1", b"pkt2"])
            self.assertTrue(upstream_ok.content.iter_any_called)
            self.assertTrue(upstream_ok.closed)
            self.assertEqual(session.calls[0][0], "http://192.168.1.50/stream?fps=30")

            # 2. Unknown device -> 404, invalid fps -> 400
            r404 = await stream_view.get(FakeRequest(), "missing")
            self.assertEqual(r404.status, 404)
            r400 = await stream_view.get(FakeRequest({"fps": "99"}), "elements")
            self.assertEqual(r400.status, 400)

            # 3. Upstream non-200 status (e.g., 503 Too many preview streams.)
            hass.session = FakeSession(
                lambda _u, _t: FakeUpstreamResponse(
                    status=503, text_body="Too many preview streams."
                )
            )
            r503 = await stream_view.get(FakeRequest(), "elements")
            self.assertEqual(r503.status, 503)
            self.assertEqual(r503.text, "Too many preview streams.")

            # 4. Upstream connect TimeoutError -> 504, ClientError -> 502
            hass.session = FakeSession(
                lambda _u, _t: FakeUpstreamResponse(enter_error=TimeoutError())
            )
            r504 = await stream_view.get(FakeRequest(), "elements")
            self.assertEqual(r504.status, 504)

            hass.session = FakeSession(
                lambda _u, _t: FakeUpstreamResponse(enter_error=FakeClientError())
            )
            r502 = await stream_view.get(FakeRequest(), "elements")
            self.assertEqual(r502.status, 502)

            # 5. Mid-stream ConnectionResetError returns prepared response cleanly
            hass.session = FakeSession(
                lambda _u, _t: FakeUpstreamResponse(
                    status=200, chunks=[b"first", ConnectionResetError()]
                )
            )
            r_reset = await stream_view.get(FakeRequest(), "elements")
            self.assertIsInstance(r_reset, FakeStreamResponse)
            self.assertTrue(r_reset.prepared)
            self.assertEqual(r_reset.chunks, [b"first"])

            # 6. Unload cancels active stream and marks views 503 until re-enabled
            loop = asyncio.get_running_loop()
            blocker_unload = loop.create_future()
            hass.session = FakeSession(
                lambda _u, _t: FakeUpstreamResponse(
                    status=200, chunks=[b"chunk", blocker_unload]
                )
            )
            unload_task = asyncio.create_task(
                stream_view.get(FakeRequest(), "elements")
            )
            await asyncio.sleep(0)
            await asyncio.sleep(0)
            self.assertTrue(await mod.async_unload_entry(hass, entry))
            r_unloaded = await unload_task
            self.assertIsInstance(r_unloaded, FakeStreamResponse)
            self.assertEqual(r_unloaded.chunks, [b"chunk"])
            self.assertEqual((await devices_view.get(FakeRequest())).status, 503)
            self.assertEqual((await stream_view.get(FakeRequest(), "elements")).status, 503)

            # Re-enable and verify EVENT_HOMEASSISTANT_STOP cancels active streams
            await mod.async_setup_entry(hass, entry)
            blocker_stop = loop.create_future()
            hass.session = FakeSession(
                lambda _u, _t: FakeUpstreamResponse(
                    status=200, chunks=[b"hello", blocker_stop]
                )
            )
            task = asyncio.create_task(stream_view.get(FakeRequest(), "elements"))
            await asyncio.sleep(0)
            await asyncio.sleep(0)
            hass.bus.fire("homeassistant_stop")
            r_stop = await task
            self.assertIsInstance(r_stop, FakeStreamResponse)
            self.assertTrue(r_stop.prepared)
            self.assertEqual(r_stop.chunks, [b"hello"])

            r_after_stop = await stream_view.get(FakeRequest(), "elements")
            self.assertEqual(r_after_stop.status, 503)

        with mock.patch.dict(sys.modules, stubs):
            asyncio.run(run_cases())

    def test_lovelace_resource_registration_lifecycle(self):
        mod, _, stubs = load_elements_preview()

        async def run_cases():
            # 1. Running state + lazy storage collection loads first and preserves existing items
            existing_user = {
                "id": "user_1",
                "url": "/local/other-card.js",
                "type": "module",
            }
            resources = FakeLovelaceResources([existing_user], loaded=False)
            hass = FakeHass(state=FakeCoreState.running)
            hass.data["lovelace"] = FakeLovelaceData(
                resource_mode="storage", resources=resources
            )
            entry = FakeConfigEntry(entry_id="ep1", domain=mod.DOMAIN)

            self.assertTrue(await mod.async_setup_entry(hass, entry))
            self.assertEqual(resources.load_calls, 1)
            self.assertEqual(hass.extra_js_urls, [])
            items = resources.async_items()
            self.assertEqual(len(items), 2)
            self.assertEqual(items[0], existing_user)
            self.assertEqual(items[1]["url"], mod.CARD_URL)
            self.assertEqual(items[1]["type"], "module")

            # 2. Removing entry deletes only elements_preview resource
            await mod.async_remove_entry(hass, entry)
            self.assertEqual(resources.async_items(), [existing_user])

            # 3. Existing older version is updated in place without duplication
            stale_resources = FakeLovelaceResources(
                [
                    existing_user,
                    {
                        "id": "ep_old",
                        "url": "/elements_preview/elements-preview-card.js?v=1.0.0",
                        "type": "module",
                    },
                ],
                loaded=True,
            )
            hass_upgrade = FakeHass(state=FakeCoreState.running)
            hass_upgrade.data["lovelace"] = FakeLovelaceData(
                resource_mode="storage", resources=stale_resources
            )
            self.assertTrue(await mod.async_setup_entry(hass_upgrade, entry))
            upgraded = stale_resources.async_items()
            self.assertEqual(len(upgraded), 2)
            self.assertEqual(upgraded[1]["id"], "ep_old")
            self.assertEqual(upgraded[1]["url"], mod.CARD_URL)

            # 4. Startup deferral when hass is starting registers on EVENT_HOMEASSISTANT_STARTED
            boot_resources = FakeLovelaceResources([existing_user], loaded=False)
            hass_boot = FakeHass(state=FakeCoreState.starting)
            hass_boot.data["lovelace"] = FakeLovelaceData(
                resource_mode="storage", resources=boot_resources
            )
            self.assertTrue(await mod.async_setup_entry(hass_boot, entry))
            self.assertEqual(hass_boot.extra_js_urls, [])
            self.assertIn("homeassistant_started", hass_boot.bus.listeners)
            self.assertEqual(boot_resources.load_calls, 0)

            await hass_boot.bus.async_fire("homeassistant_started")
            self.assertEqual(boot_resources.load_calls, 1)
            self.assertEqual(hass_boot.extra_js_urls, [])
            self.assertEqual(len(boot_resources.async_items()), 2)
            self.assertEqual(boot_resources.async_items()[1]["url"], mod.CARD_URL)

            # 5. YAML-mode Lovelace falls back cleanly to add_extra_js_url
            hass_yaml = FakeHass(state=FakeCoreState.running)
            hass_yaml.data["lovelace"] = FakeLovelaceData(
                resource_mode="yaml", resources=object()
            )
            self.assertTrue(await mod.async_setup_entry(hass_yaml, entry))
            self.assertEqual(hass_yaml.extra_js_urls, [mod.CARD_URL])
            await mod.async_remove_entry(hass_yaml, entry)

            hass_yaml_boot = FakeHass(state=FakeCoreState.starting)
            hass_yaml_boot.data["lovelace"] = FakeLovelaceData(
                resource_mode="yaml", resources=object()
            )
            self.assertTrue(await mod.async_setup_entry(hass_yaml_boot, entry))
            self.assertEqual(hass_yaml_boot.extra_js_urls, [])
            await hass_yaml_boot.bus.async_fire("homeassistant_started")
            self.assertEqual(hass_yaml_boot.extra_js_urls, [mod.CARD_URL])

        with mock.patch.dict(sys.modules, stubs):
            asyncio.run(run_cases())


if __name__ == "__main__":
    unittest.main()
