"""Tests for Markdown documentation accuracy, sync, links, previews, and YAML examples."""

from __future__ import annotations

import io
import os
from pathlib import Path
import re
import sys
import unittest

PROJECT_ROOT = Path(__file__).resolve().parents[2]
BIN_DIR = PROJECT_ROOT / "bin"
DOCS_DIR = PROJECT_ROOT / "docs"
IMAGES_DIR = DOCS_DIR / "images"
if str(BIN_DIR) not in sys.path:
    sys.path.insert(0, str(BIN_DIR))

from esphome import const as ec
from esphome import yaml_util
from PIL import Image, ImageSequence
from esphome.components import (
    binary_sensor,
    display,
    font as esphome_font,
    image,
    light,
    logger,
    number,
    sensor,
    text,
    text_sensor,
    time as esphome_time,
)
import esphome.core

import doc_metadata  # noqa: E402
import export_previews  # noqa: E402
import generate_docs  # noqa: E402
from elements import (  # noqa: E402
    binding,
    color,
    component,
    element_registry,
    font as elements_font,
    icon_element,
    select_element,
    smoothing,
)
from test_helpers import register_var, reset_core  # noqa: E402


def _all_markdown_files() -> list[Path]:
    files = [PROJECT_ROOT / "README.md"]
    if DOCS_DIR.is_dir():
        files.extend(sorted(DOCS_DIR.rglob("*.md")))
    return [f for f in files if f.is_file()]


def _strip_fenced_and_inline_code(text: str) -> str:
    """Replace fenced code blocks and inline code spans with spaces while preserving line count."""
    lines = text.splitlines(keepends=True)
    out: list[str] = []
    in_fence = False
    fence_char = ""
    fence_len = 0
    for line in lines:
        stripped = line.lstrip()
        m = re.match(r"^(`{3,}|~{3,})", stripped)
        if not in_fence and m:
            in_fence = True
            fence_char = m.group(1)[0]
            fence_len = len(m.group(1))
            out.append("\n")
            continue
        if in_fence:
            if re.match(rf"^{re.escape(fence_char)}{{{fence_len},}}\s*$", stripped):
                in_fence = False
            out.append("\n")
            continue
        cleaned = re.sub(r"`+[^`]*?`+", "", line)
        out.append(cleaned)
    return "".join(out)


def _github_heading_slugs_raw(md_text: str) -> set[str]:
    """Compute GitHub-style anchor slugs preserving inline code text inside headings."""
    seen: dict[str, int] = {}
    slugs: set[str] = set()
    in_fence = False
    fence_char = ""
    fence_len = 0
    for line in md_text.splitlines():
        stripped = line.lstrip()
        fm = re.match(r"^(`{3,}|~{3,})", stripped)
        if not in_fence and fm:
            in_fence = True
            fence_char = fm.group(1)[0]
            fence_len = len(fm.group(1))
            continue
        if in_fence:
            if re.match(rf"^{re.escape(fence_char)}{{{fence_len},}}\s*$", stripped):
                in_fence = False
            continue
        m = re.match(r"^\s{0,3}#{1,6}\s+(.*?)\s*#*\s*$", line)
        if not m:
            continue
        heading = m.group(1)
        # Preserve content inside backtick code spans (e.g., `RAMBuffer<T>`),
        # while stripping HTML tags outside inline code.
        parts = re.split(r"(`+[^`]*?`+)", heading)
        for idx, part in enumerate(parts):
            if idx % 2 == 0:
                parts[idx] = re.sub(r"</?[a-zA-Z][^>]*>", "", part)
        heading = "".join(parts)
        heading = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", heading)
        heading = heading.replace("`", "")
        slug = heading.strip().lower()
        slug = re.sub(r"[^\w\s-]", "", slug, flags=re.UNICODE)
        slug = slug.replace(" ", "-")
        count = seen.get(slug, 0)
        seen[slug] = count + 1
        slugs.add(slug if count == 0 else f"{slug}-{count}")
    return slugs


