# Nelva - top-level Makefile
# Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
# SPDX-License-Identifier: MIT

include config.mk

# --- Source discovery ---
SRCS            := $(shell find $(SRC_DIR) -name '*.c' 2>/dev/null | sort)
OBJS            := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))
DEPS            := $(OBJS:.o=.d)

# --- Generated headers ---
VERSION_HDR     := $(GEN_DIR)/nelva_version.h

.PHONY: all debug release asan test clean install uninstall dist help

all: debug

# Pass MODE explicitly down to the sub-make to prevent losing flags
debug release asan:
	@$(MAKE) MODE=$@ $(BIN)

$(BIN): $(OBJS) $(VERSION_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)
	@echo "  [LD]  $@"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c $(VERSION_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@
	@echo "  [CC]  $<"

$(VERSION_HDR):
	@mkdir -p $(GEN_DIR)
	@printf '/* Auto-generated - do not edit */\n' > $@
	@printf '#ifndef NELVA_VERSION_H\n'              >> $@
	@printf '#define NELVA_VERSION_H\n\n'            >> $@
	@printf '#define NELVA_VERSION    "%s"\n'  "$(NELVA_VERSION)" >> $@
	@printf '#define NELVA_AUTHOR     "%s"\n'  "$(NELVA_AUTHOR)"  >> $@
	@printf '#define NELVA_EMAIL      "%s"\n'  "$(NELVA_EMAIL)"   >> $@
	@printf '#define NELVA_REPO       "%s"\n'  "$(NELVA_REPO)"    >> $@
	@printf '\n#endif\n'                             >> $@

test: $(BIN)
	@$(MAKE) -C $(TEST_DIR) MODE=$(MODE)

# --- Installation Paths (FHS-compliant) ---
PREFIX          ?= /usr
DESTDIR         ?=
BINDIR          ?= $(PREFIX)/bin
DATADIR         ?= $(PREFIX)/share
DOCDIR          ?= $(DATADIR)/doc/nelva
MANDIR          ?= $(DATADIR)/man
APPDIR          ?= $(DATADIR)/applications
ICONDIR         ?= $(DATADIR)/icons/hicolor/256x256/apps
PIXMAPDIR       ?= $(DATADIR)/pixmaps

install: release
	install -d $(DESTDIR)$(BINDIR)
	install -m 0755 $(BIN) $(DESTDIR)$(BINDIR)/nelva

	install -d $(DESTDIR)$(APPDIR)
	install -m 0644 packaging/nelva.desktop $(DESTDIR)$(APPDIR)/nelva.desktop

	install -d $(DESTDIR)$(ICONDIR)
	install -m 0644 packaging/nelva.png $(DESTDIR)$(ICONDIR)/nelva.png

	install -d $(DESTDIR)$(PIXMAPDIR)
	install -m 0644 packaging/nelva.png $(DESTDIR)$(PIXMAPDIR)/nelva.png

	install -d $(DESTDIR)$(DOCDIR)
	install -m 0644 LICENSE      $(DESTDIR)$(DOCDIR)/LICENSE
	install -m 0644 README.md    $(DESTDIR)$(DOCDIR)/README.md
	install -m 0644 CHANGELOG.md $(DESTDIR)$(DOCDIR)/CHANGELOG.md

	install -d $(DESTDIR)$(MANDIR)/man1
	install -m 0644 packaging/nelva.1 $(DESTDIR)$(MANDIR)/man1/nelva.1
	-gzip -9nf $(DESTDIR)$(MANDIR)/man1/nelva.1 2>/dev/null || true

	-update-desktop-database $(DESTDIR)$(APPDIR) 2>/dev/null || true
	-gtk-update-icon-cache -q $(DESTDIR)$(DATADIR)/icons/hicolor 2>/dev/null || true

	@echo "Installed Nelva $(NELVA_VERSION) to $(DESTDIR)$(PREFIX)"

uninstall:
	rm -f  $(DESTDIR)$(BINDIR)/nelva
	rm -f  $(DESTDIR)$(APPDIR)/nelva.desktop
	rm -f  $(DESTDIR)$(ICONDIR)/nelva.png
	rm -f  $(DESTDIR)$(PIXMAPDIR)/nelva.png
	rm -rf $(DESTDIR)$(DOCDIR)
	rm -f  $(DESTDIR)$(MANDIR)/man1/nelva.1 $(DESTDIR)$(MANDIR)/man1/nelva.1.gz
	-update-desktop-database $(DESTDIR)$(APPDIR) 2>/dev/null || true
	-gtk-update-icon-cache -q $(DESTDIR)$(DATADIR)/icons/hicolor 2>/dev/null || true
	@echo "Uninstalled Nelva from $(DESTDIR)$(PREFIX)"

dist: clean
	@mkdir -p $(BUILD_DIR)
	tar --exclude='./$(BUILD_DIR)' --exclude='./.git' \
	    --transform 's,^\.,nelva-$(NELVA_VERSION),' \
	    -czf $(BUILD_DIR)/nelva-$(NELVA_VERSION).tar.gz .
	@echo "Created $(BUILD_DIR)/nelva-$(NELVA_VERSION).tar.gz"

clean:
	rm -rf $(BUILD_DIR)
	@$(MAKE) -C $(TEST_DIR) clean 2>/dev/null || true

help:
	@echo "Nelva $(NELVA_VERSION) - build targets:"
	@echo "  make            debug build (default)"
	@echo "  make release    optimized build (-O2 -Werror)"
	@echo "  make asan       AddressSanitizer + UBSan build"
	@echo "  make test       build and run unit tests"
	@echo "  make install    install systemwide (needs sudo)"
	@echo "  make uninstall  remove installed binary"
	@echo "  make dist       create source tarball"
	@echo "  make clean      remove build artifacts"

-include $(DEPS)