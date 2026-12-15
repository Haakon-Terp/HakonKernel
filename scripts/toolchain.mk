include scripts/config.mk

BINUTILS_VERSION := 2.43.1
BINUTILS_URL     := https://ftp.gnu.org/gnu/binutils/binutils-$(BINUTILS_VERSION).tar.xz

GCC_VERSION      := 14.2.0
GCC_URL          := https://ftp.gnu.org/gnu/gcc/gcc-$(GCC_VERSION)/gcc-$(GCC_VERSION).tar.xz

# Anchor toolchain artifacts under project root ./toolchain regardless of where make runs
PROJECT_ROOT     := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
TOOLCHAIN_DIR    := $(PROJECT_ROOT)/toolchain
TOOLCHAIN_PREFIX := $(TOOLCHAIN_DIR)/package
export PATH      := $(TOOLCHAIN_PREFIX)/bin:$(PATH)

NPROC            := $(shell nproc 2>/dev/null || echo 4)

BINUTILS_TAR     := $(TOOLCHAIN_DIR)/binutils-$(BINUTILS_VERSION).tar.xz
BINUTILS_SRC     := $(TOOLCHAIN_DIR)/binutils-$(BINUTILS_VERSION)
BINUTILS_BUILD   := $(TOOLCHAIN_DIR)/binutils-build-$(BINUTILS_VERSION)

GCC_TAR          := $(TOOLCHAIN_DIR)/gcc-$(GCC_VERSION).tar.xz
GCC_SRC          := $(TOOLCHAIN_DIR)/gcc-$(GCC_VERSION)
GCC_BUILD        := $(TOOLCHAIN_DIR)/gcc-build-$(GCC_VERSION)

.PHONY: toolchain toolchain_binutils toolchain_gcc clean-toolchain clean-toolchain-all

toolchain: toolchain_binutils toolchain_gcc

$(BINUTILS_TAR):
	mkdir -p $(TOOLCHAIN_DIR)
	wget -O $@ $(BINUTILS_URL)

toolchain_binutils: $(BINUTILS_TAR)
	@test -d $(BINUTILS_SRC) || tar -xf $(BINUTILS_TAR) -C $(TOOLCHAIN_DIR)
	mkdir -p $(BINUTILS_BUILD) $(TOOLCHAIN_PREFIX)
	cd $(BINUTILS_BUILD) && \
		CFLAGS="-O2 -D_GNU_SOURCE" \
		CPPFLAGS="-D_GNU_SOURCE" \
		$(BINUTILS_SRC)/configure \
			--prefix="$(TOOLCHAIN_PREFIX)" \
			--target=$(TARGET) \
			--with-sysroot \
			--disable-nls \
			--disable-werror
	$(MAKE) -j$(NPROC) -C $(BINUTILS_BUILD) \
		CFLAGS="-O2 -D_GNU_SOURCE" \
		CPPFLAGS="-D_GNU_SOURCE"
	$(MAKE) -C $(BINUTILS_BUILD) install

$(GCC_TAR):
	mkdir -p $(TOOLCHAIN_DIR)
	wget -O $@ $(GCC_URL)

toolchain_gcc: toolchain_binutils $(GCC_TAR)
	@test -d $(GCC_SRC) || tar -xf $(GCC_TAR) -C $(TOOLCHAIN_DIR)
	@test -d $(GCC_SRC)/gmp || (cd $(GCC_SRC) && ./contrib/download_prerequisites)
	mkdir -p $(GCC_BUILD) $(TOOLCHAIN_PREFIX)
	cd $(GCC_BUILD) && $(GCC_SRC)/configure \
		--prefix="$(TOOLCHAIN_PREFIX)" \
		--target=$(TARGET) \
		--disable-nls \
		--enable-languages=c \
		--without-headers \
		--disable-hosted-libstdcxx
	$(MAKE) -j$(NPROC) -C $(GCC_BUILD) all-gcc all-target-libgcc
	$(MAKE) -C $(GCC_BUILD) install-gcc install-target-libgcc

clean-toolchain:
	rm -rf $(GCC_BUILD) $(GCC_SRC) $(BINUTILS_BUILD) $(BINUTILS_SRC)

clean-toolchain-all:
	rm -rf $(TOOLCHAIN_DIR)/*