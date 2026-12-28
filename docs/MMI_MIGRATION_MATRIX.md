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
| Packed halfword arithmetic | PMSUBH, PMULTH, PHMADH, PHMSBH, PDIVBW | Droidsx2 helpers and runtime patch added; CI/device differential validation pending |
| Runtime completion | MMI dispatch integration and differential execution | instruction dispatch, source/destination aliasing, cycle/timing behavior and exceptions |

## Completion criteria

An instruction is only marked complete after:
1. The Droidsx2 helper matches an independent reference over edge cases and deterministic sweeps.
2. The upstream handler is patched to use the helper while preserving its architectural side effects.
3. The CMake patch test proves application and idempotence against the pinned source.
4. Host tests and Android build pass.
5. Runtime differential tests cover register state and gameplay before removing the remaining upstream dependency.

The pinned upstream `pcsx2/MMI.cpp` does not contain a `PMADDH` handler; it must not be tracked as a separate opcode without evidence from the decoder table. The actual packed-halfword handlers in this source revision are `PMSUBH`, `PMULTH`, `PHMADH`, `PHMSBH`, and `PDIVBW`. `PHMADH` and `PHMSBH` also have non-obvious paired-lane writes, and `PHMSBH` writes complemented adjacent product lanes. `PDIVBW` divides four signed 32-bit lanes by the signed low halfword of Rt, with explicit overflow and divide-by-zero behavior.

The next migration unit after packed word arithmetic is the five packed-halfword handlers confirmed in the pinned source. Full MMI replacement is not complete until every opcode in the pinned decoder table is accounted for and the active gameplay backend no longer depends on upstream MMI semantics.


## Implementation update — 2026-12-28

The Droidsx2 ALU now contains independent helpers for all five packed-halfword handlers. The Android CMake attach sequence also applies a patch that snapshots Rs/Rt before modifying HI/LO, routes each handler through the helpers, and preserves the existing HI/LO and destination-GPR lane mapping. Host tests cover signed products, wrapping subtraction, paired-product/complement behavior, and PDIVBW signed division edge cases. A dedicated CMake fixture checks handler replacement, snapshot ordering, and patch idempotence.

This work is **implemented but not yet certified complete**: the new host tests, CMake patch test, Android Debug/Release build, and device-level differential validation must pass before the matrix can mark the group fully migrated.