def _extract_yaml_blocks(md_text: str) -> list[tuple[int, str, str]]:
    """Return list of (start_line, info_string, yaml_body) for fenced yaml blocks."""
    blocks: list[tuple[int, str, str]] = []
    lines = md_text.splitlines()
    i = 0
    while i < len(lines):
        m = re.match(r"^\s*(`{3,}|~{3,})\s*(.*)$", lines[i])
        if not m:
            i += 1
            continue
        fence = m.group(1)
        info = m.group(2).strip()
        start_line = i + 1
        i += 1
        body_lines: list[str] = []
        close_re = re.compile(rf"^\s*{re.escape(fence[0])}{{{len(fence)},}}\s*$")
        while i < len(lines) and not close_re.match(lines[i]):
            body_lines.append(lines[i])
            i += 1
        i += 1
        if info == "yaml" or info.startswith("yaml "):
            blocks.append((start_line, info, "\n".join(body_lines)))
    return blocks


def _register_doc_mock_ids() -> None:
    """Register common ESPHome IDs referenced across documentation YAML snippets."""
    class _MockLightOutput:
        pass

    register_var("my_sensor", sensor.Sensor)
    register_var("temp", sensor.Sensor)
    register_var("humidity", sensor.Sensor)
    register_var("cpu_temp", sensor.Sensor)
    register_var("power_w", sensor.Sensor)
    register_var("door_sensor", binary_sensor.BinarySensor)
    register_var("alert_active", binary_sensor.BinarySensor)
    register_var("night_mode", binary_sensor.BinarySensor)
    register_var("motion", binary_sensor.BinarySensor)
    register_var("system_ready", binary_sensor.BinarySensor)
    register_var("target_brightness", number.Number)
    register_var("volume", number.Number)
    register_var("weather_entity", text_sensor.TextSensor)
    register_var("status_text", text_sensor.TextSensor)
    register_var("custom_msg", text.Text)
    register_var("current_time", esphome_time.RealTimeClock)
    register_var("homeassistant_time", esphome_time.RealTimeClock)
    register_var("my_font", esphome_font.Font)
    register_var("pixel_font", esphome_font.Font)
    register_var("ui_font", elements_font.SdfFont)
    register_var("title_font", elements_font.SdfFont)
    register_var("body_font", elements_font.SdfFont)
    register_var("my_sdf_font", elements_font.SdfFont)
    register_var("wifi_icon", icon_element.SdfIcon)
    register_var("sun_icon", icon_element.SdfIcon)
    register_var("star_icon", icon_element.SdfIcon)
    register_var("alert_icon", icon_element.SdfIcon)
    register_var("my_icon", icon_element.SdfIcon)
    register_var("home_icon", icon_element.SdfIcon)
    register_var("logo_img", image.Image_)
    register_var("my_image", image.Image_)
    register_var("temp_colors", binding.ColorMap)
    register_var("heat_map", binding.ColorMap)
    register_var("status_colors", binding.ColorMap)
    register_var("matrix_light", light.AddressableLightState)
    register_var("led_light", light.AddressableLightState)
    register_var("led_matrix", light.AddressableLightState)
    register_var("my_display", display.Display)
    register_var("lcd_display", display.Display)
    register_var("main_display", component.ElementComponent)
    register_var("my_elements", component.ElementComponent)
    register_var("main_screens", select_element.SelectElement)
    register_var("screens", select_element.SelectElement)
    register_var("carousel", select_element.SelectElement)
    register_var("clock_page", select_element.SelectElement)
    register_var("idle_random", select_element.RandomElement)
    register_var("my_element", select_element.SelectElement)
    register_var("my_alert", select_element.SelectElement)
    register_var("clock_screen", select_element.SelectElement)
    register_var("weather_screen", select_element.SelectElement)
    _ = (_MockLightOutput, logger)


