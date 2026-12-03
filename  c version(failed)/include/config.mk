# Nelva - build configuration
# Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
# SPDX-License-Identifier: MIT

# ------------------------------------------------------------------------------
# Project Identity
# ------------------------------------------------------------------------------
NELVA_NAME      := Nelva
NELVA_VERSION   := 0.0.1
NELVA_AUTHOR    := Ntando Khanyile
NELVA_EMAIL     := cynthefer@gmail.com
NELVA_REPO      := github.com/Cynthefer/Nelva

# ------------------------------------------------------------------------------
# Toolchain
# ------------------------------------------------------------------------------
CC              ?= cc
AS              ?= cc
WAYLAND_SCANNER ?= wayland-scanner
PKG_CONFIG      ?= pkg-config

# ------------------------------------------------------------------------------
# Directories
# ------------------------------------------------------------------------------
BUILD_DIR       := build
OBJ_DIR         := $(BUILD_DIR)/obj
GEN_DIR         := $(BUILD_DIR)/gen
BIN             := $(BUILD_DIR)/nelva

SRC_DIR         := src
INC_DIR         := include
TEST_DIR        := tests
ASM_DIR         := asm

# ------------------------------------------------------------------------------
# Dependencies & Libraries (via pkg-config)
# ------------------------------------------------------------------------------
# Wayland
WAYLAND_CFLAGS  := $(shell $(PKG_CONFIG) --cflags wayland-client 2>/dev/null)
WAYLAND_LIBS    := $(shell $(PKG_CONFIG) --libs wayland-client 2>/dev/null)
ifeq ($(WAYLAND_LIBS),)
  WAYLAND_LIBS  := -lwayland-client
endif

# PipeWire
PW_CFLAGS       := $(shell $(PKG_CONFIG) --cflags libpipewire-0.3 2>/dev/null)
PW_LIBS         := $(shell $(PKG_CONFIG) --libs libpipewire-0.3 2>/dev/null)
ifeq ($(PW_LIBS),)
  PW_LIBS       := -lpipewire-0.3
endif

# Core system libraries (Math, Threads)
SYS_LIBS        := -lm -lpthread

# Combined Libraries
LIBS            := $(WAYLAND_LIBS) $(PW_LIBS) $(SYS_LIBS)

# ------------------------------------------------------------------------------
# Compiler Flags
# ------------------------------------------------------------------------------
# Strict enterprise warnings
WARN_FLAGS      := -Wall -Wextra -Wpedantic -Wshadow -Wconversion \
                   -Wstrict-prototypes -Wmissing-prototypes \
                   -Wpointer-arith -Wcast-qual -Wwrite-strings \
                   -Wvla -Wno-unused-parameter

# Base flags applied to all modes
# Use -isystem for generated code to suppress warnings from wayland-scanner
COMMON_CFLAGS   := -std=c11 -I$(INC_DIR) -isystem $(GEN_DIR) -isystem $(GEN_DIR)/wayland \
                   $(WAYLAND_CFLAGS) $(PW_CFLAGS) \
                   -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700

# ------------------------------------------------------------------------------
# Build Modes
# ------------------------------------------------------------------------------
MODE            ?= debug

ifeq ($(MODE),debug)
  CFLAGS        := $(COMMON_CFLAGS) $(WARN_FLAGS) -g3 -O0 -DDEBUG
  LDFLAGS       := -g3
else ifeq ($(MODE),release)
  CFLAGS        := $(COMMON_CFLAGS) $(WARN_FLAGS) -O2 -DNDEBUG -Werror
  LDFLAGS       := -O2
else ifeq ($(MODE),asan)
  CFLAGS        := $(COMMON_CFLAGS) $(WARN_FLAGS) -g3 -O1 \
                   -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS       := -g3 -fsanitize=address,undefined
else ifeq ($(MODE),bench)
  CFLAGS        := $(COMMON_CFLAGS) $(WARN_FLAGS) -O3 -DNDEBUG -march=native
  LDFLAGS       := -O3
else
  $(error Unknown MODE '$(MODE)'. Use debug|release|asan|bench)
endif

# Export for sub-makes (tests/bench)
export NELVA_VERSION
export CFLAGS
export LDFLAGS
export LIBS