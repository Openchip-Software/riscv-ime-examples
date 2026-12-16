# IME examples: one ELF per src/test-<op>-V<vlen>-m<lmul>.cxx.
#
#   make                         build all examples into build/
#   make run                     build and run all examples
#   make run FILTER=vmmacc-V512  only examples whose name contains FILTER
#   make disasm                  build/<name>.dis: disassembly with source
#   make sail                    build/<name>.sail.elf: bare-metal builds for Sail
#   make run-sail                build and run them in the Sail model
#   make clean
#
# Tools found in PATH are used first: host-installed SDK tools or the
# rv-toolchain-wrapper (https://github.com/Openchip-Software/rv-toolchain-wrapper).
# If riscv64-openchip-linux-gnu-g++ (or qemu-riscv64) is not in PATH, the
# copy of that wrapper in tools/ runs it in the SDK image (needs
# RV_CONTAINER_IMAGE: a .sif file or a Docker/Podman image). To force a choice:
#   make run CROSS=tools/riscv64-openchip-linux-gnu- QEMU=tools/qemu-riscv64

TRIPLE   := riscv64-openchip-linux-gnu-
in_path   = $(shell command -v $(1) 2>/dev/null)
CROSS    ?= $(if $(call in_path,$(TRIPLE)g++),$(TRIPLE),tools/$(TRIPLE))
CXX      := $(CROSS)g++
OBJDUMP  := $(CROSS)objdump
QEMU     ?= $(if $(call in_path,qemu-riscv64),qemu-riscv64,tools/qemu-riscv64)
SAIL     ?= tools/sail-riscv64
MARCH    ?= rv64gcv_zvmma_zbb
CXXFLAGS ?= -O2 -g

ELFS := $(patsubst src/%.cxx,build/%.elf,$(wildcard src/test-*.cxx))
SEL  := $(strip $(if $(FILTER),$(foreach e,$(ELFS),$(if $(findstring $(FILTER),$(e)),$(e))),$(ELFS)))

# Sail runs bare-metal programs: link the example with a small runtime
# (start-up code, printf and exit through HTIF) at the Sail RAM address.
SAIL_RT       := tools/sail/crt0.S tools/sail/htif.c
SAIL_CXXFLAGS := -mcmodel=medany -ffreestanding -fno-builtin-printf \
                 -fno-exceptions -fno-asynchronous-unwind-tables \
                 -nostdlib -nostartfiles -static -T tools/sail/link.ld \
                 -Wl,--no-warn-rwx-segments

all: $(ELFS)

build/%.elf: src/%.cxx include/vtype.h
	@mkdir -p build
	$(CXX) -march=$(MARCH) $(CXXFLAGS) -static -Iinclude -o $@ $<

build/%.sail.elf: src/%.cxx include/vtype.h $(SAIL_RT) tools/sail/link.ld
	@mkdir -p build
	$(CXX) -march=$(MARCH) $(CXXFLAGS) $(SAIL_CXXFLAGS) -Iinclude -o $@ \
	  tools/sail/crt0.S -x c tools/sail/htif.c -x none $< -lgcc

sail: $(SEL:.elf=.sail.elf)

build/%.dis: build/%.elf
	$(OBJDUMP) -d -S --no-show-raw-insn $< > $@

disasm: $(SEL:.elf=.dis)

# Each example runs at the VLEN in its name. Exit codes: 0 pass, 1 fail,
# 77 skip.
run:      RUNNER = $(QEMU) -cpu rv64,v=true,vlen=$$vlen,x-zvvm=true
run-sail: RUNNER = $(SAIL) --vlen $$vlen
run: $(SEL)
run-sail: $(SEL:.elf=.sail.elf)
run run-sail:
	@[ -n "$^" ] || { echo "no example matches '$(FILTER)'"; exit 2; }
	@pass=0; fail=0; skip=0; \
	for elf in $^; do \
	  vlen=$${elf##*-V}; vlen=$${vlen%%-m*}; \
	  $(RUNNER) $$elf; \
	  case $$? in \
	    0)  pass=$$((pass + 1)) ;; \
	    77) skip=$$((skip + 1)) ;; \
	    *)  fail=$$((fail + 1)) ;; \
	  esac; \
	done; \
	echo "$$pass passed, $$fail failed, $$skip skipped"; \
	[ $$fail -eq 0 ]

clean:
	rm -rf build

.PHONY: all run sail run-sail disasm clean
