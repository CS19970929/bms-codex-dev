# Unified BMS Quality Gate

This repository is managed as one BMS system with three components:

- APP firmware: `a002-c022`
- IAP/bootloader: `IAP_030/IAP_030`
- PC upper computer: `CommomUpper_32Series/CommomUpper_32Series`

The source of truth for component paths and checks is `bms-workspace.json`.

## Gate model

### Gate A - workspace integrity

Always runs.

Checks:

- declared component/project paths exist;
- production firmware declares O2 as the required release policy;
- the expected Keil project optimization selection is explicitly declared;
- forbidden compiler flags are not introduced into project-owned configuration;
- required host-test suites exist.

### Gate B - changed-code policy

Runs on files changed relative to the selected base branch.

Firmware-owned C/C/H files are checked for high-risk patterns such as:

- heap allocation;
- broad static-analysis suppression;
- `-Ofast`/`-ffast-math`;
- suspicious unbounded busy-wait constructs;
- direct weakening of warning/sanitizer settings.

Vendor SDK/StdPeriph paths are excluded unless deliberately brought under project ownership.

When APP or IAP project-owned source changes, its Keil project must use the explicitly declared production optimization. For the current ARMCC5 projects, uVision stores the optimization drop-down as an index: `0=Default`, `1=O0`, `2=O1`, `3=O2`, `4=O3`. The template therefore requires `Optim=3` for explicit O2 instead of relying on the compiler default.

### Gate C - Cppcheck

Cppcheck is run on changed project-owned firmware C/C/H files. New findings cause failure.

The initial migration strategy is intentionally "new debt = zero" rather than attempting to make all historical code clean in one change. A later baseline-cleanup project can progressively expand this to full-tree analysis.

### Gate D - host tests

Portable C logic is compiled and executed three ways:

1. GCC `-O0` with strict warnings;
2. GCC `-O2` with strict warnings;
3. sanitizer build (`ASan + UBSan`).

O0 and O2 stdout must be byte-for-byte identical. A mismatch is a failure.

Host test suites are declared in `bms-workspace.json`. To test real firmware logic, add project source files and include paths to a suite rather than copying the algorithm into the test.

### Gate E - critical-change test coupling

A change is considered critical when its path contains protection/MOS/IAP/boot/Flash/watchdog/ISR/protocol/CAN/UART-related terms.

If critical source code changes, at least one file under `tests/host` must also change in the same PR. This is a minimum rule; the test must actually exercise the modified behavior.

### Gate F - PC Release build

The upper-computer project is built on `windows-latest` in Release configuration with warnings treated as errors. This build has been verified successfully on GitHub Actions and is intended to be a hard PR gate whenever PC code, the PC workflow or workspace manifest changes.

### Gate G - Keil production build

GitHub-hosted runners do not provide the licensed manufacturing Keil installation. Therefore the repository contains a self-hosted Windows Keil Release workflow.

For the current firmware, both APP and IAP declare ARMCC5 5.06 update 7 as the production toolchain. The workflow requires explicit O2 (`Optim=3` in these ARMCC5 uVision projects), then builds both projects using the runner's `KEIL_UV4` path and retains build logs.

The existing source projects are not silently rewritten by this template merely to satisfy the gate. Before the first production release under this scheme, migrate and validate each project to explicit O2 on target hardware.

Once a self-hosted Windows runner with Keil is attached, `keil-o2-release` should become a required release status check.

### Gate H - HIL / target-board regression

CI cannot prove MCU interrupt timing, Flash erase behavior, watchdog recovery, AFE behavior or MOS hardware behavior. Release approval therefore additionally requires target-board testing.

Minimum release HIL scope:

- cold boot / brownout / watchdog reset;
- APP jump and IAP recovery path;
- interrupted upgrade;
- invalid/truncated firmware image;
- UART/CAN/BLE malformed frames where applicable;
- OV/UV/OCC/OCD/SCD/temperature protection boundaries;
- protection recovery and MOS command behavior;
- parameter persistence and CRC/version migration;
- long-running watchdog/communication soak test.

## Local commands

Run all host-side gates:

```bash
python tools/quality/check.py all
```

Check changes against master:

```bash
python tools/quality/check.py all --base origin/master
```

Individual checks:

```bash
python tools/quality/check.py workspace
python tools/quality/check.py policy --base origin/master
python tools/quality/check.py cppcheck --base origin/master
python tools/quality/check.py host
```

## Merge policy

Recommended branch protection for `master`:

- pull request required;
- `quality-gate` required;
- `pc-release` required when its path filter applies;
- branch must be up to date;
- no force push;
- no branch deletion;
- critical firmware changes require human review;
- production release additionally requires Keil O2 + HIL evidence.

A green GitHub CI result is an engineering entry criterion, not proof of functional safety certification.
