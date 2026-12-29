SHELL := /bin/sh

# Інструменти та цільова платформа
CC          ?= cc
CXX         ?= g++
CARGO       ?= cargo
TARGET_OS   ?= linux
SIMD        ?= none

ifeq ($(TARGET_OS),windows)
	LIB_EXT     := dll
	LIB_PREFIX  :=
	EXE_EXT     := .exe
	SHARED_FLAG := -shared
	RPATH_FLAG  :=
else
	LIB_EXT     := so
	LIB_PREFIX  := lib
	EXE_EXT     :=
	SHARED_FLAG := -fPIC -shared
	RPATH_FLAG  := -Wl,-rpath,'$$ORIGIN/lib'
endif

# Флаги оптимізації / SIMD
OPT_FLAGS   := -O2
RUSTFLAGS_EXTRA :=
ifeq ($(SIMD),avx2)
	OPT_FLAGS       := -O3 -mavx2
	RUSTFLAGS_EXTRA := -C target-feature=+avx2
endif

# Директорії проєкту
WORLD_DIR      := world
MENU_DIR       := menu
MENU_OBJ_DIR   := $(MENU_DIR)/obj
TEX_SRC_DIR    := texloader
TEXT_SRC_DIR   := text
ASSETS_SRC_DIR := assets

USER_DIR       := user
LIB_DIR        := $(USER_DIR)/lib
ASSETS_DST_DIR := $(USER_DIR)/assets

TEX_SRC        := $(TEX_SRC_DIR)/texloader.c
TEX_LIB        := $(LIB_DIR)/$(LIB_PREFIX)texloader.$(LIB_EXT)

TEXT_SRC       := $(TEXT_SRC_DIR)/text.c
TEXT_LIB       := $(LIB_DIR)/$(LIB_PREFIX)text.$(LIB_EXT)

MENU_SRC       := $(MENU_DIR)/main.cpp
MENU_OBJ       := $(MENU_OBJ_DIR)/main.o
MENU_DEP       := $(MENU_OBJ:.o=.d)
LAUNCHER_BIN   := $(USER_DIR)/world3d_launcher$(EXE_EXT)

WORLD_BIN_SRC  := $(WORLD_DIR)/target/release/world3d$(EXE_EXT)
WORLD_BIN_DST  := $(USER_DIR)/world3d$(EXE_EXT)

# Qt6 прапорці (Linux / Fedora)
QT_CFLAGS      := $(shell pkg-config --cflags Qt6Widgets Qt6Gui Qt6Core 2>/dev/null)
ifeq ($(strip $(QT_CFLAGS)),)
	QT_CFLAGS := -I/usr/include/qt6/QtWidgets -I/usr/include/qt6 -DQT_WIDGETS_LIB \
	             -I/usr/include/qt6/QtGui -DQT_GUI_LIB \
	             -I/usr/include/qt6/QtCore -DQT_CORE_LIB \
	             -I/usr/lib64/qt6/mkspecs/linux-g++
endif
QT_LIBS        := $(shell pkg-config --libs Qt6Widgets Qt6Gui Qt6Core 2>/dev/null)
ifeq ($(strip $(QT_LIBS)),)
	QT_LIBS := -lQt6Widgets -lQt6Gui -lQt6Core
endif

.PHONY: all check-tools texloader textlib world menu stage configs clean distclean

all: check-tools world menu stage configs

check-tools:
	@command -v "$(CC)" >/dev/null 2>&1 || { echo "Помилка: не знайдено $(CC)"; exit 1; }
	@command -v "$(CXX)" >/dev/null 2>&1 || { echo "Помилка: не знайдено $(CXX)"; exit 1; }
	@command -v "$(CARGO)" >/dev/null 2>&1 || { echo "Помилка: не знайдено $(CARGO)"; exit 1; }

texloader:
	@mkdir -p "$(LIB_DIR)"
	$(CC) $(OPT_FLAGS) $(SHARED_FLAG) "$(TEX_SRC)" -o "$(TEX_LIB)"

textlib:
	@mkdir -p "$(LIB_DIR)"
	$(CC) $(OPT_FLAGS) $(SHARED_FLAG) "$(TEXT_SRC)" -o "$(TEXT_LIB)"

world: check-tools texloader textlib
	RUSTFLAGS="$(RUSTFLAGS_EXTRA)" "$(CARGO)" build --release --manifest-path "$(WORLD_DIR)/Cargo.toml"
	@mkdir -p "$(USER_DIR)"
	cp -f "$(WORLD_BIN_SRC)" "$(WORLD_BIN_DST)"

-include $(MENU_DEP)

$(MENU_OBJ): $(MENU_SRC)
	@mkdir -p "$(MENU_OBJ_DIR)"
	$(CXX) $(OPT_FLAGS) -std=c++17 -Wall -Wextra -fPIC -MMD -MP $(QT_CFLAGS) -c "$<" -o "$@"

menu: check-tools $(MENU_OBJ)
	@mkdir -p "$(USER_DIR)"
	$(CXX) "$(MENU_OBJ)" -o "$(LAUNCHER_BIN)" $(RPATH_FLAG) $(QT_LIBS)

stage: texloader textlib world menu
	@mkdir -p "$(LIB_DIR)" "$(ASSETS_DST_DIR)"
	@if [ -d "$(ASSETS_SRC_DIR)" ]; then \
		cp -rn "$(ASSETS_SRC_DIR)/." "$(ASSETS_DST_DIR)/" 2>/dev/null || true; \
	fi
	@echo "Готово: усе зібрано та розкладено в $(USER_DIR)"

configs:
	@mkdir -p "$(USER_DIR)"
	@if [ ! -f "$(USER_DIR)/settings.sss" ] && [ -f "settings.sss" ]; then \
		cp -n "settings.sss" "$(USER_DIR)/settings.sss"; \
	fi
	@if [ ! -f "$(USER_DIR)/game.gcfg" ] && [ -f "game.gcfg" ]; then \
		cp -n "game.gcfg" "$(USER_DIR)/game.gcfg"; \
	fi

clean:
	rm -rf "$(MENU_OBJ_DIR)" "$(LIB_DIR)" "$(LAUNCHER_BIN)" "$(WORLD_BIN_DST)"

distclean: clean
	"$(CARGO)" clean --manifest-path "$(WORLD_DIR)/Cargo.toml"