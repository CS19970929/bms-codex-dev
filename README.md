# BMS Unified Workspace

This repository is managed as one product workspace rather than three unrelated codebases.

| Component | Path | Production mode |
|---|---|---|
| APP firmware | `a002-c022` | STM32F030C8, Keil O2 |
| IAP / bootloader | `IAP_030/IAP_030` | STM32F030C8, Keil O2 |
| PC upper computer | `CommomUpper_32Series/CommomUpper_32Series` | .NET Framework 4.8 Release |

The machine-readable source of truth is [`bms-workspace.json`](bms-workspace.json).

## One command

Show workspace status:

```bash
python tools/bms.py status
```

Run the host-side quality gate:

```bash
python tools/bms.py check
```

For a PR/local branch relative to master:

```bash
python tools/bms.py check --base origin/master
```

Generate release metadata:

```bash
python tools/bms.py release-manifest
```

## AI rule

AI-generated code is not trusted because it was generated successfully. It is accepted only after the applicable automated and hardware gates pass.

Read before modifying code:

1. [`AGENTS.md`](AGENTS.md)
2. [`docs/engineering/CODING_STANDARD.md`](docs/engineering/CODING_STANDARD.md)
3. [`docs/engineering/QUALITY_GATE.md`](docs/engineering/QUALITY_GATE.md)

## Automated checks

The normal PR quality gate performs:

- workspace/path validation;
- changed-code safety policy checks;
- O2 configuration enforcement when firmware source is changed;
- Cppcheck on changed project-owned firmware code;
- host C tests compiled with strict warnings at O0 and O2;
- O0/O2 differential-output comparison;
- ASan + UBSan execution;
- critical-code/test coupling.

The PC project has a separate Windows Release build workflow.

The real production firmware build has a separate self-hosted Keil workflow because GitHub-hosted runners do not provide the licensed manufacturing toolchain.

## Release rule

A firmware release is not approved by GitHub CI alone. The release path is:

```text
AI/developer change
    -> Pull Request
    -> quality-gate
    -> PC Release check (if applicable)
    -> Keil O2 production build
    -> target-board / HIL regression
    -> release
```

## Adding real host tests

`tests/host/quality_smoke.c` validates the CI mechanism itself. It is not a substitute for BMS functional tests.

As protection/protocol/SOC/parameter modules are separated from MCU drivers, add their real `.c` files to `host_test_suites` in `bms-workspace.json`. The same production algorithm should then be executed at O0, O2 and under sanitizers on the host; do not copy the algorithm into a test-only implementation.

For protection logic, prioritize threshold/delay/recovery boundary tests. For communication and IAP parsers, add malformed, truncated, oversized and invalid-CRC frames.