def _validate_yaml_snippet(data: object, rel_path: str, line_no: int) -> None:
    """Validate parsed YAML data from a doc example against Elements schemas."""
    if isinstance(data, list):
        for item in data:
            element_registry.TYPED_ELEMENT_SCHEMA(item)
        return

    if not isinstance(data, dict):
        raise AssertionError(f"{rel_path}:{line_no}: expected mapping or list in yaml block")

    if "type" in data:
        element_registry.TYPED_ELEMENT_SCHEMA(data)
        return

    if "elements" in data and isinstance(data["elements"], dict):
        component.ELEMENT_COMPONENT_SCHEMA(data["elements"])
        return

    if "elements" in data and isinstance(data["elements"], list):
        # Could be top-level `elements:` list OR standalone component keys
        first = data["elements"][0] if data["elements"] else {}
        if isinstance(first, dict) and (
            "light" in first or "display" in first or "elements" in first or "sdf_fonts" in first
        ):
            for entry in data["elements"]:
                component.ELEMENT_COMPONENT_SCHEMA(entry)
        else:
            component.ELEMENT_COMPONENT_SCHEMA(data)
        return

    if "sdf_fonts" in data:
        for item in data["sdf_fonts"]:
            elements_font.SDF_FONT_SCHEMA(item)
        return

    if "sdf_icons" in data:
        for item in data["sdf_icons"]:
            icon_element.SDF_ICON_SCHEMA(item)
        return

    if "color_maps" in data:
        for item in data["color_maps"]:
            binding.COLOR_MAP_SCHEMA(item)
        return

    keys = set(data.keys())
    if keys == {"color_scheme"}:
        color.COLOR_SCHEME_SCHEMA(data["color_scheme"])
        return
    if keys == {"when"}:
        binding.CONDITION_SCHEMA(data["when"])
        return
    if keys == {"pixel_map"}:
        component.PIXEL_MAP_SCHEMA(data["pixel_map"])
        return
    if keys == {"smoothing"}:
        smoothing.SMOOTHING_SCHEMA(data["smoothing"])
        return
    if "light" in data or "display" in data:
        component.ELEMENT_COMPONENT_SCHEMA(data)
        return

    raise AssertionError(
        f"{rel_path}:{line_no}: unrecognized YAML snippet keys {sorted(keys)}; "
        "either provide a complete schema root (`type:`, `elements:`, etc.) or mark as `yaml no-validate`."
    )


