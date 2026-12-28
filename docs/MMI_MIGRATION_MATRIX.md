# R5900 MMI migration matrix

Pinned reference: `ARMSX2/ARMSX2` commit `e101b7feae6c0b0b55b8ef7121986691591e66af`, file `pcsx2/MMI.cpp`.

This matrix tracks whether instruction semantics are routed through Droidsx2-owned code. It does **not** claim that the MMI decoder/dispatch, EE execution loop, HI/LO storage, or Android gameplay backend have been replaced. The runtime still owns architectural registers and opcode dispatch.

## Migrated semantic groups

| Group | Instructions | State |
|---|---|---|
| Word/halfword lanes | PADDW, PSUBW, PCGTW, PMAXW, PADDH, PSUBH, PCGTH, PMAXH, PADDSW, PSUBSW | Helpers routed |
| Byte lanes | PADDB, PSUBB, PCGTB, PCEQB, PADDSB, PSUBSB, PADDUB, PSUBUB | Helpers routed |
| Saturation/equality/absolute | PADDSH, PSUBSH, PADDUH, PSUBUH, PADDUW, PSUBUW, PCEQH, PCEQW, PABSH, PABSW, PMINW, PMINH | Helpers routed |
| Constant/variable shifts | PSLLH, PSRLH, PSRAH, PSLLW, PSRLW, PSRAW, PSLLVW, PSRLVW, PSRAVW | Helpers routed |
| Logical | PAND, POR, PXOR, PNOR | Helpers routed |
| Shuffle/permutation | PEXCH, PEXEH, PREVH, PCPYH, PEXCW, PEXEW, PROT3W | Helpers routed |
| Lane extraction/packing | PEXTLW, PEXTUW, PPACW, PEXTLH, PEXTUH, PPACH, PEXTLB, PEXTUB, PPACB | Helpers routed |
| Color conversion | PEXT5, PPAC5 | Helpers routed |
| HI/LO formatting/transfer | PMFHL, PMTHL, PMFHI, PMFLO, PMTHI, PMTLO | Helpers routed |
| Interleave/qword copy | PINTH, PINTEH, PCPYLD, PCPYUD | Helpers routed |
| Funnel shift | QFSRV | Helpers routed |
| Packed word arithmetic | PMADDW, PMSUBW, PMULTW, PDIVW, PMADDUW, PMULTUW, PDIVUW | Helpers routed in this change |
| Scalar extended HI/LO arithmetic | MADD, MADDU, MADD1, MADDU1, MULT1, MULTU1, DIV1, DIVU1 | Routed through EeIntegerAlu |

## Remaining MMI arithmetic requiring migration

| Group | Instructions/helpers | Main compatibility concerns |
|---|---|---|
| Packed halfword arithmetic | PMADDH, PMSUBH, PMULTH, PHMADH, PHMSBH, PDIVBW | Droidsx2 helpers and runtime patch added; CI/device differential validation pending |
| Runtime completion | MMI dispatch integration and differential execution | instruction dispatch, source/destination aliasing, cycle/timing behavior and exceptions |

## Completion criteria

An instruction is only marked complete after:
1. The Droidsx2 helper matches an independent reference over edge cases and deterministic sweeps.
2. The upstream handler is patched to use the helper while preserving its architectural side effects.
3. The CMake patch test proves application and idempotence against the pinned source.
4. Host tests and Android build pass.
5. Runtime differential tests cover register state and gameplay before removing the remaining upstream dependency.

The pinned upstream `pcsx2/MMI.cpp` **does contain `PMADDH`**. Its handler accumulates eight signed halfword products into the assigned LO/HI word lanes, then copies the selected LO/HI words to Rd. The packed-halfword handlers in this source revision are `PMADDH`, `PMSUBH`, `PMULTH`, `PHMADH`, `PHMSBH`, and `PDIVBW`. `PMADDH` and `PMSUBH` are independent operations and both must remain supported. `PHMADH` and `PHMSBH` also have non-obvious paired-lane writes, and `PHMSBH` writes complemented adjacent product lanes. `PDIVBW` divides four signed 32-bit lanes by the signed low halfword of Rt, with explicit overflow and divide-by-zero behavior.

The next migration unit after packed word arithmetic is the five packed-halfword handlers confirmed in the pinned source. Full MMI replacement is not complete until every opcode in the pinned decoder table is accounted for and the active gameplay backend no longer depends on upstream MMI semantics.


## Implementation update — 2026-12-28

The Droidsx2 ALU now contains independent helpers for all six packed-halfword handlers. The Android CMake attach sequence applies a patch that snapshots Rs/Rt before modifying HI/LO, routes each handler through the helpers, and preserves the existing HI/LO and destination-GPR lane mapping. The patch also upgrades build trees that already carry the earlier halfword migration marker so they do not silently skip PMADDH. Host tests cover packed products, wrapping accumulation and subtraction, paired-product/complement behavior, and PDIVBW signed division edge cases. A dedicated CMake fixture checks handler replacement, snapshot ordering, and patch idempotence.

This work is **implemented but not yet certified complete**: the new host tests, CMake patch test, Android Debug/Release build, and device-level differential validation must pass before the matrix can mark the group fully migrated.


## Correction — PMADDH support

The earlier note claiming that PMADDH was absent from the pinned MMI source was incorrect. The pinned MMI.cpp contains the handler, and the active Droidsx2 EE interpreter must implement it. PMADDH was restored as an ALU-backed operation; the reserved-instruction regression now uses an actually unassigned MMI2 sub-opcode instead. The CMake migration also handles both clean builds and build trees that were previously patched with the first halfword migration marker.


The portable EE interpreter path now routes the MMI0 word/halfword/byte arithmetic group and the MMI1 absolute-value, equality, minimum, and unsigned-saturation group through the corresponding `EeMmiAlu` helpers. The ARM64-specific NEON implementations remain in place as optimized paths; these are not removed or replaced by the scalar routines. This establishes the Droidsx2 ALU as the portable semantic implementation without regressing the existing ARM64 vectorized route. Host and Android CI for the two latest commits is still required before marking this update validated.


## PMADDW/PMSUBW consistency correction

The standalone EE interpreter previously contained a non-reference PMADDW adjustment (division by 4,294,967,295 and a special first-lane offset), and the corresponding regression asserted that behavior. The pinned reference helper instead computes a signed 32×32 product, adds or subtracts it from the unsigned 64-bit accumulator formed from LO and HI, then sign-extends the resulting low and high 32-bit words into the architectural HI/LO slots. The interpreter now delegates both PMADDW and PMSUBW to the same Droidsx2 ALU helpers already used by the upstream CMake patch. The regression now checks the signed −2³² product case, including the expected high word and Rd result. This removes a known discrepancy between the standalone interpreter and the pinned handler; host and Android CI must pass before considering it validated.


## ARM64 active-runtime vector dispatch

The ARM64 Android build now routes the upstream MMI0 arithmetic handlers, MMI1 packed arithmetic handlers, and 128-bit logical handlers through the Droidsx2-owned `EeMmiAluArm64` module in one call per 128-bit GPR. This replaces the old per-lane dispatch loops for the covered operations on `__aarch64__`; the original per-lane handlers remain as the fallback for other architectures. Rs and Rt are copied before any Rd write so source/destination aliasing remains safe. The PCSX2 target links the Droidsx2-owned core to resolve the ARM64 kernels.

This is a semantic-path integration, not a measured FPS claim. Device-level benchmarks are still required to quantify the improvement, and the remaining MMI shuffle, multiply/divide, and timing/dispatch behavior still need to be migrated or verified before the active EE backend can be called independent of the upstream runtime.
