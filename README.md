# riscv-ime-examples

IME intrinsics examples. Each source file is one self-contained example
for one operation, VLEN and LMUL, and builds into its own ELF.

## Requirements

- GNU Make and a POSIX shell.
- [Apptainer](https://apptainer.org/).
- The IME SDK Apptainer image, SDK version 2026.10.14 or later (see
  [Get the SDK](#get-the-sdk)). It holds the cross compiler and
  `qemu-riscv64` with IME. Tell the wrappers in `tools/` where it is:

  ```sh
  export SDK_SIF=/path/to/riscv-ime-sdk-openchip-v<version>.sif
  ```

The examples are RV64 only: the SDK image has no RV32 toolchain.

## Get the SDK

The SDK is [Openchip-Software/riscv-ime-sdk](https://github.com/Openchip-Software/riscv-ime-sdk):
the RISC-V IME cross toolchain (GCC, binutils, GDB, glibc), QEMU and the
Sail model, as an OCI image and an Apptainer image. Each release is tagged
`openchip-v<version>`; see its
[releases](https://github.com/Openchip-Software/riscv-ime-sdk/releases).

To build the Apptainer image, check out a release tag and run `make`, as
the SDK [README](https://github.com/Openchip-Software/riscv-ime-sdk#readme)
describes (it needs Docker with Buildx). `make` writes
`riscv-ime-sdk-openchip-v<version>.sif` to the SDK repository root:

```sh
git clone --branch openchip-v2026.10.14 https://github.com/Openchip-Software/riscv-ime-sdk.git
make -C riscv-ime-sdk
export SDK_SIF=$PWD/riscv-ime-sdk/riscv-ime-sdk-openchip-v2026.10.14.sif
```

Report SDK problems (compiler, binutils, QEMU) in the SDK repository.
Report problems with these examples here.

## Build and run

```sh
make run                          # build and run all examples
make run FILTER=vmmacc-V512       # only examples whose name contains "vmmacc-V512"
make run FILTER=vmtl-vmtts-V256-m1
make -j8                          # build only, into build/
make clean
```

Each example runs as
`qemu-riscv64 -cpu rv64,v=true,vlen=<VLEN>,x-zvvm=true`, with the VLEN
from its file name. It prints PASS or FAIL. Exit codes: 0 pass, 1 fail,
77 skip (wrong VLEN or lambda not supported). `make run` ends with a
summary and fails if any example failed.

To run one ELF by hand:

```sh
tools/qemu-riscv64 -cpu rv64,v=true,vlen=512,x-zvvm=true build/test-vmmacc-V512-m2.elf
```

To see the IME instructions that the compiler generates, interleaved
with the source:

```sh
make disasm FILTER=vmmacc-V512-m2     # writes build/test-vmmacc-V512-m2.dis
grep -E 'vmmacc|vmtl|vmts' build/test-vmmacc-V512-m2.dis
```

## Examples

`src/test-<op>-V<vlen>-m<lmul>.cxx`, for VLEN 256, 512 and 16384 and
LMUL 1 and 2:

| op           | What it does                                                     |
|--------------|------------------------------------------------------------------|
| `vmmacc`     | `__riscv_vmmacc_vv_i32m<MUL_C>[_lm<LMUL>]`: C += A·Bᵀ, int32, random A, B, C |
| `vmttl-vmts` | `__riscv_vmttl_v_i32m<LMUL>` -> `__riscv_vmts_v_i32m<LMUL>`: transposed copy |
| `vmtl-vmtts` | `__riscv_vmtl_v_i32m<LMUL>` -> `__riscv_vmtts_v_i32m<LMUL>`: transposed copy |

Every example follows the same steps. It checks the VLEN, sets lambda once
with `lambda_set()` from `include/vtype.h`, fills its inputs with
pseudo-random values, calls the intrinsics, and checks the result with a
plain scalar loop. The comment at the top of each file gives the tile
sizes.

lambda is the smallest power of two that keeps the int32 C tile within
8 registers:

| VLEN  | lambda | M  | MUL_C |
|-------|--------|----|-------|
| 256   | 1      | 8  | 8     |
| 512   | 2      | 8  | 4     |
| 16384 | 8      | 64 | 8     |

To add an example, copy the closest file and change its constants. The
Makefile picks up every `src/test-<op>-V<vlen>-m<lmul>.cxx` file.

## Layout

| Path        | Contents                                         |
|-------------|--------------------------------------------------|
| `src/`      | The examples, one per file                       |
| `include/`  | `vtype.h`: vtype access and `lambda_set()`       |
| `tools/`    | Wrappers that run SDK tools in the image         |
| `Makefile`  | Build, run and disassemble                       |

## Toolchain

`tools/` holds symlinks to `sdk-exec`, which runs the SDK tool of the
same name in the Apptainer image `$SDK_SIF`. To run any other tool in
the image, use `tools/sdk-exec <tool> [args...]`.

The image may not mount the file system that holds the repository, so
`sdk-exec` binds the repository root (also at its symlinked path, if you
reached it through a symlink). To bind other paths, set `SDK_BIND` to a
colon-separated list.

To use SDK tools installed on the host instead of the image:

```sh
make run CROSS=riscv64-openchip-linux-gnu- QEMU=qemu-riscv64
```

`MARCH` (default `rv64gcv_zvmma_zbb`) and `CXXFLAGS` (default `-O2 -g`)
can be overridden the same way.

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| `SDK_SIF is not set` | `export SDK_SIF=/path/to/riscv-ime-sdk-openchip-v<version>.sif` (see *Get the SDK*) |
| `apptainer not found in PATH` | Install Apptainer, or use host tools (see *Toolchain*). |
| `No such file or directory` for a source or output file | The image cannot see that path. Add it to `SDK_BIND`. |
| `SKIP: needs VLEN=...` | The example ran at a VLEN that is not the one in its name. Use `vlen=<VLEN>` from the file name. |

## License

Apache License 2.0. See [LICENSE](LICENSE).
