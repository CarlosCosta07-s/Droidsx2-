# Native test and BIOS diagnostic tools

Build the native core tests and the optional BIOS trace utility:

```bash
cmake -S native-tests -B build/native-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/native-tests --parallel
ctest --test-dir build/native-tests --output-on-failure
```

The host diagnostic accepts a BIOS file selected and supplied by the user:

```bash
./build/native-tests/droidsx2_bios_trace /path/to/your/BIOS.bin 100000
```

The second argument is an optional instruction limit. It defaults to 100,000 and is capped at the same one-million-instruction limit as the native runner. Output is CSV: each row records the instruction index, PC, opcode, next PC, delay-slot state, step status, memory fault, COP0 exception code, and exception vector. A final comment row records the stop reason and final PC.

This utility runs the current partial EE interpreter. It is intended to identify the earliest unsupported instruction or memory/bus fault in a user-provided BIOS. It does not imply that the BIOS boots successfully, and its timer advancement uses the same provisional one-cycle-per-instruction approximation as the current runner. BIOS files are not included in the repository, test fixtures, build artifacts, or CI.