class TestDocs(unittest.TestCase):
    def test_every_element_has_doc(self):
        schema_cache = generate_docs.verify_ownership_and_schemas()
        registry = element_registry._ELEMENT_REGISTRY
        documented_types: set[str] = set()
        for spec in doc_metadata.ELEMENT_DOCS:
            doc_file = DOCS_DIR / spec.doc_path
            self.assertTrue(doc_file.is_file(), f"Missing element doc: {spec.doc_path}")
            documented_types.update(spec.yaml_types)
        for _gid, _title, items in doc_metadata.ANIMATION_GROUPS:
            for anim_type, _img_key, _desc in items:
                documented_types.add(anim_type)

        self.assertEqual(
            set(registry.keys()),
            documented_types,
            "Mismatch between element registry and doc metadata",
        )
        self.assertTrue(schema_cache)

    def test_generated_blocks_in_sync(self):
        diffs = generate_docs.run_sync(check=True)
        if diffs:
            details = "\n".join(f"--- {path} ---\n{diff}" for path, diff in diffs)
            self.fail(
                "Generated documentation blocks are out of sync. Run `./bin/generate_docs.py`:\n"
                + details
            )

    def test_markdown_links_and_anchors(self):
        md_files = _all_markdown_files()
        slug_cache = {f: _github_heading_slugs_raw(f.read_text(encoding="utf-8")) for f in md_files}
        link_re = re.compile(r"!?\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")
        img_src_re = re.compile(r'<img\b[^>]*\bsrc=["\']([^"\']+)["\']', re.IGNORECASE)

        errors: list[str] = []
        for md_file in md_files:
            rel_file = md_file.relative_to(PROJECT_ROOT).as_posix()
            stripped = _strip_fenced_and_inline_code(md_file.read_text(encoding="utf-8"))

            for idx, line in enumerate(stripped.splitlines(), start=1):
                for target in [m.group(1) for m in link_re.finditer(line)] + [
                    m.group(1) for m in img_src_re.finditer(line)
                ]:
                    if target.startswith(("http://", "https://", "mailto:", "tel:")):
                        continue
                    path_part, _, anchor = target.partition("#")
                    if not path_part:
                        target_file = md_file
                    else:
                        target_file = (md_file.parent / path_part).resolve()

                    if not target_file.exists():
                        errors.append(f"{rel_file}:{idx}: broken link target '{target}'")
                        continue
                    if target_file.suffix.lower() in {".webp", ".png", ".gif", ".jpg", ".jpeg"}:
                        try:
                            with Image.open(target_file) as im:
                                im.verify()
                        except Exception as exc:  # noqa: BLE001
                            errors.append(
                                f"{rel_file}:{idx}: corrupt/unreadable image '{target}': {exc}"
                            )
                    if anchor:
                        if target_file not in slug_cache:
                            errors.append(
                                f"{rel_file}:{idx}: anchor '#{anchor}' on non-markdown target '{target}'"
                            )
                            continue
                        if anchor.lower() not in slug_cache[target_file]:
                            errors.append(
                                f"{rel_file}:{idx}: broken anchor '#{anchor}' in '{target_file.relative_to(PROJECT_ROOT)}'"
                            )

        if errors:
            self.fail("Broken Markdown links/anchors:\n" + "\n".join(errors))

    def test_preview_images_in_sync(self):
        expected_keys = set(export_previews.all_preview_keys())
        all_files_in_dir = [p for p in IMAGES_DIR.iterdir() if p.is_file()]
        non_webp = sorted(p.name for p in all_files_in_dir if p.suffix.lower() != ".webp")
        self.assertFalse(
            non_webp,
            f"Unexpected non-WebP files in docs/images: {non_webp}",
        )

        actual_files = {p.stem: p for p in all_files_in_dir}
        missing = sorted(expected_keys - set(actual_files.keys()))
        extra_files = sorted(set(actual_files.keys()) - expected_keys)
        self.assertFalse(missing, f"Missing preview WebP files: {missing}")
        self.assertFalse(extra_files, f"Unexpected uncataloged WebP files in docs/images: {extra_files}")

        corrupt: list[str] = []
        for p in sorted(all_files_in_dir):
            try:
                with Image.open(p) as im:
                    frames = [f.size for f in ImageSequence.Iterator(im)]
                    if not frames or im.size != (96, 96):
                        corrupt.append(f"{p.name}: unexpected size={im.size}, frames={len(frames)}")
            except Exception as exc:  # noqa: BLE001
                corrupt.append(f"{p.name}: {exc}")
        self.assertFalse(corrupt, f"Corrupt or invalid preview images in docs/images: {corrupt}")

        referenced: set[str] = set()
        img_ref_re = re.compile(r"docs/images/([A-Za-z0-9_.-]+)|(?:\.\./|\./)?images/([A-Za-z0-9_.-]+)")
        for md_file in _all_markdown_files():
            text = _strip_fenced_and_inline_code(md_file.read_text(encoding="utf-8"))
            for m in img_ref_re.finditer(text):
                fname = m.group(1) or m.group(2)
                referenced.add(Path(fname).stem)

        unreferenced = sorted(set(actual_files.keys()) - referenced)
        missing_targets = sorted(referenced - set(actual_files.keys()))
        self.assertFalse(
            missing_targets,
            f"Docs reference non-existent preview images: {missing_targets}",
        )
        self.assertFalse(
            unreferenced,
            f"Orphan preview images not referenced in any doc: {unreferenced}",
        )

    def test_yaml_examples_validate(self):
        reset_core()
        esphome.core.CORE.config_path = PROJECT_ROOT / "elements.yaml"
        _register_doc_mock_ids()
        errors: list[str] = []

        # Avoid disk reads during doc snippet validation for font/icon/image paths if needed:
        # ESPHome font/icon/image schemas check paths only in PREFETCH/FINAL_VALIDATE or File validators.
        # Keep only schema-validating snippets runnable cleanly; docs mark host-independent external
        # YAML (e.g. Lovelace cards, incomplete partial configs) with `yaml no-validate`.
        orig_cwd = os.getcwd()
        os.chdir(PROJECT_ROOT)
        try:
            for md_file in _all_markdown_files():
                rel_path = md_file.relative_to(PROJECT_ROOT).as_posix()
                text = md_file.read_text(encoding="utf-8")
                for line_no, info, body in _extract_yaml_blocks(text):
                    if "no-validate" in info:
                        continue
                    try:
                        parsed = yaml_util.parse_yaml(rel_path, io.StringIO(body))
                        if parsed is not None:
                            _validate_yaml_snippet(parsed, rel_path, line_no)
                    except Exception as exc:  # noqa: BLE001
                        errors.append(f"{rel_path}:{line_no}: {type(exc).__name__}: {exc}")
        finally:
            os.chdir(orig_cwd)

        if errors:
            self.fail("YAML example validation failures:\n" + "\n".join(errors))

    def test_no_machine_specific_paths(self):
        forbidden = (
            "/" + "Users/",
            "C:" + "\\\\",
            "file" + ":///",
        )
        targets = [
            PROJECT_ROOT / "README.md",
            PROJECT_ROOT / "AGENTS.md",
            BIN_DIR / "generate_docs.py",
            BIN_DIR / "doc_metadata.py",
            Path(__file__).resolve(),
            *_all_markdown_files(),
        ]
        seen: set[Path] = set()
        hits: list[str] = []
        for path in targets:
            path = path.resolve()
            if path in seen or not path.is_file():
                continue
            seen.add(path)
            rel = path.relative_to(PROJECT_ROOT).as_posix()
            for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
                for needle in forbidden:
                    if needle in line:
                        hits.append(f"{rel}:{lineno}: contains '{needle}'")
        self.assertFalse(hits, "Machine-specific paths found:\n" + "\n".join(hits))

    def test_visual_tables_layout(self):
        spacer = "&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;"
        errors: list[str] = []
        for md_file in _all_markdown_files():
            rel = md_file.relative_to(PROJECT_ROOT).as_posix()
            stripped = _strip_fenced_and_inline_code(md_file.read_text(encoding="utf-8"))
            max_img_cols = 2 if rel == "docs/elements/weather.md" else 1
            table_header_cells: list[str] = []
            table_header_line = 0
            in_table = False
            checked_table_header = False
            in_examples = False

            for lineno, line in enumerate(stripped.splitlines(), start=1):
                s = line.strip()
                if s.startswith("## "):
                    in_examples = s.lower().startswith("## examples")
                if "<table>" in s.lower() or "</table>" in s.lower():
                    errors.append(f"{rel}:{lineno}: raw HTML <table> is not allowed in documentation")
                if s.startswith("|"):
                    cells = [c.strip() for c in s.strip("|").split("|")]
                    if not in_table:
                        in_table = True
                        table_header_cells = cells
                        table_header_line = lineno
                        checked_table_header = False
                        if re.search(r"\|\s*Preview\s*\|", s):
                            errors.append(
                                f"{rel}:{lineno}: table header uses forbidden 'Preview' column title"
                            )
                        continue
                    img_indices = [idx for idx, cell in enumerate(cells) if "<img" in cell]
                    if img_indices:
                        if len(img_indices) > max_img_cols:
                            errors.append(
                                f"{rel}:{lineno}: pipe table row has {len(img_indices)} image columns (expected <= {max_img_cols})"
                            )
                        if any(idx >= max_img_cols for idx in img_indices):
                            errors.append(
                                f"{rel}:{lineno}: image appears in non-leading pipe table column {img_indices}"
                            )
                        if not checked_table_header:
                            checked_table_header = True
                            expected_cols = range(len(img_indices))
                            for cidx in expected_cols:
                                if cidx >= len(table_header_cells) or table_header_cells[cidx] != spacer:
                                    errors.append(
                                        f"{rel}:{table_header_line}: visual column {cidx + 1} header must use '{spacer}'"
                                    )
                else:
                    in_table = False
                    if "<img" in s and not in_examples:
                        errors.append(
                            f"{rel}:{lineno}: standalone <img outside pipe table or ## Examples"
                        )

        if errors:
            self.fail("Visual table layout violations:\n" + "\n".join(errors))

    def test_every_example_has_preview(self):
        errors: list[str] = []
        for p in sorted((DOCS_DIR / "elements").glob("*.md")):
            rel = p.relative_to(PROJECT_ROOT).as_posix()
            text = _strip_fenced_and_inline_code(p.read_text(encoding="utf-8"))
            lines = text.splitlines()
            ex_idx = None
            for i, line in enumerate(lines):
                if line.strip().lower() == "## examples":
                    ex_idx = i
                    break
            if ex_idx is None:
                errors.append(f"{rel}: missing '## Examples' section")
                continue

            sub_start: int | None = None
            sub_title = ""
            sub_has_img = False
            saw_heading = False
            for offset, line in enumerate(lines[ex_idx + 1 :], start=ex_idx + 2):
                s = line.strip()
                if s.startswith("## "):
                    break
                if s.startswith("### "):
                    if saw_heading and not sub_has_img:
                        errors.append(f"{rel}:{sub_start}: example '{sub_title}' has no preview image")
                    saw_heading = True
                    sub_start = offset
                    sub_title = s[4:].strip()
                    sub_has_img = False
                elif '<img src="../images/' in s:
                    if not saw_heading:
                        errors.append(f"{rel}:{offset}: example image appears before any '###' title")
                    sub_has_img = True

            if not saw_heading:
                errors.append(f"{rel}:{ex_idx + 1}: '## Examples' must organize examples under '###' headings")
            elif not sub_has_img:
                errors.append(f"{rel}:{sub_start}: example '{sub_title}' has no preview image")

        if errors:
            self.fail("Example preview coverage violations:\n" + "\n".join(errors))


if __name__ == "__main__":
    unittest.main()
