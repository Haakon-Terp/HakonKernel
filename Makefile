include scripts/config.mk

GEN_DIR       := $(BUILD_DIR)/gen
ISRS_GEN_C    := $(GEN_DIR)/isrs_gen.c
ISRS_GEN_INC  := $(GEN_DIR)/isrs_gen.inc

# Recursive discovery across nested folders under kernel/ (e.g., kernel/arch/x86_64/...)
C_SRCS        := $(shell find kernel -type f -name '*.c' 2>/dev/null | sort)
ASM_SRCS      := $(shell find kernel -type f \( -name '*.asm' -o -name '*.s' \) 2>/dev/null | sort)

OBJ_DIR       := $(BUILD_DIR)/obj
C_OBJS        := $(patsubst kernel/%.c,$(OBJ_DIR)/%.o,$(C_SRCS)) $(OBJ_DIR)/gen/isrs_gen.o
ASM_OBJS      := $(patsubst kernel/%.asm,$(OBJ_DIR)/%.asm.o,$(filter %.asm,$(ASM_SRCS)))
S_OBJS        := $(patsubst kernel/%.s,$(OBJ_DIR)/%.s.o,$(filter %.s,$(ASM_SRCS)))
ALL_OBJS      := $(C_OBJS) $(ASM_OBJS) $(S_OBJS)

KERNEL_ELF    := $(BUILD_DIR)/kernel.elf
LIMINE_CONF   := $(if $(wildcard boot/limine/limine.conf),boot/limine/limine.conf,limine.conf)

# Locate Limine bootloader files (from Nix store, /usr/share/limine, or boot/limine)
LIMINE_BIN    := $(shell command -v limine 2>/dev/null)
LIMINE_SHARE  := $(shell \
	if [ -n "$(LIMINE_BIN)" ] && [ -d "$$(dirname $$(dirname $(LIMINE_BIN)))/share/limine" ]; then \
		echo "$$(dirname $$(dirname $(LIMINE_BIN)))/share/limine"; \
	elif [ -d /usr/share/limine ]; then \
		echo /usr/share/limine; \
	elif [ -d boot/limine ]; then \
		echo boot/limine; \
	fi)

TOOLCHAIN_BIN := $(abspath toolchain/package)/bin
export PATH   := $(TOOLCHAIN_BIN):$(PATH)

OVMF_FD       ?= /usr/share/OVMF/OVMF_CODE.fd

.PHONY: all toolchain iso run debug clean distclean
.PHONY: $(MAKECMDGOALS)

all: iso

toolchain toolchain_binutils toolchain_gcc clean-toolchain clean-toolchain-all:
	$(MAKE) -f scripts/toolchain.mk $@

$(ISRS_GEN_C) $(ISRS_GEN_INC): scripts/generate_isrs.sh
	@mkdir -p $(GEN_DIR)
	bash $< $(ISRS_GEN_C) $(ISRS_GEN_INC)

$(OBJ_DIR)/gen/isrs_gen.o: $(ISRS_GEN_C) scripts/config.mk
	@mkdir -p $(dir $@)
	$(TARGET_CC) $(TARGET_CFLAGS) -Ikernel -Ikernel/arch/x86_64 -Ikernel/include -Ilib -c $< -o $@

$(OBJ_DIR)/%.o: kernel/%.c scripts/config.mk
	@mkdir -p $(dir $@)
	$(TARGET_CC) $(TARGET_CFLAGS) -Ikernel -Ikernel/arch/x86_64 -Ikernel/include -Ilib -c $< -o $@

$(OBJ_DIR)/%.asm.o: kernel/%.asm $(ISRS_GEN_INC) scripts/config.mk
	@mkdir -p $(dir $@)
	$(TARGET_ASM) $(TARGET_ASMFLAGS) -I$(GEN_DIR) -Ikernel/arch/x86_64 $< -o $@

$(OBJ_DIR)/%.s.o: kernel/%.s scripts/config.mk
	@mkdir -p $(dir $@)
	$(TARGET)-as $< -o $@

$(KERNEL_ELF): $(ALL_OBJS) $(LINKER_SCRIPT)
	@mkdir -p $(dir $@)
	$(TARGET_LD) $(TARGET_LINKFLAGS) -T $(LINKER_SCRIPT) $(ALL_OBJS) -o $@

iso: $(KERNEL_ELF)
	@test -n "$(LIMINE_SHARE)" || { echo "Error: Limine share files not found"; exit 1; }
	@test -n "$(LIMINE_CONF)" || { echo "Error: limine.conf not found"; exit 1; }

	rm -rf $(ISO_DIR)
	mkdir -p $(ISO_DIR)/boot/limine

	cp $(KERNEL_ELF) $(ISO_DIR)/boot/kernel.elf
	cp $(LIMINE_CONF) $(ISO_DIR)/boot/limine/limine.conf

	cp $(LIMINE_SHARE)/limine-bios.sys \
	   $(LIMINE_SHARE)/limine-bios-cd.bin \
	   $(ISO_DIR)/boot/limine/

	xorriso -as mkisofs \
	    -R -r -J \
	    -b boot/limine/limine-bios-cd.bin \
	    -no-emul-boot -boot-load-size 4 -boot-info-table \
	    $(ISO_DIR) -o $(BUILD_DIR)/$(IMAGE_NAME)

run: iso
	@if [ -f "$(OVMF_FD)" ]; then \
		qemu-system-x86_64 -drive if=pflash,format=raw,readonly=on,file="$(OVMF_FD)" -cdrom $(BUILD_DIR)/$(IMAGE_NAME) -monitor stdio; \
	else \
		qemu-system-x86_64 -cdrom $(BUILD_DIR)/$(IMAGE_NAME) -monitor stdio; \
	fi

debug: iso
	qemu-system-x86_64 -cdrom $(BUILD_DIR)/$(IMAGE_NAME) -s -S

clean:
	rm -rf $(BUILD_DIR)

distclean: clean
	rm -rf toolchain/package