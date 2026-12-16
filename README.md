# riscv-ime-examples

IME intrinsics examples. Each source file is one self-contained example
for one operation, VLEN and LMUL, and builds into its own ELF.

## Requirements

- GNU Make and a POSIX shell.
- The IME SDK, version 2026.12.10 or later (see
  [Get the SDK](#get-the-sdk)). It contains the cross compiler and
  `qemu-riscv64` with IME. The Makefile looks for the tools in this order
  (see [Toolchain](#toolchain)):
  1. `riscv64-openchip-linux-gnu-g++` and `qemu-riscv64` in `PATH`, for
     example from
     [rv-toolchain-wrapper](https://github.com/Openchip-Software/rv-toolchain-wrapper)
     or a host install;
  2. the copy of the rv-toolchain-wrapper script in `tools/`.

  Either way, tell the wrapper which SDK image to use, an Apptainer `.sif`
  file (needs [Apptainer](https://apptainer.org/)) or a Docker/Podman
  image:

  ```sh
  export RV_CONTAINER_IMAGE=/abs/path/to/riscv-ime-sdk-openchip-v<version>.sif
  # or
  export RV_CONTAINER_IMAGE=<registry>/<sdk-image>:<tag>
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
export RV_CONTAINER_IMAGE=$PWD/riscv-ime-sdk/riscv-ime-sdk-openchip-v2026.10.14.sif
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

To run one ELF by hand (use `tools/qemu-riscv64` if `qemu-riscv64` is not
in `PATH`):

```sh
qemu-riscv64 -cpu rv64,v=true,vlen=512,x-zvvm=true build/test-vmmacc-V512-m2.elf
```

To see the IME instructions that the compiler generates, interleaved
with the source:

```sh
make disasm FILTER=vmmacc-V512-m2     # writes build/test-vmmacc-V512-m2.dis
grep -E 'vmmacc|vmtl|vmts' build/test-vmmacc-V512-m2.dis
```

## Run in the Sail model

The SDK image (Apptainer or OCI) also holds the Sail RISC-V model
(`sail_riscv_sim`) with the IME extensions. Sail simulates a bare-metal
machine, not a Linux process, so the examples are built a second time
for it, as `build/<name>.sail.elf`: linked at the Sail RAM address with
a small runtime in `tools/sail/` (start-up code, `printf` and `exit`
through HTIF). The sources are the same.

```sh
make sail                         # build all examples for Sail
make run-sail FILTER=-V256        # build and run in Sail
tools/sail-riscv64 --vlen 512 build/test-vmmacc-V512-m2.sail.elf
```

`tools/sail-riscv64` runs `sail_riscv_sim` with VLEN set by `--vlen`, the
IME extensions Zvvmm, Zvvmtls and Zvvmttls enabled and
`--enable-experimental-extensions` (Sail accepts the lambda field of
`vtype` only with it). Other options, such as `--trace-instr`, go to
`sail_riscv_sim`. Its exit status is the example's exit code, as with
QEMU. A trap prints `mcause`, `mepc` and `mtval` and exits with 3.

Sail is much slower than QEMU: a VLEN=16384 example takes minutes.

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
| `tools/`    | Fallback: copy of rv-toolchain-wrapper; `sail-riscv64` |
| `tools/sail/` | Bare-metal runtime and linker script for Sail  |
| `Makefile`  | Build, run and disassemble                       |

## Toolchain

The Makefile uses tools found in `PATH` first:

- `CROSS` is `riscv64-openchip-linux-gnu-` if
  `riscv64-openchip-linux-gnu-g++` is in `PATH`, else
  `tools/riscv64-openchip-linux-gnu-`.
- `QEMU` is `qemu-riscv64` if it is in `PATH`, else `tools/qemu-riscv64`.
- `tools/sail-riscv64` uses `sail_riscv_sim` if it is in `PATH`, else
  `tools/sail_riscv_sim`. rv-toolchain-wrapper has no `sail_riscv_sim`
  link, so Sail normally runs through `tools/`.

The two are chosen independently. The recommended way to get them into
`PATH` is
[rv-toolchain-wrapper](https://github.com/Openchip-Software/rv-toolchain-wrapper),
which runs the SDK tools in a container:

```sh
export RV_CONTAINER_IMAGE=/abs/path/to/riscv-ime-sdk-openchip-v<version>.sif
export PATH=/path/to/rv-toolchain-wrapper/bin:$PATH
```

The wrapper picks the backend from `RV_CONTAINER_IMAGE`:

- a value ending in `.sif` runs `singularity exec` (Apptainer);
- anything else is a Docker/Podman image. The runtime is
  `$RV_CONTAINER_RUNTIME` (`docker` or `podman`), else the first of
  `docker`, `podman` in `PATH`. The current directory is mounted at the
  same path.

With a Docker/Podman image, the wrapper sets `PATH` in the container
itself. Versions of rv-toolchain-wrapper without Sail support leave out
`/opt/openchip/sail/bin`, so `sail_riscv_sim` is not found: update the
wrapper, or take it out of `PATH` so that `tools/` is used.

Use an absolute path for a `.sif` image: the wrapper passes it to
Apptainer as is, so a relative path is resolved against the directory
`make` runs in. With Docker/Podman only the current directory is
mounted, so run `make` from the repository root.

### Fallback: tools/

`tools/rv-wrapper.py` is an unmodified copy of `bin/rv-wrapper.py` from
rv-toolchain-wrapper, from the version with Sail support. The compiler, `objdump`, `qemu-riscv64` and
`sail_riscv_sim` entries in `tools/` are symlinks to it; it runs the SDK
tool named like the symlink. To expose another SDK tool, add a symlink:
`ln -s rv-wrapper.py tools/<tool>`. `tools/sail-riscv64` and
`tools/sail/` belong to this repository (see *Run in the Sail model*).

To force a choice, set `CROSS` and `QEMU` on the command line, for
example to use `tools/` even when the tools are in `PATH`:

```sh
make run CROSS=tools/riscv64-openchip-linux-gnu- QEMU=tools/qemu-riscv64
```

`MARCH` (default `rv64gcv_zvmma_zbb`) and `CXXFLAGS` (default `-O2 -g`)
can be overridden the same way.

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| `No RV_CONTAINER_IMAGE set` | `export RV_CONTAINER_IMAGE=/abs/path/to/riscv-ime-sdk-openchip-v<version>.sif` or a Docker/Podman image (see *Get the SDK*) |
| `no container runtime found` | Install Docker or Podman, or set `RV_CONTAINER_RUNTIME`. |
| `exec: "sail_riscv_sim": executable file not found in $PATH` | The wrapper in `PATH` predates Sail support, or the image has no Sail (see *Toolchain*). |
| `singularity`: no such file | Install Apptainer (it provides `singularity`), or use a Docker/Podman image. |
| `lstat .../<name>.sif: no such file or directory` | `RV_CONTAINER_IMAGE` is a relative path. Set it to the absolute path of the image. |
| `No such file or directory` for a source or output file | The container cannot see that path. Keep sources and outputs under the repository and run `make` from its root. |
| `Cannot load segment ... does not lie within any defined memory region` | `tools/sail-riscv64` got a Linux ELF. Run `build/<name>.sail.elf` (see *Run in the Sail model*). |
| `SKIP: needs VLEN=...` | The example ran at a VLEN that is not the one in its name. Use `vlen=<VLEN>` from the file name. |

## License

Apache License 2.0. See [LICENSE](LICENSE).
