AMIGA_GCC ?= /opt/amiga/bin/m68k-amigaos-gcc
CFLAGS ?= -O2 -m68020 -Wall -Wextra -Wno-unused-parameter -I/opt/amiga/m68k-amigaos/ndk-include -I/opt/amiga/m68k-amigaos/include -I/opt/amiga/m68k-amigaos/sys-include
LDFLAGS ?= -noixemul
TARGET := AmiTeletext
CATCOMP ?= CatComp
CATCOMP_AMIGA ?= /opt/amiga/vbcc/include/Tools/Catcomp/Catcomp
VAMOS ?= vamos
PYTHON ?= /usr/bin/python3
AMIGA_WORK_VOLUME ?= work
CATALOG_BUILD_DIR := locale/build
SRCS := \
	src/main.c \
	src/locale.c \
	src/bookmarks.c \
	src/json.c \
	src/api.c \
	src/ep1.c \
	src/gui.c

CATALOGS := \
	$(CATALOG_BUILD_DIR)/francais/AmiTeletext.catalog \
	$(CATALOG_BUILD_DIR)/deutsch/AmiTeletext.catalog \
	$(CATALOG_BUILD_DIR)/italiano/AmiTeletext.catalog

CATALOGS_VAMOS := \
	$(CATALOG_BUILD_DIR)/francais/.vamos-stamp \
	$(CATALOG_BUILD_DIR)/deutsch/.vamos-stamp \
	$(CATALOG_BUILD_DIR)/italiano/.vamos-stamp

WELCOME_FIXTURES := \
	pages/welcome_100.json \
	pages/welcome_fr_100.json \
	pages/welcome_de_100.json \
	pages/welcome_it_100.json

all: $(TARGET)

$(TARGET): $(SRCS)
	$(AMIGA_GCC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS) -lamiga

clean:
	rm -f $(TARGET)
	rm -f Install
	rm -rf $(CATALOG_BUILD_DIR)
	rm -rf tmp/release-stage tmp/releases

catalogs: $(CATALOGS)

catalogs-vamos: $(CATALOGS_VAMOS)

welcome-pages: $(WELCOME_FIXTURES)

install-iso: Install

Install: Install-utf8
	iconv -c -f UTF-8 -t ISO8859-1 $< > $@

release-lha: Install
	./scripts/create_release_lha.sh

release-stage: Install
	./scripts/create_release_lha.sh --stage-only

$(WELCOME_FIXTURES): scripts/generate_welcome_pages.py
	$(PYTHON) scripts/generate_welcome_pages.py --output-dir pages

$(CATALOG_BUILD_DIR)/francais/AmiTeletext.catalog: locale/AmiTeletext.cd locale/AmiTeletext_fr.ct
	@if ! ([ -x "$(CATCOMP)" ] || command -v "$(CATCOMP)" >/dev/null 2>&1); then \
		echo "CatComp not found. Set CATCOMP to a runnable native CatComp executable."; \
		exit 1; \
	fi
	mkdir -p $(CATALOG_BUILD_DIR)/francais
	$(CATCOMP) locale/AmiTeletext.cd locale/AmiTeletext_fr.ct CATALOG $@

$(CATALOG_BUILD_DIR)/deutsch/AmiTeletext.catalog: locale/AmiTeletext.cd locale/AmiTeletext_de.ct
	@if ! ([ -x "$(CATCOMP)" ] || command -v "$(CATCOMP)" >/dev/null 2>&1); then \
		echo "CatComp not found. Set CATCOMP to a runnable native CatComp executable."; \
		exit 1; \
	fi
	mkdir -p $(CATALOG_BUILD_DIR)/deutsch
	$(CATCOMP) locale/AmiTeletext.cd locale/AmiTeletext_de.ct CATALOG $@

