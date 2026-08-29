# BMS C Coding Standard

This standard applies to project-owned embedded C. Vendor SDK, CMSIS and STM32 StdPeriph code are third-party code and are not rewritten merely to satisfy style rules.

## Goals

1. Deterministic behavior under production optimization (`O2`).
2. No known undefined behavior.
3. Explicit integer width, signedness and units.
4. Testable business logic separated from MCU peripherals.
5. Fail-safe behavior for protection, boot and communication paths.
6. Code that can be checked by compiler warnings, Cppcheck and host sanitizers.

## Language baseline

- C99 or later where supported by the production toolchain.
- Prefer fixed-width types from `<stdint.h>`.
- Use `bool`/`stdbool.h` where toolchain compatibility permits.
- Every externally visible function has a prototype.
- Avoid compiler extensions in shared/pure logic.

## Naming and units

Encode units in names when ambiguity is possible:

```c
uint16_t cell_mv;
int32_t current_ma;
int16_t temp_c10;
uint32_t timeout_ms;
```

Do not use unit-free names such as `value`, `data1`, `temp` for safety-relevant values.

## Integer arithmetic

- Do not rely on signed overflow.
- Promote before multiplication when the result can exceed the operand width.
- Validate shift counts before shifting.
- Explicitly handle narrowing conversions.
- Do not mix signed and unsigned values in comparisons without deliberate conversion.
- Use saturating or checked arithmetic for capacity, energy, counters and accumulated values where overflow is plausible.

Example:

```c
int64_t energy_mwms = (int64_t)voltage_mv * (int64_t)current_ma * (int64_t)dt_ms;
```

## Arrays and buffers

- Every externally supplied length is validated before indexing/copying.
- Prefer `(buffer, length)` APIs.
- Validate indexes before use.
- Do not decode protocol packets by casting byte buffers to structs.
- Encode/decode endian-specific integers explicitly.

## Pointers

- Validate nullable pointer parameters at module boundaries.
- Avoid pointer arithmetic outside tightly bounded buffer code.
- Do not cast away `const`.
- Do not assume packed or unaligned accesses are valid on all MCUs.

## Volatile and concurrency

Use `volatile` only for objects whose value can change outside the current execution flow, such as hardware registers or ISR-shared flags. `volatile` does not provide atomicity.

For ISR/main shared state, define one of:

- atomic-width single writer/single reader;
- interrupt-masked critical section;
- lock-free queue with documented invariants;
- event/message handoff.

Multi-byte read-modify-write sequences must not be assumed atomic.

## Timing

Forbidden:

```c
for (i = 0; i < 10000U; ++i) { }
```

Use hardware timer, SysTick/system timer, RTC or an elapsed-time state machine. Every hardware polling loop must have a timeout and an error path.

## State machines

- State transitions are explicit and reviewable.
- Illegal states have deterministic recovery/fail-safe handling.
- Protection delay counters have defined reset semantics.
- Threshold comparisons specify inclusive/exclusive behavior.
- Recovery hysteresis is explicit.

## Protection logic

For every protection function, tests must cover at least:

- threshold - 1;
- threshold;
- threshold + 1;
- delay - 1 tick;
- delay tick;
- delay + 1 tick;
- recovery threshold boundaries;
- noisy input around threshold;
- charge/discharge direction changes when relevant;
- already-open/already-closed MOS state;
- hardware protection already active when relevant.

## Protocol parsing

Treat UART/RS485/CAN/BLE/upgrade data as hostile input.

Validate before state mutation:

1. minimum header length;
2. declared payload length;
3. maximum frame length;
4. address/function/command range;
5. CRC/checksum;
6. parameter range;
7. authorization/state constraints if applicable.

Malformed frames must not alter persistent configuration or MOS/protection state.

## IAP / boot

Before jumping to APP, validate at minimum:

- image metadata/magic/version as applicable;
- image length and Flash range;
- image integrity;
- initial stack pointer is within valid SRAM;
- reset vector is within valid executable Flash;
- interrupt/peripheral state is transitioned deliberately.

Flash erase/program operations must have bounded ranges and checked return status.

## Dynamic memory and recursion

Firmware application and bootloader code shall not use heap allocation or recursion unless an approved deviation exists.

## Warnings and deviations

Project-owned code targets zero compiler warnings. A suppression/deviation must be narrow, documented and reviewed; global warning disable flags are not an acceptable fix.

## Optimization

Release firmware is required to be valid under O2. O0 is a debugging configuration only.

Any O0/O2 behavioral difference discovered by tests is treated as a correctness defect, not as an optimization workaround opportunity.
