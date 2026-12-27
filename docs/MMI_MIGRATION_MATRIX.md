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
| Funnel shift | QFSRV | Routed in this change |
| Scalar extended HI/LO arithmetic | MADD, MADDU, MADD1, MADDU1, MULT1, MULTU1, DIV1, DIVU1 | Routed through EeIntegerAlu |

## Remaining MMI arithmetic requiring migration

| Group | Instructions/helpers | Main compatibility concerns |
|---|---|---|
| Packed word arithmetic | PMADDW, PMSUBW, PMULTW, PDIVW, PMADDUW, PMULTUW, PDIVUW | two 32-bit lanes, independent HI/LO banks, divide-by-zero and INT_MIN/-1 |
| Packed halfword arithmetic | PMADDH, PMSUBH, PMULTH, PHMADH, PHMSBH, PDIVBW | eight lanes, accumulator word mapping, undocumented side effects and signed division |
| Runtime completion | MMI dispatch integration and differential execution | instruction dispatch, source/destination aliasing, cycle/timing behavior and exceptions |

## Completion criteria

An instruction is only marked complete after:
1. The Droidsx2 helper matches an independent reference over edge cases and deterministic sweeps.
2. The upstream handler is patched to use the helper while preserving its architectural side effects.
3. The CMake patch test proves application and idempotence against the pinned source.
4. Host tests and Android build pass.
5. Runtime differential tests cover register state and gameplay before removing the remaining upstream dependency.

The next migration unit after QFSRV is the packed word HI/LO family, followed by packed halfword multiply/accumulate/divide. Full MMI replacement is not complete until every opcode in the pinned decoder table is accounted for and the active gameplay backend no longer depends on upstream MMI semantics.
