# IME examples: one ELF per src/test-<op>-V<vlen>-m<lmul>.cxx.
#
#   make                         build all examples into build/
#   make run                     build and run all examples
#   make run FILTER=vmmacc-V512  only examples whose name contains FILTER
#   make disasm                  build/<name>.dis: disassembly with source
#   make clean
#
# By default the tools run in the SDK image through tools/ (needs SDK_SIF).
# To use tools installed on the host instead:
#   make run CROSS=riscv64-openchip-linux-gnu- QEMU=qemu-riscv64

CROSS    ?= tools/riscv64-openchip-linux-gnu-
CXX      := $(CROSS)g++
OBJDUMP  := $(CROSS)objdump
QEMU     ?= tools/qemu-riscv64
MARCH    ?= rv64gcv_zvmma_zbb
CXXFLAGS ?= -O2 -g

ELFS := $(patsubst src/%.cxx,build/%.elf,$(wildcard src/test-*.cxx))
SEL  := $(strip $(if $(FILTER),$(foreach e,$(ELFS),$(if $(findstring $(FILTER),$(e)),$(e))),$(ELFS)))

all: $(ELFS)

build/%.elf: src/%.cxx include/vtype.h
	@mkdir -p build
	$(CXX) -march=$(MARCH) $(CXXFLAGS) -static -Iinclude -o $@ $<

build/%.dis: build/%.elf
	$(OBJDUMP) -d -S --no-show-raw-insn $< > $@

disasm: $(SEL:.elf=.dis)

# Each example runs at the VLEN in its name. Exit codes: 0 pass, 1 fail,
# 77 skip.
run: $(SEL)
	@[ -n "$(SEL)" ] || { echo "no example matches '$(FILTER)'"; exit 2; }
	@pass=0; fail=0; skip=0; \
	for elf in $(SEL); do \
	  vlen=$${elf##*-V}; vlen=$${vlen%%-m*}; \
	  $(QEMU) -cpu rv64,v=true,vlen=$$vlen,x-zvvm=true $$elf; \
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

.PHONY: all run disasm clean
