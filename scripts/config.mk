# Host tools
CC              := gcc
CXX             := g++
LD              := ld
ASM             := nasm
CFLAGS          := -std=c99 -g -Wall -Wextra
ASMFLAGS        :=
LINKFLAGS       :=
LIBS            :=

# Target architecture (x86_64 bare-metal + Limine + UEFI)
TARGET          := x86_64-elf
TARGET_ASM      := nasm
TARGET_ASMFLAGS := -f elf64 -g
TARGET_CFLAGS   := -std=c99 -g -ffreestanding -fno-stack-protector -fno-stack-check \
                   -mno-red-zone -mcmodel=kernel -Wall -Wextra \
				   -Iboot/limine
TARGET_CC       := $(TARGET)-gcc
TARGET_CXX      := $(TARGET)-g++
TARGET_LD       := $(TARGET)-ld
TARGET_LINKFLAGS:= -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000
TARGET_LIBS     :=

# Project paths
SCRIPTS_DIR     := $(abspath scripts)
BOOT_DIR        := $(abspath boot)
KERNEL_DIR      := $(abspath kernel)
BUILD_DIR       := $(abspath build)
ISO_DIR         := $(BUILD_DIR)/iso_root
IMAGE_NAME      := hakon.iso
LINKER_SCRIPT   := $(BOOT_DIR)/linker.ld