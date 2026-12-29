include common.mak

DIRS=../bin ../lib ../tools ../vfs/app_card/PALM/Programs ../vfs/app_install ../vfs/app_storage ../vfs/app_tos/A ../vfs/app_tos/B ../vfs/app_tos/C/hd
BASE_MODULES=pilrc prcbuild libpit libpumpkin libos BOOT Launcher Preferences compat

ifeq ($(OSNAME),GNU/Linux)

ifneq ($(wildcard /usr/include/SDL3/SDL.h),)
WINDOW_MODULE=liblsdl3
else ifneq ($(wildcard /usr/include/SDL2/SDL.h),)
WINDOW_MODULE=liblsdl2
else ifneq ($(wildcard /usr/include/wayland-client.h),)
WINDOW_MODULE=libwwayland
else ifneq ($(wildcard /usr/include/xcb/xcb_ewmh.h),)
WINDOW_MODULE=libwxcb
else
ERROR=make_error
ERROR_MSG=Could not find SDL3, SDL2, Wayland or XCB development headers
endif

ifneq ($(UNICORN),)
UNICORN_MODULE=UnicornArm
else ifeq ($(SYS_CPU),2)
UNICORN_MODULE=libunicorn UnicornArm
else ifneq ($(wildcard /usr/include/unicorn/unicorn.h),)
UNICORN_MODULE=UnicornArm
endif

ifdef SLIM
EXTRA_MODULES=$(WINDOW_MODULE) libfatfs linux
else
EXTRA_MODULES=$(UNICORN_MODULE) $(WINDOW_MODULE) lua Command vi LuaSyntax Japanese libaalsa linux
endif

else ifeq ($(OSNAME),filc)

WINDOW_MODULE=libwnull
UNICORN_MODULE=
EXTRA_MODULES=$(UNICORN_MODULE) $(WINDOW_MODULE) Command vi LuaSyntax Japanese linux

else ifeq ($(OSNAME),Msys)

ifneq ($(UNICORN),)
UNICORN_MODULE=UnicornArm
else ifeq ($(SYS_CPU),2)
UNICORN_MODULE=libunicorn UnicornArm
endif

EXTRA_MODULES=$(UNICORN_MODULE) lua Command vi LuaSyntax Japanese windows

else ifeq ($(OSNAME),Haiku)

ifneq ($(UNICORN),)
UNICORN_MODULE=UnicornArm
endif

EXTRA_MODULES=$(UNICORN_MODULE) lua Command vi LuaSyntax liblsdl2 Japanese haiku

else ifeq ($(OSNAME),baremetal)

EXTRA_MODULES=libfatfs baremetal

else ifeq ($(OSNAME),wasm)

EXTRA_MODULES=libfatfs wasm

else ifeq ($(OSNAME),Android)

UNICORN_MODULE=libunicorn
ifdef BUILTIN_FILEIO
EXTRA_MODULES=$(UNICORN_MODULE) libfatfs android
else
EXTRA_MODULES=$(UNICORN_MODULE) android
endif

endif

MODULES=$(BASE_MODULES) $(EXTRA_MODULES)
CLEAN_MODULES=$(addsuffix _clean,$(MODULES))

all: messages $(ERROR) $(DIRS) $(MODULES)
	@echo "$(COLOR_CYAN)End$(COLOR_END)"

messages:
	@echo "$(COLOR_CYAN)Building PumpkinOS$(COLOR_END)"
	@echo "$(COLOR_CYAN)Platform:$(COLOR_END) $(OSNAME) $(BITS) bits"
	@echo "$(COLOR_CYAN)Modules:$(COLOR_END) $(MODULES)"
	@echo "$(COLOR_CYAN)Compiler flags:$(COLOR_END) $(CFLAGS)"

make_error:
	@echo "$(COLOR_RED)ERROR: $(ERROR_MSG)$(COLOR_END)"
	@exit 1

$(DIRS):
	@echo "$(COLOR_GREEN)Creating directory $@$(COLOR_END)"
	@mkdir -p $@

$(MODULES):
	@echo "$(COLOR_GREEN)Building $@$(COLOR_END)"
	@$(MAKE) -s --no-print-directory -j -C $@

clean: $(CLEAN_MODULES)

$(CLEAN_MODULES):
	@echo "$(COLOR_GREEN)Cleaning $(subst _clean,,$@)$(COLOR_END)"
	@$(MAKE) -s --no-print-directory -C $(subst _clean,,$@) clean

.PHONY: all clean conf $(MODULES) $(CLEAN_MODULES)
