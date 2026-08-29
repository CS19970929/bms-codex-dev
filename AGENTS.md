# AI Development Rules

All AI-generated or AI-modified code is **untrusted until the repository quality gate passes**.

These rules apply to Codex, Claude Code, OpenCode, Copilot, ChatGPT and any other automated coding agent.

## 1. Completion criteria

An AI task that changes code is not complete until the applicable checks pass.

Mandatory for firmware changes:

- repository policy check;
- compiler/static-analysis warnings treated as defects;
- Cppcheck on changed application/IAP C code;
- release configuration remains O2-capable;
- host unit tests at `-O0` and `-O2` produce equivalent results;
- ASan/UBSan host test run passes for portable logic;
- critical changes include or update tests;
- no quality check is disabled or weakened to make a change pass.

For production firmware, target-board/HIL regression remains mandatory before release even when CI is green.

## 2. C safety rules

Do not introduce:

1. undefined behavior;
2. dynamic allocation (`malloc`, `calloc`, `realloc`, `free`) in firmware;
3. recursion;
4. variable-length arrays;
5. delay loops that depend on compiler instruction timing;
6. implicit narrowing or signed/unsigned conversions in safety-critical calculations;
7. unvalidated shifts;
8. signed integer overflow dependencies;
9. unchecked external lengths, IDs, addresses or indexes;
10. direct byte-buffer-to-structure pointer casts for protocol decoding;
11. unaligned memory accesses;
12. hardware polling loops without timeout;
13. `volatile` as a substitute for atomicity or synchronization;
14. shared ISR/main state without an explicit concurrency strategy;
15. writable global state unless ownership and lifetime are clear.

Use fixed-width integer types (`uint8_t`, `uint16_t`, `uint32_t`, `int16_t`, `int32_t`, `int64_t`) for protocol, storage and BMS calculations.

## 3. Compiler and optimization rules

- Production firmware target: `O2`.
- `-Ofast` and `-ffast-math` are prohibited unless a documented, reviewed exception exists.
- O0 success does not imply release safety.
- Any behavior difference between O0 and O2 is a defect until root-caused.
- Do not add compiler-specific behavior without documenting it.
- Do not change optimization, warning or sanitizer settings merely to make CI pass.

## 4. Static-analysis rules

Do not add warning suppressions such as `NOLINT`, `cppcheck-suppress`, diagnostic pragmas or `-Wno-*` without a documented deviation containing:

- rule/tool;
- exact reason;
- scope;
- risk assessment;
- reviewer.

Vendor/CMSIS/StdPeriph code is excluded from project-owned warning policy unless intentionally modified.

## 5. Critical code

Changes touching protection, MOS control, IAP/boot, Flash/NVM, watchdog, interrupts, communication parsers or firmware image validation are critical.

Critical changes must:

- include/update tests in the same PR;
- test threshold boundaries and error paths;
- include malformed/truncated input tests for protocol parsers;
- preserve fail-safe behavior;
- be called out explicitly in the PR description.

## 6. IAP rules

Firmware upgrade changes must preserve:

- image length/range validation;
- image integrity verification;
- vector table / stack pointer / reset vector validation before jump;
- interrupted-upgrade recovery path;
- watchdog strategy;
- rollback/recovery semantics where supported;
- separation between bootloader-owned and APP-owned Flash regions.

Never erase or overwrite the only known-good boot path before the replacement image is validated.

## 7. PC tool rules

The PC tool is part of the BMS system contract.

- Release build warnings are errors.
- Protocol constants must not be duplicated without a source-of-truth document/schema.
- Upgrade tools must validate image metadata before transmission.
- Serial/BLE/CAN receive data is untrusted input.
- UI validation does not replace protocol-layer validation.

## 8. AI behavior

An AI agent must not:

- bypass tests;
- delete failing tests without replacing their intent;
- reduce warning levels;
- add broad suppressions;
- modify linker/startup/IAP/protection code silently;
- claim success when required checks are failing or were not run.

Before finishing, report exactly which checks were run, which were not run, and why.
