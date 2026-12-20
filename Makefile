# Make's no-argument build should use the complete build target.
.DEFAULT_GOAL := all

# =========================
# Compilers
# =========================
CC32 = i686-elf-gcc
CC64 = x86_64-elf-gcc
AS32 = i686-elf-as
AS64 = x86_64-elf-as
RUSTC ?= rustc
RUST_EDITION ?= 2021
RUST_TARGETS_DIR := build/rust_targets
# Check json file for i686 flags
RUST_TARGET_BOOT32 := $(RUST_TARGETS_DIR)/i686-unknown-none.json
RUST_TARGET_KERNEL64 := x86_64-unknown-none
RUST32 = $(RUSTC) +nightly --target $(RUST_TARGET_BOOT32) -Z unstable-options
RUST64 = $(RUSTC) --target $(RUST_TARGET_KERNEL64)
# =========================
# Flags
# =========================
CFLAGS_COMMON = -Iinclude -Ibuild/c-bindings/include -O2 -ffreestanding -Wall -Wextra
CFLAGS_BOOT32 = $(CFLAGS_COMMON) -mno-sse -mno-sse2 -mno-mmx -msoft-float -fno-builtin
CFLAGS_KERNEL64 = $(CFLAGS_COMMON) -mno-red-zone -mcmodel=kernel

# Rust equivalents for the C architecture settings. Rust crates targeting
# either freestanding target must use #![no_std]. The i686 soft-float setting
# lives in its target spec because it changes the target ABI.
RUSTFLAGS_COMMON = -C opt-level=2 -C panic=abort -C relocation-model=static
RUSTFLAGS_BOOT32 = $(RUSTFLAGS_COMMON) -C target-cpu=i686
RUSTFLAGS_KERNEL64 = $(RUSTFLAGS_COMMON) -C no-redzone=yes -C code-model=kernel

# Separate flags for special libraries
CFLAGS_LIBFS = $(CFLAGS_COMMON) -mno-red-zone
CFLAGS_LIBK = $(CFLAGS_KERNEL64)

ASFLAGS_COMMON = -Iinclude
ASFLAGS_BOOT32 = $(ASFLAGS_COMMON)
ASFLAGS_KERNEL64 = $(ASFLAGS_COMMON)

# Separate ASM flags for special libraries
ASFLAGS_LIBFS = $(ASFLAGS_COMMON)
ASFLAGS_LIBK = $(ASFLAGS_KERNEL64)

LDFLAGS_BOOT32 = -T boot32/linker.ld -ffreestanding -nostdlib
LDFLAGS_KERNEL64 = -T kernel64/linker.ld -ffreestanding -mno-red-zone -nostdlib
LDFLAGS_BOOT32_POSTFIX = -lgcc
LDFLAGS_KERNEL64_POSTFIX = -lgcc

# Separate linker flags for special libraries
LDFLAGS_LIBFS = rcs
LDFLAGS_LIBK = rcs

# =========================
# Rust bindings
# =========================

