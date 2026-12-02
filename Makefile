# Nelva - top-level Makefile
# Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
# SPDX-License-Identifier: MIT

include config.mk

MODE ?= debug
export MODE

# ---- Sources ---------------------------------------------------------
C_SRCS      := $(shell find $(SRC_DIR) -name '*.c' 2>/dev/null | sort)
ASM_SRCS    := $(shell find asm       -name '*.S' 2>/dev/null | sort)

# SIMD TUs get their own flags; exclude them from the generic pattern rule.
AVX2_SRC    := $(SRC_DIR)/dsp/gain_avx2.c
SSE42_SRC   := $(SRC_DIR)/dsp/gain_sse42.c

C_SRCS_GEN  := $(filter-out $(AVX2_SRC) $(SSE42_SRC),$(C_SRCS))

C_OBJS      := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(C_SRCS_GEN))
AVX2_OBJ    := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(AVX2_SRC))
SSE42_OBJ   := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SSE42_SRC))
ASM_OBJS    := $(patsubst asm/%.S,$(OBJ_DIR)/asm/%.o,$(ASM_SRCS))

OBJS        := $(C_OBJS) $(AVX2_OBJ) $(SSE42_OBJ) $(ASM_OBJS)

# ---- Generated files -------------------------------------------------
WL_PROTO_DIR := $(GEN_DIR)/wayland
WL_XML       := $(WL_PROTO_DIR)/xdg-shell.xml
WL_HDR       := $(WL_PROTO_DIR)/xdg-shell-client-protocol.h
WL_SRC       := $(WL_PROTO_DIR)/xdg-shell-protocol.c
WL_OBJ       := $(OBJ_DIR)/wayland/xdg-shell-protocol.o

VERSION_HDR  := $(GEN_DIR)/nelva_version.h

WL_XML_SYS   := /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml

# ---- Phony targets ---------------------------------------------------
.PHONY: all debug release asan bench test clean help
.PHONY: FORCE

all: debug

debug release asan bench:
	@$(MAKE) MODE=$@ $(BIN)

$(BIN): $(OBJS) $(WL_OBJ) $(VERSION_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(WL_OBJ) $(LIBS)
	@echo "  [LD]  $@"

# ---- C compilation ---------------------------------------------------
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c $(VERSION_HDR) $(WL_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@
	@echo "  [CC]  $<"

# ---- SIMD TUs (per-file -m flags) ------------------------------------
$(AVX2_OBJ): $(AVX2_SRC) $(VERSION_HDR) $(WL_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -mavx2 -MMD -MP -c $< -o $@
	@echo "  [CC]  $< (avx2)"

$(SSE42_OBJ): $(SSE42_SRC) $(VERSION_HDR) $(WL_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -msse4.2 -MMD -MP -c $< -o $@
	@echo "  [CC]  $< (sse4.2)"

# ---- ASM compilation -------------------------------------------------
$(OBJ_DIR)/asm/%.o: asm/%.S
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
	@echo "  [AS]  $<"

# ---- Wayland generation ---------------------------------------------
$(WL_PROTO_DIR)/%.xml:
	@mkdir -p $(WL_PROTO_DIR)
	@echo "Using system Wayland protocol: $(WL_XML_SYS)"
	cp $(WL_XML_SYS) $@

$(WL_HDR): $(WL_XML)
	@mkdir -p $(dir $@)
	$(WAYLAND_SCANNER) client-header $< $@
	@echo "  [GEN] $@"

$(WL_SRC): $(WL_XML)
	@mkdir -p $(dir $@)
	$(WAYLAND_SCANNER) private-code $< $@
	@echo "  [GEN] $@"

$(WL_OBJ): $(WL_SRC) $(WL_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
	@echo "  [CC]  $<"

# ---- Version header --------------------------------------------------
# Regenerated whenever the version metadata changes.
$(VERSION_HDR): FORCE
	@mkdir -p $(GEN_DIR)
	@printf '/* Auto-generated */\n#ifndef NELVA_VERSION_H\n#define NELVA_VERSION_H\n\n' > $@.tmp
	@printf '#define NELVA_VERSION "%s"\n' "$(NELVA_VERSION)" >> $@.tmp
	@printf '#define NELVA_AUTHOR  "%s"\n' "$(NELVA_AUTHOR)"  >> $@.tmp
	@printf '#define NELVA_EMAIL   "%s"\n' "$(NELVA_EMAIL)"   >> $@.tmp
	@printf '#define NELVA_REPO    "%s"\n' "$(NELVA_REPO)"    >> $@.tmp
	@printf '\n#endif\n' >> $@.tmp
	@cmp -s $@.tmp $@ || { mv $@.tmp $@; echo "  [GEN] $@"; }
	@rm -f $@.tmp

# ---- Test & bench ----------------------------------------------------
test: $(BIN)
	@$(MAKE) -C tests MODE=$(MODE)

bench: $(BIN)
	@$(MAKE) -C bench MODE=bench

# ---- Housekeeping ----------------------------------------------------
clean:
	rm -rf $(BUILD_DIR)
	@$(MAKE) -C tests clean 2>/dev/null || true
	@$(MAKE) -C bench clean 2>/dev/null || true

help:
	@echo "Nelva $(NELVA_VERSION)"
	@echo "  make            Debug build"
	@echo "  make release    Optimized build"
	@echo "  make asan       Sanitizer build"
	@echo "  make test       Run unit tests"
	@echo "  make bench      Run performance benchmarks"
	@echo "  make clean      Remove build artifacts"

-include $(OBJS:.o=.d) $(WL_OBJ:.o=.d)