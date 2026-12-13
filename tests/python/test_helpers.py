"""Shared fixtures and helpers for ESPHome Elements Python unit tests."""

import asyncio
import os
import sys

COMPONENTS_DIR = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "..", "components")
)
if COMPONENTS_DIR not in sys.path:
    sys.path.insert(0, COMPONENTS_DIR)

import esphome.codegen as cg
from esphome.core import CORE, ID

import elements  # noqa: E402, F401  (registers all element types)


def reset_core():
    """Reset ESPHome's global CORE state and module caches between tests."""
    from elements import icon_element

    CORE.reset()
    CORE.config = None
    icon_element._MDI_CACHE.clear()


def register_var(name, type_):
    """Register a mock variable ID in CORE and return its ID."""
    var_id = ID(name, is_declaration=True, type=type_)
    CORE.register_variable(var_id, cg.MockObj(name, "->"))
    return var_id


def run_to_code(coro, flush=True):
    """Run an async to_code coroutine and return (var, main_cpp, global_cpp)."""
    var = asyncio.run(coro)
    if flush:
        CORE.flush_tasks()
    return var, str(CORE.cpp_main_section), str(CORE.cpp_global_section)
