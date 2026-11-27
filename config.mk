# Nelva - build configuration
# Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
# SPDX-License-Identifier: MIT

# --- Project identity ---
NELVA_NAME      := Nelva
NELVA_VERSION   := 0.0.1
NELVA_AUTHOR    := Ntando Khanyile
NELVA_EMAIL     := cynthefer@gmail.com
NELVA_REPO      := github.com/Cynthefer/Nelva

# --- Toolchain ---
CC              ?= cc
AR              ?= ar

# --- Directories ---
BUILD_DIR       := build
OBJ_DIR         := $(BUILD_DIR)/obj
BIN             := $(BUILD_DIR)/nelva
GEN_DIR         := $(BUILD_DIR)/gen

SRC_DIR         := src
INC_DIR         := include
TEST_DIR        := tests

# --- Libraries (OS primitives only) ---
LIBS            := -lasound -lX11 -lXext -lm -lpthread

# --- Base flags ---
WARN_FLAGS      := -Wall -Wextra -Wpedantic -Wshadow -Wconversion \
                   -Wstrict-prototypes -Wmissing-prototypes \
                   -Wpointer-arith -Wcast-qual -Wwrite-strings

COMMON_CFLAGS   := -std=c11 -I$(INC_DIR) -I$(GEN_DIR) \
                   -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700

# --- Build modes ---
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
else
  $(error Unknown MODE '$(MODE)'. Use debug|release|asan)
endif

# --- Phony guard exports ---
export NELVA_VERSION