BINDGEN ?= bindgen
RUST_BINDINGS_ROOT := build/rust-bindings
RUST_BINDINGS_DIR := $(RUST_BINDINGS_ROOT)/kernel64
KERNEL64_HEADERS := $(shell find include/kernel64 -type f -name "*.h")
KERNEL64_HEADER_DIRS := $(sort $(patsubst %/,%,$(dir $(KERNEL64_HEADERS))))
RUST_BINDING_SRCS := $(patsubst include/kernel64/%.h,$(RUST_BINDINGS_DIR)/%.rs,$(KERNEL64_HEADERS))
KERNEL64_INLINE_HEADERS := $(shell rg -l 'static[[:space:]]+inline' include/kernel64 -g "*.h")
RUST_WRAPPER_C_SRCS := $(patsubst include/kernel64/%.h,$(RUST_BINDINGS_DIR)/%.c,$(KERNEL64_INLINE_HEADERS))
RUST_WRAPPER_OBJS := $(patsubst %.c,%.o,$(RUST_WRAPPER_C_SRCS))
RUST_MODULE_TARGETS := $(foreach d,$(KERNEL64_HEADER_DIRS),$(if $(filter include/kernel64,$(d)),$(RUST_BINDINGS_DIR)/lib.rs,$(RUST_BINDINGS_DIR)/$(patsubst include/kernel64/%,%,$(d))/mod.rs))
RUST_BINDINGS := $(RUST_BINDINGS_DIR)/lib.rs
LIBK_BINDINGS_DIR := $(RUST_BINDINGS_ROOT)/libk
LIBK_HEADERS := $(shell find include/libk -type f -name "*.h")
LIBK_HEADER_DIRS := $(sort $(patsubst %/,%,$(dir $(LIBK_HEADERS))))
LIBFS_BINDINGS_DIR := $(RUST_BINDINGS_ROOT)/libfs
LIBFS_HEADERS := $(shell find include/libfs -type f -name "*.h")
LIBFS_HEADER_DIRS := $(sort $(patsubst %/,%,$(dir $(LIBFS_HEADERS))))
LIBK_RUST_BINDINGS := $(LIBK_BINDINGS_DIR)/lib.rs
LIBFS_RUST_BINDINGS := $(LIBFS_BINDINGS_DIR)/lib.rs
RUST_HEADERS_IN_DIR = $(foreach h,$(filter $(1)/%,$(KERNEL64_HEADERS)),$(if $(findstring /,$(patsubst $(1)/%,%,$(h))),,$(h)))
RUST_CHILD_DIRS = $(foreach d,$(filter $(1)/%,$(KERNEL64_HEADER_DIRS)),$(if $(findstring /,$(patsubst $(1)/%,%,$(d))),,$(d)))
RUST_KEYWORDS := as async await break const continue crate dyn else enum extern false fn for if impl in let loop match mod move mut pub ref return self Self static struct super trait true type unsafe use where while
RUST_IDENT = $(if $(filter $(1),$(RUST_KEYWORDS)),r#$(1),$(1))

# =========================
# Source discovery
# =========================

# Boot32 sources
#BOOT32_C_SRCS := $(wildcard boot32/*.c)
#BOOT32_S_SRCS := $(wildcard boot32/*.s)

BOOT32_BORROW_C_SRCS := kernel64/memory/bump.c

BOOT32_C_SRCS := $(shell find boot32 -name "*.c")
BOOT32_S_SRCS := $(shell find boot32 -name "*.s")

# Kernel64 sources
#KERNEL64_C_SRCS := $(wildcard kernel64/*.c)
#KERNEL64_S_SRCS := $(wildcard kernel64/*.s)

KERNEL64_C_SRCS := $(shell find kernel64 -name "*.c")
KERNEL64_S_SRCS := $(shell find kernel64 -name "*.s")


# =========================
# Special library sources
# =========================

# common/libfs compiled separately
LIBFS_C_SRCS := $(shell find common/libfs -name "*.c")
LIBFS_S_SRCS := $(shell find common/libfs -name "*.s")

# kernel64/libk compiled separately
LIBK_C_SRCS := $(shell find kernel64/libk -name "*.c")
LIBK_S_SRCS := $(shell find kernel64/libk -name "*.s")

# =========================
# Driver sources
# =========================

DRIVER_C_SRCS := $(shell find drivers -name "*.c")
DRIVER_S_SRCS := $(shell find drivers -name "*.s")
DRIVER_RUST_SRCS := $(shell find drivers -name "*.rs")
DRIVER_SRCS := $(DRIVER_C_SRCS) $(DRIVER_S_SRCS) $(DRIVER_RUST_SRCS)
DRIVER_DIRS := $(sort $(patsubst %/,%,$(dir $(DRIVER_SRCS))))
DRIVER_RUST_DIRS := $(sort $(patsubst %/,%,$(dir $(DRIVER_RUST_SRCS))))
driver_rust_root = $(if $(filter $(1)/lib.rs,$(DRIVER_RUST_SRCS)),$(1)/lib.rs,$(if $(filter 1,$(words $(filter $(1)/%,$(DRIVER_RUST_SRCS)))),$(filter $(1)/%,$(DRIVER_RUST_SRCS))))
DRIVER_RUST_ROOTS := $(foreach d,$(DRIVER_RUST_DIRS),$(call driver_rust_root,$(d)))
DRIVER_RUST_DIRS_WITHOUT_ROOT := $(foreach d,$(DRIVER_RUST_DIRS),$(if $(filter $(d)/lib.rs,$(DRIVER_RUST_SRCS)),,$(if $(filter 1,$(words $(filter $(d)/%,$(DRIVER_RUST_SRCS)))),,$(d))))

ifneq ($(strip $(DRIVER_RUST_DIRS_WITHOUT_ROOT)),)
$(error Rust driver directories with multiple source files need a lib.rs crate root: $(DRIVER_RUST_DIRS_WITHOUT_ROOT))
endif

# C headers exported by Rust drivers: build/c-bindings/include/drivers/<parent>/<driver>.h
CBINDGEN ?= cbindgen
DRIVER_C_HEADERS_DIR := build/c-bindings/include/drivers
CBINDGEN_CONFIG := build/c-bindings/cbindgen.toml
driver_c_header = build/c-bindings/include/drivers/$(patsubst drivers/%,%,$(dir $(patsubst %/,%,$(dir $(1)))))$(notdir $(patsubst %/,%,$(dir $(1)))).h
DRIVER_C_HEADERS := $(foreach src,$(DRIVER_RUST_ROOTS),$(call driver_c_header,$(src)))
DRIVER_C_OBJS := \
	$(patsubst drivers/%.c,build/drivers/boot32/%.o,$(DRIVER_C_SRCS)) \
	$(patsubst drivers/%.c,build/drivers/kernel64/%.o,$(DRIVER_C_SRCS))

define DRIVER_C_HEADER_template
$(call driver_c_header,$(1)): $(1) $$(filter $$(dir $(1))%,$$(DRIVER_RUST_SRCS)) $$(CBINDGEN_CONFIG)
	@mkdir -p $$(dir $$@)
	$$(CBINDGEN) $$< --crate $$(notdir $$(patsubst %/,%,$$(dir $(1)))) --lang c --config $$(CBINDGEN_CONFIG) --output $$@
endef

$(foreach src,$(DRIVER_RUST_ROOTS),$(eval $(call DRIVER_C_HEADER_template,$(src))))

$(CBINDGEN_CONFIG): Makefile
	@mkdir -p $(dir $@)
	@printf '%s\n' 'no_includes = true' 'sys_includes = ["stdbool.h", "stdint.h"]' > $@

$(DRIVER_C_OBJS): $(DRIVER_C_HEADERS)

# Kernel64 uses every discovered driver. Boot32 is intentionally opt-in.
BOOT32_DRIVER_DIRS := drivers/video/vga
KERNEL64_DRIVER_DIRS := $(DRIVER_DIRS)

BOOT32_DRIVER_ARCHIVES := $(foreach d,$(BOOT32_DRIVER_DIRS),build/drivers/boot32/$(patsubst drivers/%,%,$(d)).a)
KERNEL64_DRIVER_ARCHIVES := $(foreach d,$(KERNEL64_DRIVER_DIRS),build/drivers/kernel64/$(patsubst drivers/%,%,$(d)).a)

# =========================
# Common sources (excluding libfs)
# =========================

COMMON_C_SRCS := $(shell find common -name "*.c" ! -path "common/libfs/*")
COMMON_S_SRCS := $(shell find common -name "*.s" ! -path "common/libfs/*")

# =========================
# Kernel64 sources (excluding libk)
# =========================

KERNEL64_CORE_C_SRCS := $(filter-out $(LIBK_C_SRCS), $(KERNEL64_C_SRCS))
KERNEL64_CORE_S_SRCS := $(filter-out $(LIBK_S_SRCS), $(KERNEL64_S_SRCS))

# =========================
# Object mapping
# =========================

BOOT32_OBJS := \
	$(patsubst kernel64/%.c, build/boot32/kernel64/%.o, $(BOOT32_BORROW_C_SRCS)) \
	$(patsubst boot32/%.c, build/boot32/%.o, $(BOOT32_C_SRCS)) \
	$(patsubst boot32/%.s, build/boot32/%.o, $(BOOT32_S_SRCS)) \
	$(patsubst common/%.c, build/boot32/common/%.o, $(COMMON_C_SRCS)) \
	$(patsubst common/%.s, build/boot32/common/%.o, $(COMMON_S_SRCS))

KERNEL64_OBJS := \
	$(patsubst kernel64/%.c, build/kernel64/%.o, $(KERNEL64_CORE_C_SRCS)) \
	$(patsubst kernel64/%.s, build/kernel64/%.o, $(KERNEL64_CORE_S_SRCS)) \
	$(patsubst common/%.c, build/kernel64/common/%.o, $(COMMON_C_SRCS)) \
	$(patsubst common/%.s, build/kernel64/common/%.o, $(COMMON_S_SRCS))

KERNEL64_OBJS += $(RUST_WRAPPER_OBJS)

# =========================
# Separate library object mapping
# =========================

LIBFS_OBJS := \
	$(patsubst common/libfs/%.c, build/libfs/%.o, $(LIBFS_C_SRCS)) \
	$(patsubst common/libfs/%.s, build/libfs/%.o, $(LIBFS_S_SRCS))

LIBK_OBJS := \
	$(patsubst kernel64/libk/%.c, build/libk/%.o, $(LIBK_C_SRCS)) \
	$(patsubst kernel64/libk/%.s, build/libk/%.o, $(LIBK_S_SRCS))

# =========================
# Library outputs
# =========================

LIBFS_ARCHIVE = build/libfs.a
LIBK_ARCHIVE = build/libk.a

# Preserve generated bindings for `make clean`; `make clean all` opts into a
# complete binding cleanup before rebuilding.
CLEAN_BINDING_DIRS :=
ifneq ($(filter clean,$(MAKECMDGOALS)),)
ifneq ($(filter all,$(MAKECMDGOALS)),)
CLEAN_BINDING_DIRS := build/rust-bindings build/c-bindings
endif
endif

# =========================
# Targets
# =========================

all: bindings-ready
	$(MAKE) build-all

bindings-ready: $(RUST_BINDINGS) $(LIBK_RUST_BINDINGS) $(LIBFS_RUST_BINDINGS) $(DRIVER_C_HEADERS)

build-all: $(LIBFS_ARCHIVE) $(LIBK_ARCHIVE) build/boot32.elf build/kernel64.elf $(RUST_TARGET_BOOT32)

rust-bindings: $(RUST_BINDINGS) $(LIBK_RUST_BINDINGS) $(LIBFS_RUST_BINDINGS)
rb: rust-bindings

rust-bindings-rebuild:
	$(MAKE) -B rust-bindings
rbr: rust-bindings-rebuild

rust-bindings-clean:
	rm -rf build/rust-bindings
rbc: rust-bindings-clean

c-headers: $(DRIVER_C_HEADERS)
cb: c-headers

c-headers-rebuild:
	$(MAKE) -B c-headers
cbr: c-headers-rebuild

c-headers-clean:
	rm -rf build/c-bindings
cbc: c-headers-clean

$(RUST_TARGET_BOOT32): Makefile
	@mkdir -p $(dir $@)
	@printf '%s\n' '{' \
		'  "llvm-target": "i686-unknown-none",' \
		'  "arch": "x86",' \
		'  "data-layout": "e-m:e-p:32:32-f64:32:64-f80:32-n8:16:32-S128",' \
		'  "target-pointer-width": 32,' \
		'  "target-c-int-width": 32,' \
		'  "os": "none",' \
		'  "vendor": "unknown",' \
		'  "executables": true,' \
		'  "linker-flavor": "gnu-cc",' \
		'  "linker": "i686-elf-gcc",' \
		'  "panic-strategy": "abort",' \
		'  "disable-redzone": true,' \
		'  "rustc-abi": "softfloat",' \
		'  "features": "+soft-float,-mmx,-sse,-sse2",' \
		'  "relocation-model": "static",' \
		'  "position-independent-executables": false' \
		'}' > $@

# =========================
# Linking
# =========================

build/boot32.elf: $(BOOT32_OBJS) $(BOOT32_DRIVER_ARCHIVES)
	$(CC32) $(LDFLAGS_BOOT32) $^ $(LDFLAGS_BOOT32_POSTFIX) -o $@

build/kernel64.elf: $(KERNEL64_OBJS) $(LIBFS_ARCHIVE) $(LIBK_ARCHIVE) $(KERNEL64_DRIVER_ARCHIVES)
	$(CC64) $(LDFLAGS_KERNEL64) $(KERNEL64_OBJS) $(LIBFS_ARCHIVE) $(LIBK_ARCHIVE) $(KERNEL64_DRIVER_ARCHIVES) \
 $(LDFLAGS_KERNEL64_POSTFIX) -o $@

# Each driver directory gets its own archive and architecture-specific objects.
define DRIVER_ARCHIVE_template
DRIVER_OBJS_$(1)_$(subst /,_,$(2)) := $$(patsubst drivers/%.c,build/drivers/$(1)/%.o,$$(filter $(2)/%.c,$$(DRIVER_C_SRCS))) $$(patsubst drivers/%.s,build/drivers/$(1)/%.o,$$(filter $(2)/%.s,$$(DRIVER_S_SRCS))) $$(patsubst drivers/%.rs,build/drivers/$(1)/%.o,$$(filter $(2)/%,$$(DRIVER_RUST_ROOTS)))
build/drivers/$(1)/$(patsubst drivers/%,%,$(2)).a: $$(DRIVER_OBJS_$(1)_$(subst /,_,$(2)))
	@mkdir -p $$(dir $$@)
	ar rcs $$@ $$^
endef

$(foreach d,$(BOOT32_DRIVER_DIRS),$(eval $(call DRIVER_ARCHIVE_template,boot32,$(d))))
$(foreach d,$(KERNEL64_DRIVER_DIRS),$(eval $(call DRIVER_ARCHIVE_template,kernel64,$(d))))

KERNEL64_DRIVER_RUST_ROOTS := $(filter $(foreach d,$(KERNEL64_DRIVER_DIRS),$(d)/%),$(DRIVER_RUST_ROOTS))
BOOT32_DRIVER_RUST_ROOTS := $(filter $(foreach d,$(BOOT32_DRIVER_DIRS),$(d)/%),$(DRIVER_RUST_ROOTS))

KERNEL64_BINDINGS_RLIB := $(RUST_BINDINGS_DIR)/libkernel64.rlib

$(KERNEL64_BINDINGS_RLIB): $(RUST_BINDINGS) Makefile
	$(RUST64) $(RUSTFLAGS_KERNEL64) -A nonstandard_style --edition=$(RUST_EDITION) --crate-name kernel64 --crate-type rlib -o $@ $<

define KERNEL64_RUST_DRIVER_template
build/drivers/kernel64/$(patsubst drivers/%.rs,%.o,$(1)): $(1) $$(filter $$(dir $(1))%,$$(DRIVER_RUST_SRCS)) $$(KERNEL64_BINDINGS_RLIB)
	@mkdir -p $$(dir $$@)
	$$(RUST64) $$(RUSTFLAGS_KERNEL64) --edition=$$(RUST_EDITION) --crate-name $$(subst -,_,$$(notdir $$(basename $(1)))) --crate-type lib --emit=obj --extern kernel64=$$(KERNEL64_BINDINGS_RLIB) -o $$@ $$<
endef

define BOOT32_RUST_DRIVER_template
build/drivers/boot32/$(patsubst drivers/%.rs,%.o,$(1)): $(1) $$(filter $$(dir $(1))%,$$(DRIVER_RUST_SRCS)) $$(RUST_TARGET_BOOT32)
	@mkdir -p $$(dir $$@)
	$$(RUST32) $$(RUSTFLAGS_BOOT32) --edition=$$(RUST_EDITION) --crate-name $$(subst -,_,$$(notdir $$(basename $(1)))) --crate-type lib --emit=obj -o $$@ $$<
endef

$(foreach src,$(KERNEL64_DRIVER_RUST_ROOTS),$(eval $(call KERNEL64_RUST_DRIVER_template,$(src))))
$(foreach src,$(BOOT32_DRIVER_RUST_ROOTS),$(eval $(call BOOT32_RUST_DRIVER_template,$(src))))

# Generate one bindgen module per header. The generated module tree mirrors
# include/kernel64, with each header represented by a Rust submodule.
$(RUST_BINDINGS_DIR)/%.rs: include/kernel64/%.h $(KERNEL64_HEADERS)
	@mkdir -p $(dir $@)
	$(BINDGEN) $< --use-core --ctypes-prefix core::ffi \
		--allowlist-file $< \
		$(if $(filter $<,$(KERNEL64_INLINE_HEADERS)),--wrap-static-fns --wrap-static-fns-path $(patsubst %.rs,%.c,$@),) \
		-- -Iinclude -I. -target x86_64-unknown-none > $@

# Bindgen emits wrapper C beside bindings that contain static inline functions.
$(RUST_WRAPPER_C_SRCS): $(RUST_BINDINGS_DIR)/%.c: $(RUST_BINDINGS_DIR)/%.rs
	@test -f $@

$(RUST_BINDINGS_DIR)/%.o: $(RUST_BINDINGS_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC64) $(CFLAGS_KERNEL64) -I. -c $< -o $@

define RUST_MODULE_template
$(if $(filter include/kernel64,$(1)),$(RUST_BINDINGS_DIR)/lib.rs,$(RUST_BINDINGS_DIR)/$(patsubst include/kernel64/%,%,$(1))/mod.rs): $$(foreach h,$$(call RUST_HEADERS_IN_DIR,$(1)),$$(patsubst include/kernel64/%.h,$$(RUST_BINDINGS_DIR)/%.rs,$$(h))) $$(foreach child,$$(call RUST_CHILD_DIRS,$(1)),$$(if $$(filter include/kernel64,$$(child)),$$(RUST_BINDINGS_DIR)/lib.rs,$$(RUST_BINDINGS_DIR)/$$(patsubst include/kernel64/%,%,$$(child))/mod.rs))
	@mkdir -p $$(dir $$@)
	$$(if $$(filter include/kernel64,$(1)),printf '#![no_std]\n' > $$@,: > $$@)
	$$(foreach h,$$(call RUST_HEADERS_IN_DIR,$(1)),printf 'pub mod $$(call RUST_IDENT,$$(basename $$(notdir $$(h))));\n' >> $$@;)
	$$(foreach child,$$(call RUST_CHILD_DIRS,$(1)),printf 'pub mod $$(call RUST_IDENT,$$(notdir $$(child)));\n' >> $$@;)
endef

$(foreach d,$(KERNEL64_HEADER_DIRS),$(eval $(call RUST_MODULE_template,$(d))))

# Generate one binding module per header and mirror nested include directories.
LIB_RUST_HEADERS_IN_DIR = $(foreach h,$(filter $(1)/%,$(2)),$(if $(findstring /,$(patsubst $(1)/%,%,$(h))),,$(h)))
LIB_RUST_CHILD_DIRS = $(foreach d,$(filter $(1)/%,$(2)),$(if $(findstring /,$(patsubst $(1)/%,%,$(d))),,$(d)))

define LIB_RUST_BINDING_template
$(3)/%.rs: include/$(1)/%.h $(4)
	@mkdir -p $$(dir $$@)
	$$(BINDGEN) $$< --use-core --ctypes-prefix core::ffi --allowlist-file $$< -- -Iinclude -I. -target x86_64-unknown-none > $$@
$(if $(filter include/$(1),$(5)),$(3)/lib.rs,$(3)/$(patsubst include/$(1)/%,%,$(5))/mod.rs): $(foreach h,$(call LIB_RUST_HEADERS_IN_DIR,$(5),$(4)),$(patsubst include/$(1)/%.h,$(3)/%.rs,$(h))) $(foreach child,$(call LIB_RUST_CHILD_DIRS,$(5),$(6)),$(if $(filter include/$(1),$(child)),$(3)/lib.rs,$(3)/$(patsubst include/$(1)/%,%,$(child))/mod.rs)) Makefile
	@mkdir -p $$(dir $$@)
	$$(if $$(filter include/$(1),$(5)),printf '#![no_std]\n' > $$@,: > $$@)
	$(foreach h,$(call LIB_RUST_HEADERS_IN_DIR,$(5),$(4)),printf 'pub mod $(call RUST_IDENT,$(basename $(notdir $(h))));\n' >> $$@;)
	$(foreach child,$(call LIB_RUST_CHILD_DIRS,$(5),$(6)),printf 'pub mod $(call RUST_IDENT,$(notdir $(child)));\n' >> $$@;)
endef

$(foreach d,$(LIBK_HEADER_DIRS),$(eval $(call LIB_RUST_BINDING_template,libk,LIBK,$(LIBK_BINDINGS_DIR),$(LIBK_HEADERS),$(d),$(LIBK_HEADER_DIRS))))
$(foreach d,$(LIBFS_HEADER_DIRS),$(eval $(call LIB_RUST_BINDING_template,libfs,LIBFS,$(LIBFS_BINDINGS_DIR),$(LIBFS_HEADERS),$(d),$(LIBFS_HEADER_DIRS))))

# =========================
# Static library creation
# =========================

$(LIBFS_ARCHIVE): $(LIBFS_OBJS)
	@mkdir -p $(dir $@)
	ar $(LDFLAGS_LIBFS) $@ $^

$(LIBK_ARCHIVE): $(LIBK_OBJS)
	@mkdir -p $(dir $@)
	ar $(LDFLAGS_LIBK) $@ $^

# =========================
# Generic compile rules
# =========================

# C files (boot32/kernel64) (borrowed)
build/boot32/kernel64/%.o: kernel64/%.c
	@mkdir -p $(dir $@)
	$(CC32) $(CFLAGS_BOOT32) -c $< -o $@

# C files (boot32)
build/boot32/%.o: boot32/%.c
	@mkdir -p $(dir $@)
	$(CC32) $(CFLAGS_BOOT32) -c $< -o $@

# Driver C files are compiled independently for each target architecture.
build/drivers/boot32/%.o: drivers/%.c
	@mkdir -p $(dir $@)
	$(CC32) $(CFLAGS_BOOT32) -c $< -o $@

build/drivers/kernel64/%.o: drivers/%.c
	@mkdir -p $(dir $@)
	$(CC64) $(CFLAGS_KERNEL64) -c $< -o $@

build/drivers/boot32/%.o: drivers/%.s
	@mkdir -p $(dir $@)
	$(AS32) $(ASFLAGS_BOOT32) -c $< -o $@

build/drivers/kernel64/%.o: drivers/%.s
	@mkdir -p $(dir $@)
	$(AS64) $(ASFLAGS_KERNEL64) -c $< -o $@

# ASM files (boot32)
build/boot32/%.o: boot32/%.s
	@mkdir -p $(dir $@)
	$(AS32) $(ASFLAGS_BOOT32) -c $< -o $@

# C files (kernel64)
build/kernel64/%.o: kernel64/%.c
	@mkdir -p $(dir $@)
	$(CC64) $(CFLAGS_KERNEL64) -c $< -o $@

# ASM files (kernel64)
build/kernel64/%.o: kernel64/%.s
	@mkdir -p $(dir $@)
	$(AS64) $(ASFLAGS_KERNEL64) -c $< -o $@

# =========================
# COMMON (shared code)
# =========================

build/boot32/common/%.o: common/%.c
	@mkdir -p $(dir $@)
	$(CC32) $(CFLAGS_BOOT32) -c $< -o $@

build/kernel64/common/%.o: common/%.c
	@mkdir -p $(dir $@)
	$(CC64) $(CFLAGS_KERNEL64) -c $< -o $@

build/boot32/common/%.o: common/%.s
	@mkdir -p $(dir $@)
	$(AS32) $(ASFLAGS_BOOT32) -c $< -o $@

build/kernel64/common/%.o: common/%.s
	@mkdir -p $(dir $@)
	$(AS64) $(ASFLAGS_KERNEL64) -c $< -o $@

# =========================
# libfs special build rules
# =========================

build/libfs/%.o: common/libfs/%.c
	@mkdir -p $(dir $@)
	$(CC64) $(CFLAGS_LIBFS) -c $< -o $@

build/libfs/%.o: common/libfs/%.s
	@mkdir -p $(dir $@)
	$(AS64) $(ASFLAGS_LIBFS) -c $< -o $@

# =========================
# libk special build rules
# =========================

build/libk/%.o: kernel64/libk/%.c
	@mkdir -p $(dir $@)
	$(CC64) $(CFLAGS_LIBK) -c $< -o $@

build/libk/%.o: kernel64/libk/%.s
	@mkdir -p $(dir $@)
	$(AS64) $(ASFLAGS_LIBK) -c $< -o $@

# =========================
# Clean
# =========================

clean:
	rm -rf build/*.elf build/*.a build/boot32 build/kernel64 build/drivers build/libfs build/libk build/rust_targets $(CLEAN_BINDING_DIRS) MegaOS.iso

.PHONY: all bindings-ready build-all clean rust-bindings rust-bindings-rebuild rust-bindings-clean rb rbr rbc c-headers c-headers-rebuild c-headers-clean cb cbr cbc
