# Nelva - top-level Makefile
# Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
# SPDX-License-Identifier: MIT

include config.mk

# 1. Find all C and ASM files
C_SRCS          := $(shell find $(SRC_DIR) -name '*.c' 2>/dev/null | sort)
ASM_SRCS        := $(shell find asm -name '*.S' 2>/dev/null | sort)

# 2. Generate object file paths
C_OBJS          := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(C_SRCS))
ASM_OBJS        := $(patsubst asm/%.S,$(OBJ_DIR)/asm/%.o,$(ASM_SRCS))
OBJS            := $(C_OBJS) $(ASM_OBJS)

# 3. Wayland protocol generation
WL_PROTO_DIR    := $(GEN_DIR)/wayland
WL_XML          := $(WL_PROTO_DIR)/xdg-shell.xml
WL_HDR          := $(WL_PROTO_DIR)/xdg-shell-client-protocol.h
WL_SRC          := $(WL_PROTO_DIR)/xdg-shell-protocol.c
WL_OBJ          := $(OBJ_DIR)/wayland/xdg-shell-protocol.o

# 4. Version header
VERSION_HDR     := $(GEN_DIR)/nelva_version.h

.PHONY: all debug release asan bench test clean install dist help

all: debug

debug release asan bench:
	@$(MAKE) MODE=$@ $(BIN)

$(BIN): $(OBJS) $(WL_OBJ) $(VERSION_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(WL_OBJ) $(LIBS)
	@echo "  [LD]  $@"

# --- C Compilation ---
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c $(VERSION_HDR) $(WL_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@
	@echo "  [CC]  $<"

# --- ASM Compilation (GNU as) ---
$(OBJ_DIR)/asm/%.o: asm/%.S
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
	@echo "  [AS]  $<"

# --- Wayland Generation ---
WL_XML_SYS      := /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml

$(WL_PROTO_DIR)/%.xml:
	@mkdir -p $(WL_PROTO_DIR)
	@echo "Using system Wayland protocol: $(WL_XML_SYS)"
	cp $(WL_XML_SYS) $@

$(WL_HDR): $(WL_XML)
	$(WAYLAND_SCANNER) client-header $< $@
	@echo "  [GEN] $@"

$(WL_SRC): $(WL_XML)
	$(WAYLAND_SCANNER) private-code $< $@
	@echo "  [GEN] $@"

$(WL_OBJ): $(WL_SRC) $(WL_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
	@echo "  [CC]  $<"

# --- Version Generation ---
$(VERSION_HDR):
	@mkdir -p $(GEN_DIR)
	@printf '/* Auto-generated */\n' > $@
	@printf '#ifndef NELVA_VERSION_H\n#define NELVA_VERSION_H\n\n' >> $@
	@printf '#define NELVA_VERSION    "%s"\n'  "$(NELVA_VERSION)" >> $@
	@printf '#define NELVA_AUTHOR     "%s"\n'  "$(NELVA_AUTHOR)"  >> $@
	@printf '#define NELVA_EMAIL      "%s"\n'  "$(NELVA_EMAIL)"   >> $@
	@printf '#define NELVA_REPO       "%s"\n'  "$(NELVA_REPO)"    >> $@
	@printf '\n#endif\n' >> $@

# --- Test & Bench ---
test: $(BIN)
	@$(MAKE) -C tests MODE=$(MODE)

bench: $(BIN)
	@$(MAKE) -C bench MODE=bench

clean:
	rm -rf $(BUILD_DIR)
	@$(MAKE) -C tests clean 2>/dev/null || true
	@$(MAKE) -C bench clean 2>/dev/null || true

help:
	@echo "Nelva $(NELVA_VERSION)"
	@echo "  make            Debug build"
	@echo "  make release    Optimized build (-O2 -Werror)"
	@echo "  make asan       Sanitizer build"
	@echo "  make test       Run unit tests"
	@echo "  make bench      Run performance benchmarks"
	@echo "  make clean      Remove build artifacts"

-include $(OBJS:.o=.d)