$(CATALOG_BUILD_DIR)/italiano/AmiTeletext.catalog: locale/AmiTeletext.cd locale/AmiTeletext_it.ct
	@if ! ([ -x "$(CATCOMP)" ] || command -v "$(CATCOMP)" >/dev/null 2>&1); then \
		echo "CatComp not found. Set CATCOMP to a runnable native CatComp executable."; \
		exit 1; \
	fi
	mkdir -p $(CATALOG_BUILD_DIR)/italiano
	$(CATCOMP) locale/AmiTeletext.cd locale/AmiTeletext_it.ct CATALOG $@

$(CATALOG_BUILD_DIR)/francais/.vamos-stamp: locale/AmiTeletext.cd locale/AmiTeletext_fr.ct
	@command -v "$(VAMOS)" >/dev/null 2>&1 || { echo "vamos not found. Set VAMOS to a runnable vamos executable."; exit 1; }
	@test -f "$(CATCOMP_AMIGA)" || { echo "Amiga CatComp not found at $(CATCOMP_AMIGA). Set CATCOMP_AMIGA accordingly."; exit 1; }
	mkdir -p $(CATALOG_BUILD_DIR)/francais
	$(VAMOS) -V $(AMIGA_WORK_VOLUME):$(CURDIR) --cwd $(AMIGA_WORK_VOLUME): $(CATCOMP_AMIGA) \
		$(AMIGA_WORK_VOLUME):locale/AmiTeletext.cd \
		$(AMIGA_WORK_VOLUME):locale/AmiTeletext_fr.ct \
		CATALOG \
		$(AMIGA_WORK_VOLUME):$(CATALOG_BUILD_DIR)/francais/AmiTeletext.catalog
	@touch $@

$(CATALOG_BUILD_DIR)/deutsch/.vamos-stamp: locale/AmiTeletext.cd locale/AmiTeletext_de.ct
	@command -v "$(VAMOS)" >/dev/null 2>&1 || { echo "vamos not found. Set VAMOS to a runnable vamos executable."; exit 1; }
	@test -f "$(CATCOMP_AMIGA)" || { echo "Amiga CatComp not found at $(CATCOMP_AMIGA). Set CATCOMP_AMIGA accordingly."; exit 1; }
	mkdir -p $(CATALOG_BUILD_DIR)/deutsch
	$(VAMOS) -V $(AMIGA_WORK_VOLUME):$(CURDIR) --cwd $(AMIGA_WORK_VOLUME): $(CATCOMP_AMIGA) \
		$(AMIGA_WORK_VOLUME):locale/AmiTeletext.cd \
		$(AMIGA_WORK_VOLUME):locale/AmiTeletext_de.ct \
		CATALOG \
		$(AMIGA_WORK_VOLUME):$(CATALOG_BUILD_DIR)/deutsch/AmiTeletext.catalog
	@touch $@

$(CATALOG_BUILD_DIR)/italiano/.vamos-stamp: locale/AmiTeletext.cd locale/AmiTeletext_it.ct
	@command -v "$(VAMOS)" >/dev/null 2>&1 || { echo "vamos not found. Set VAMOS to a runnable vamos executable."; exit 1; }
	@test -f "$(CATCOMP_AMIGA)" || { echo "Amiga CatComp not found at $(CATCOMP_AMIGA). Set CATCOMP_AMIGA accordingly."; exit 1; }
	mkdir -p $(CATALOG_BUILD_DIR)/italiano
	$(VAMOS) -V $(AMIGA_WORK_VOLUME):$(CURDIR) --cwd $(AMIGA_WORK_VOLUME): $(CATCOMP_AMIGA) \
		$(AMIGA_WORK_VOLUME):locale/AmiTeletext.cd \
		$(AMIGA_WORK_VOLUME):locale/AmiTeletext_it.ct \
		CATALOG \
		$(AMIGA_WORK_VOLUME):$(CATALOG_BUILD_DIR)/italiano/AmiTeletext.catalog
	@touch $@

.PHONY: all clean catalogs catalogs-vamos welcome-pages release-lha release-stage