#!/usr/bin/env python3
"""Single entry point for APP/IAP/PC workspace management."""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "bms-workspace.json"


def load_manifest() -> dict:
    with MANIFEST.open("r", encoding="utf-8") as fp:
        return json.load(fp)


def git_output(*args: str) -> str:
    result = subprocess.run(
        ["git", *args],
        cwd=str(ROOT),
        text=True,
        capture_output=True,
        check=False,
    )
    return result.stdout.strip() if result.returncode == 0 else "unknown"


def cmd_status(manifest: dict) -> int:
    print("BMS unified workspace")
    print(f"root: {ROOT}")
    print(f"branch: {git_output('branch', '--show-current')}")
    print(f"commit: {git_output('rev-parse', '--short=12', 'HEAD')}")
    print()

    for name, component in manifest["components"].items():
        project = ROOT / component["project"]
        print(f"[{name}]")
        print(f"  kind:    {component['kind']}")
        print(f"  path:    {component['path']}")
        print(f"  project: {component['project']}")
        print(f"  exists:  {'yes' if project.exists() else 'NO'}")
        if component["kind"] == "firmware":
            print(f"  release: {component['release_optimization']}")
        else:
            print(f"  release: {component['release_configuration']}")
        print()
    return 0


def cmd_check(base: str | None) -> int:
    cmd = [sys.executable, str(ROOT / "tools" / "quality" / "check.py"), "all"]
    if base:
        cmd.extend(["--base", base])
    return subprocess.run(cmd, cwd=str(ROOT), check=False).returncode


def cmd_release_manifest(manifest: dict) -> int:
    out_dir = ROOT / "build"
    out_dir.mkdir(parents=True, exist_ok=True)
    output = out_dir / "release-manifest.json"

    payload = {
        "schema_version": 1,
        "git": {
            "branch": git_output("branch", "--show-current"),
            "commit": git_output("rev-parse", "HEAD"),
            "dirty": bool(git_output("status", "--porcelain")),
        },
        "components": manifest["components"],
        "release_requirements": {
            "host_quality_gate": "PASS",
            "firmware_optimization": "O2",
            "keil_production_build": "PASS",
            "hil_regression": "PASS",
        },
    }

    output.write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(output.relative_to(ROOT).as_posix())
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Unified BMS workspace manager")
    sub = parser.add_subparsers(dest="command", required=True)

    sub.add_parser("status", help="show APP/IAP/PC workspace configuration")

    check_parser = sub.add_parser("check", help="run the unified host-side quality gate")
    check_parser.add_argument("--base", default=None, help="git base ref, e.g. origin/master")

    sub.add_parser("release-manifest", help="generate build/release-manifest.json")

    args = parser.parse_args()
    manifest = load_manifest()

    if args.command == "status":
        return cmd_status(manifest)
    if args.command == "check":
        return cmd_check(args.base)
    if args.command == "release-manifest":
        return cmd_release_manifest(manifest)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
