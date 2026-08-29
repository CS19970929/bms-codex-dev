#!/usr/bin/env python3
"""Unified BMS quality gate.

Designed to run locally and in GitHub Actions with only Python stdlib plus
external compiler/cppcheck executables.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
from typing import Iterable, Sequence


ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "bms-workspace.json"
BUILD_DIR = ROOT / "build" / "quality"

STRICT_C_FLAGS = [
    "-std=c11",
    "-Wall",
    "-Wextra",
    "-Werror",
    "-Wconversion",
    "-Wsign-conversion",
    "-Wshadow",
    "-Wundef",
    "-Wformat=2",
    "-Wswitch-enum",
    "-Wcast-align",
    "-Wcast-qual",
    "-Wstrict-prototypes",
    "-Wmissing-prototypes",
    "-Wdouble-promotion",
]

FORBIDDEN_SOURCE_PATTERNS = [
    (re.compile(r"\b(?:malloc|calloc|realloc|free)\s*\("), "dynamic memory is forbidden in firmware"),
    (re.compile(r"cppcheck-suppress", re.IGNORECASE), "cppcheck suppression requires reviewed deviation"),
    (re.compile(r"\bNOLINT\b"), "NOLINT suppression requires reviewed deviation"),
    (re.compile(r"#\s*pragma\s+.*diagnostic\s+ignored", re.IGNORECASE), "compiler diagnostic suppression requires reviewed deviation"),
]


def load_manifest() -> dict:
    with MANIFEST.open("r", encoding="utf-8") as fp:
        return json.load(fp)


def rel(path: Path) -> str:
    return path.relative_to(ROOT).as_posix()


def run(cmd: Sequence[str], *, cwd: Path = ROOT, capture: bool = False) -> subprocess.CompletedProcess[str]:
    print("+", " ".join(str(x) for x in cmd))
    return subprocess.run(
        list(cmd),
        cwd=str(cwd),
        check=False,
        text=True,
        capture_output=capture,
    )


def command_exists(name: str) -> bool:
    return shutil.which(name) is not None


def git_ref_exists(ref: str) -> bool:
    result = run(["git", "rev-parse", "--verify", "--quiet", ref], capture=True)
    return result.returncode == 0


def resolve_base(requested: str | None) -> str | None:
    if requested:
        return requested

    github_base = os.environ.get("GITHUB_BASE_REF")
    if github_base and git_ref_exists(f"origin/{github_base}"):
        return f"origin/{github_base}"

    if git_ref_exists("HEAD^1"):
        return "HEAD^1"

    return None


def changed_files(base: str | None) -> list[str]:
    resolved = resolve_base(base)
    if resolved is None:
        print("[INFO] No base revision available; changed-file checks have no inputs.")
        return []

    result = run(
        ["git", "diff", "--name-only", "--diff-filter=ACMR", f"{resolved}...HEAD"],
        capture=True,
    )
    if result.returncode != 0:
        print(result.stderr, file=sys.stderr)
        raise RuntimeError(f"unable to calculate changed files from {resolved}")

    files = [line.strip().replace("\\", "/") for line in result.stdout.splitlines() if line.strip()]
    print(f"[INFO] Changed files relative to {resolved}: {len(files)}")
    return files


def is_under(path: str, roots: Iterable[str]) -> bool:
    normalized = path.replace("\\", "/")
    for root in roots:
        root_norm = root.rstrip("/").replace("\\", "/")
        if normalized == root_norm or normalized.startswith(root_norm + "/"):
            return True
    return False


def firmware_source_roots(manifest: dict) -> list[str]:
    roots: list[str] = []
    for component in manifest["components"].values():
        if component.get("kind") == "firmware":
            roots.extend(component.get("source_roots", []))
    return roots


def owned_firmware_files(manifest: dict, paths: Iterable[str]) -> list[str]:
    roots = firmware_source_roots(manifest)
    vendor = manifest["quality"].get("vendor_paths", [])
    result: list[str] = []
    for path in paths:
        suffix = Path(path).suffix.lower()
        if suffix not in {".c", ".h"}:
            continue
        if is_under(path, roots) and not is_under(path, vendor):
            result.append(path)
    return result


def firmware_components_for_paths(manifest: dict, paths: Iterable[str]) -> set[str]:
    matched: set[str] = set()
    for name, component in manifest["components"].items():
        if component.get("kind") != "firmware":
            continue
        roots = component.get("source_roots", [])
        if any(is_under(path, roots) for path in paths):
            matched.add(name)
    return matched


def check_workspace(manifest: dict) -> int:
    failures: list[str] = []

    if manifest.get("schema_version") != 1:
        failures.append("unsupported bms-workspace.json schema_version")

    for name, component in manifest.get("components", {}).items():
        for key in ("path", "project"):
            value = component.get(key)
            if not value:
                failures.append(f"component {name}: missing {key}")
                continue
            if not (ROOT / value).exists():
                failures.append(f"component {name}: path does not exist: {value}")

        if component.get("kind") == "firmware":
            if component.get("release_optimization") != "O2":
                failures.append(f"component {name}: release_optimization must be O2")
            if not isinstance(component.get("keil_optim_value"), int):
                failures.append(f"component {name}: keil_optim_value must be declared explicitly")
            for source_root in component.get("source_roots", []):
                if not (ROOT / source_root).exists():
                    failures.append(f"component {name}: source root does not exist: {source_root}")

    for suite in manifest.get("host_test_suites", []):
        if not suite.get("sources"):
            failures.append(f"host suite {suite.get('name', '<unnamed>')}: no sources")
        for source in suite.get("sources", []):
            if not (ROOT / source).exists():
                failures.append(f"host suite {suite.get('name')}: missing source {source}")
        for include in suite.get("includes", []):
            if not (ROOT / include).exists():
                failures.append(f"host suite {suite.get('name')}: missing include path {include}")

    forbidden_flags = manifest["quality"].get("forbidden_compiler_flags", [])
    config_suffixes = {".uvprojx", ".uvoptx", ".mk", ".cmake", ".txt", ".json", ".yml", ".yaml"}
    candidate_paths = [MANIFEST]
    for component in manifest["components"].values():
        project = ROOT / component["project"]
        if project.suffix.lower() in config_suffixes:
            candidate_paths.append(project)

    for path in candidate_paths:
        text = path.read_text(encoding="utf-8-sig", errors="replace")
        for flag in forbidden_flags:
            if flag in text and path != MANIFEST:
                failures.append(f"forbidden compiler flag {flag!r} found in {rel(path)}")

    if failures:
        for failure in failures:
            print(f"[FAIL] {failure}")
        return 1

    print("[PASS] workspace manifest and declared paths")
    return 0


def keil_global_optim_value(project_path: Path) -> str | None:
    try:
        root = ET.parse(project_path).getroot()
    except ET.ParseError as exc:
        raise RuntimeError(f"cannot parse {rel(project_path)}: {exc}") from exc

    node = root.find(".//TargetOption/TargetArmAds/Cads/Optim")
    if node is None or node.text is None:
        return None
    return node.text.strip()


def check_release_o2_for_changed_components(manifest: dict, changed: list[str]) -> list[str]:
    failures: list[str] = []
    changed_owned = owned_firmware_files(manifest, changed)
    components = firmware_components_for_paths(manifest, changed_owned)

    # uVision stores the optimization drop-down selection as an index, not the
    # literal -O number. For the ARMCC5 projects in this repository:
    # 0=Default, 1=O0, 2=O1, 3=O2, 4=O3. The required value is declared per
    # component in bms-workspace.json so future toolchain migrations are explicit.
    for name in sorted(components):
        component = manifest["components"][name]
        project = ROOT / component["project"]
        if project.suffix.lower() != ".uvprojx":
            continue
        expected = str(component["keil_optim_value"])
        actual = keil_global_optim_value(project)
        if actual != expected:
            failures.append(
                f"{name}: firmware source changed but {component['project']} has Keil Optim={actual!r}; "
                f"release gate requires explicit {component['release_optimization']} (Optim={expected})"
            )
    return failures


def check_policy(manifest: dict, base: str | None) -> int:
    changed = changed_files(base)
    owned = owned_firmware_files(manifest, changed)
    failures: list[str] = []

    for path_str in owned:
        path = ROOT / path_str
        text = path.read_text(encoding="utf-8-sig", errors="replace")
        for pattern, reason in FORBIDDEN_SOURCE_PATTERNS:
            for match in pattern.finditer(text):
                line = text.count("\n", 0, match.start()) + 1
                failures.append(f"{path_str}:{line}: {reason}")

    failures.extend(check_release_o2_for_changed_components(manifest, changed))

    critical_fragments = [x.lower() for x in manifest["quality"].get("critical_path_fragments", [])]
    critical_changed = [
        path for path in owned if any(fragment in path.lower() for fragment in critical_fragments)
    ]
    tests_changed = any(is_under(path, manifest["quality"].get("test_roots", [])) for path in changed)
    if critical_changed and not tests_changed:
        failures.append(
            "critical firmware code changed without a corresponding tests/host change: "
            + ", ".join(critical_changed)
        )

    forbidden_flags = manifest["quality"].get("forbidden_compiler_flags", [])
    for path_str in changed:
        path = ROOT / path_str
        if not path.is_file() or path.suffix.lower() not in {".yml", ".yaml", ".json", ".mk", ".txt", ".uvprojx", ".cmake", ".py", ".sh", ".ps1"}:
            continue
        text = path.read_text(encoding="utf-8-sig", errors="replace")
        for flag in forbidden_flags:
            if flag in text and path != MANIFEST:
                failures.append(f"{path_str}: forbidden compiler flag introduced: {flag}")

    if failures:
        for failure in failures:
            print(f"[FAIL] {failure}")
        return 1

    print(f"[PASS] changed-code policy ({len(owned)} project-owned firmware files checked)")
    return 0


def check_cppcheck(manifest: dict, base: str | None) -> int:
    changed = changed_files(base)
    files = owned_firmware_files(manifest, changed)
    if not files:
        print("[PASS] cppcheck: no changed project-owned firmware C/H files")
        return 0

    if not command_exists("cppcheck"):
        print("[FAIL] cppcheck executable not found")
        return 1

    cmd = [
        "cppcheck",
        "--enable=warning,style,performance,portability",
        "--inconclusive",
        "--std=c99",
        "--error-exitcode=1",
        "--inline-suppr",
        "--quiet",
        *files,
    ]
    result = run(cmd)
    if result.returncode != 0:
        print("[FAIL] cppcheck")
        return 1

    print(f"[PASS] cppcheck ({len(files)} changed files)")
    return 0


def compile_suite(compiler: str, suite: dict, optimization: str, output: Path, sanitizer: bool = False) -> int:
    cmd = [compiler, *STRICT_C_FLAGS, optimization]
    if sanitizer:
        cmd.extend(["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-fno-sanitize-recover=all"])
    for include in suite.get("includes", []):
        cmd.extend(["-I", str(ROOT / include)])
    cmd.extend(str(ROOT / source) for source in suite["sources"])
    cmd.extend(["-o", str(output)])
    return run(cmd).returncode


def execute_binary(binary: Path) -> tuple[int, str, str]:
    result = run([str(binary)], capture=True)
    return result.returncode, result.stdout, result.stderr


def check_host(manifest: dict) -> int:
    compiler = shutil.which("gcc") or shutil.which("clang")
    if compiler is None:
        print("[FAIL] neither gcc nor clang is available for host tests")
        return 1

    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    failures: list[str] = []

    suites = manifest.get("host_test_suites", [])
    if not suites:
        print("[FAIL] no host_test_suites declared")
        return 1

    for suite in suites:
        name = suite["name"]
        o0_bin = BUILD_DIR / f"{name}-o0"
        o2_bin = BUILD_DIR / f"{name}-o2"
        san_bin = BUILD_DIR / f"{name}-san"

        if compile_suite(compiler, suite, "-O0", o0_bin) != 0:
            failures.append(f"{name}: O0 compilation failed")
            continue
        if compile_suite(compiler, suite, "-O2", o2_bin) != 0:
            failures.append(f"{name}: O2 compilation failed")
            continue

        o0_rc, o0_out, o0_err = execute_binary(o0_bin)
        o2_rc, o2_out, o2_err = execute_binary(o2_bin)
        if o0_rc != 0:
            failures.append(f"{name}: O0 test failed rc={o0_rc}: {o0_err.strip()}")
        if o2_rc != 0:
            failures.append(f"{name}: O2 test failed rc={o2_rc}: {o2_err.strip()}")
        if o0_out != o2_out:
            failures.append(
                f"{name}: O0/O2 output mismatch\n--- O0 ---\n{o0_out}\n--- O2 ---\n{o2_out}"
            )

        if compile_suite(compiler, suite, "-O1", san_bin, sanitizer=True) != 0:
            failures.append(f"{name}: ASan/UBSan compilation failed")
            continue
        san_rc, _san_out, san_err = execute_binary(san_bin)
        if san_rc != 0:
            failures.append(f"{name}: ASan/UBSan run failed rc={san_rc}: {san_err.strip()}")

    if failures:
        for failure in failures:
            print(f"[FAIL] {failure}")
        return 1

    print(f"[PASS] host tests: O0, O2, O0/O2 differential, ASan/UBSan ({len(suites)} suites)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Unified BMS quality gate")
    parser.add_argument("check", choices=["all", "workspace", "policy", "cppcheck", "host"])
    parser.add_argument("--base", default=None, help="git base ref for changed-file checks")
    args = parser.parse_args()

    os.chdir(ROOT)
    manifest = load_manifest()

    checks = {
        "workspace": lambda: check_workspace(manifest),
        "policy": lambda: check_policy(manifest, args.base),
        "cppcheck": lambda: check_cppcheck(manifest, args.base),
        "host": lambda: check_host(manifest),
    }

    order = ["workspace", "policy", "cppcheck", "host"] if args.check == "all" else [args.check]
    failed = False
    for name in order:
        print(f"\n=== {name.upper()} ===")
        try:
            rc = checks[name]()
        except (OSError, RuntimeError, ValueError, KeyError, json.JSONDecodeError) as exc:
            print(f"[FAIL] {name}: {exc}")
            rc = 1
        failed = failed or (rc != 0)

    print("\n=== QUALITY GATE RESULT ===")
    print("FAIL" if failed else "PASS")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
