ifeq ($(PUMPKINOS),)
ifneq ($(wildcard ../script/pumpkin.lua),)
PUMPKINOS=..
else ifneq ($(wildcard ../../script/pumpkin.lua),)
PUMPKINOS=../..
else
$(error Set variable PUMPKINOS to the root of your PumpkinOS installation)
endif
endif

BIN=$(PUMPKINOS)/bin
SRC=$(PUMPKINOS)/src
VFS=$(PUMPKINOS)/vfs
TOOLS=$(PUMPKINOS)/tools
LIBPIT=$(SRC)/libpit
LIBPUMPKIN=$(SRC)/libpumpkin
STUBS=syscalls_stubs

SYSNAME=pit
VERSION=1.0

ifeq ($(MACHINE),)
MACHINE := $(shell uname -m)
endif

ifeq ($(findstring arm,$(MACHINE)),arm)
SYS_CPU=1
SYS_ENDIAN=1
ifeq ($(BITS),)
BITS=32
endif
else ifeq ($(MACHINE),aarch64)
SYS_CPU=1
SYS_ENDIAN=1
ifeq ($(BITS),)
BITS=32
endif
MBITS=
else ifeq ($(MACHINE),x86_64)
SYS_ENDIAN=1
SYS_CPU=2
ifeq ($(BITS),)
BITS=64
endif
MBITS=
else ifeq ($(MACHINE),x86_32)
SYS_ENDIAN=1
SYS_CPU=2
ifeq ($(BITS),)
BITS=32
MBITS=-m$(BITS)
endif
else ifeq ($(MACHINE),i686)
SYS_ENDIAN=1
SYS_CPU=2
ifeq ($(BITS),)
BITS=32
endif
MBITS=-m$(BITS)
else ifeq ($(MACHINE),i386)
SYS_ENDIAN=1
SYS_CPU=2
ifeq ($(BITS),)
BITS=32
endif
MBITS=-m$(BITS)
else ifeq ($(MACHINE),ppc64le)
SYS_ENDIAN=1
SYS_CPU=3
# ppc64 would be BIG_ENDIAN 4?
else
$(error Unknown CPU $(MACHINE))
endif

ifeq ($(BITS),32)
SYS_SIZE=1
else ifeq ($(BITS),64)
SYS_SIZE=2
else
$(error Missing BITS parameter (must be either 32 or 64))
endif

AR=ar
NM=nm -j -u

ifneq (,$(wildcard /boot/firmware/config.txt))
RPI=4
RPI_DEFS=-DRPI=$(RPI)
endif

ifeq ($(OSNAME),)
OSNAME := $(shell uname -o)
endif

REAL_OSNAME := $(shell uname -o)

ifeq ($(OSNAME),GNU/Linux)
SYS_OS=1
EXTLIBS=-lrt -ldl
SOEXT=.so
LUAPLAT=linux
OS=Linux
OSDEFS=$(MBITS) -DLINUX $(RPI_DEFS) -DSOEXT=\"$(SOEXT)\"
CC=gcc
FC=gfortran

else ifeq ($(OSNAME),filc)
SYS_OS=1
EXTLIBS=-lrt -ldl
SOEXT=.so
LUAPLAT=linux
OS=Linux
OSDEFS=$(MBITS) -DLINUX $(RPI_DEFS) -DSOEXT=\"$(SOEXT)\"
CC=filcc
WARN_FLAGS=-Wno-typedef-redefinition -DFILC -O2

else ifeq ($(OSNAME),Msys)
SYS_OS=2
EXTLIBS=-lwsock32 -lws2_32
SOEXT=.dll
LUAPLAT=mingw
OS=Windows
OSDEFS=$(MBITS) -DWINDOWS -DWINDOWS$(BITS) -DSOEXT=\"$(SOEXT)\"
ifeq ($(REAL_OSNAME),GNU/Linux)
CC=x86_64-w64-mingw32-gcc-win32
CPP=x86_64-w64-mingw32-g++-win32
WINDRES=x86_64-w64-mingw32-windres
OSDEFS+=-DWIN32
else
CC=gcc
CPP=g++
WINDRES=windres
endif

else ifeq ($(OSNAME),Serenity)
ifeq ($(SERENITY),)
$(error Missing SERENITY parameter (must point to SerenityOS home directory))
endif
SYS_OS=3
EXTLIBS=
SOEXT=.so
LUAPLAT=linux
OS=Serenity
OSDEFS=$(MBITS) -DSERENITY -DSOEXT=\"$(SOEXT)\" -I$(SERENITY)/Build/x86_64/Root/usr/include -D_GNU_SOURCE
CC=$(SERENITY)/Toolchain/Local/x86_64/bin/x86_64-pc-serenity-gcc

else ifeq ($(OSNAME),Android)

ANDROID_API ?= 34
SDK ?= $(HOME)/Android/Sdk
NDK ?= $(SDK)/ndk/27.0.12077973
GLUE_DIR := $(NDK)/sources/android/native_app_glue

SYS_CPU=1
SYS_OS=4
SOEXT=.so
OS=Android
OSDEFS=-DSOEXT=\"$(SOEXT)\" -DANDROID -I$(GLUE_DIR)
CC=$(NDK)/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android$(ANDROID_API)-clang
ANDROID=1
BATTERY=1
NO_DLIB=1
NO_PTHREAD=1
NO_SCRIPT=1
NO_PROCESS=1
BUILTIN_LAUNCHER=1
BUILTIN_PREFS=1
BUILTIN_UNICORN=1

else ifeq ($(OSNAME),wasm)
SYS_OS=5
SOEXT=.a
OS=wasm
OSDEFS=-DSOEXT=\"$(SOEXT)\" -DWASM
CC=emcc
SLIM=1
BUILTIN_FILEIO=1
NO_NETWORK=1
WASM=1
CSTD=-std=gnu99

else ifeq ($(OSNAME),baremetal)
SYS_OS=6
SOEXT=.a
OS=baremetal
MBITS=-m64
OSDEFS=$(MBITS) -DSOEXT=\"$(SOEXT)\" -nostdlib -nostartfiles -nodefaultlibs -falign-functions=16 -fomit-frame-pointer -mno-red-zone -fno-builtin -fno-pie -mcmodel=large -fno-tree-vectorize -DBAREMETAL
# -fno-tree-vectorize: avoid using xmm registers
# -fsanitize=alignment -fsanitize-undefined-trap-on-error: help debuging memory alignment faults
CC=gcc
SLIM=1
BUILTIN_FILEIO=1
NO_NETWORK=1
BAREMETAL=1

else ifeq ($(OSNAME),Haiku)
SYS_OS=7
EXTLIBS=-lnetwork
SOEXT=.so
LUAPLAT=posix
OS=Haiku
OSDEFS=$(MBITS) -DHAIKU -DSOEXT=\"$(SOEXT)\"
CC=gcc
FC=gfortran

else
$(error Unknown OS $(OSNAME))
endif

ifeq ($(TYPE),release)
OPTIMIZATION=-O3 -g
HEAP_DEBUG=-DHEAP_DEBUG
#MUTE_DEBUG=-DMUTE_DEBUG
MUTE_MONITOR=-DMUTE_MONITOR
STRIP=strip
else
OPTIMIZATION=-g
HEAP_DEBUG=-DHEAP_DEBUG
LOGTRAP=-DLOGTRAP
BUILD_DEBUG=-DBUILD_DEBUG
STRIP=touch
endif

ifeq ($(CSTD),)
ifeq ($(USE_C99),no)
CSTD=
else
CSTD=-std=c99
endif
endif

ifneq ($(APPID),)
FAPPID=-DAPPID=\'$(APPID)\'
endif

OPTFLAGS=

ifdef SLIM
NO_MATH=1
NO_DLIB=1
NO_PTHREAD=1
NO_SCRIPT=1
NO_PROCESS=1
BUILTIN_ALLOC=1
BUILTIN_STRING=1
BUILTIN_STRTOD=1
BUILTIN_QSORT=1
BUILTIN_PRINTF=1
BUILTIN_FMODL=1
BUILTIN_LAUNCHER=1
BUILTIN_PREFS=1
OPTFLAGS+=-DSLIM
endif

ifdef BATTERY
OPTFLAGS+=-DBATTERY
endif
ifdef NO_MATH
OPTFLAGS+=-DNO_MATH
endif
ifdef NO_DLIB
OPTFLAGS+=-DNO_DLIB
endif
ifdef NO_PTHREAD
OPTFLAGS+=-DNO_PTHREAD
endif
ifdef NO_NETWORK
OPTFLAGS+=-DNO_NETWORK
NO_HTTP=1
endif
ifdef NO_HTTP
OPTFLAGS+=-DNO_HTTP
endif
ifdef NO_SCRIPT
OPTFLAGS+=-DNO_SCRIPT
endif
ifdef NO_PROCESS
OPTFLAGS+=-DNO_PROCESS
endif
ifdef BUILTIN_FILEIO
OPTFLAGS+=-DBUILTIN_FILEIO
endif
ifdef BUILTIN_ALLOC
OPTFLAGS+=-DBUILTIN_ALLOC
endif
ifdef BUILTIN_STRING
OPTFLAGS+=-DBUILTIN_STRING
endif
ifdef BUILTIN_STRTOD
OPTFLAGS+=-DBUILTIN_STRTOD
endif
ifdef BUILTIN_QSORT
OPTFLAGS+=-DBUILTIN_QSORT
endif
ifdef BUILTIN_PRINTF
OPTFLAGS+=-DBUILTIN_PRINTF
endif
ifdef BUILTIN_FMODL
OPTFLAGS+=-DBUILTIN_FMODL
endif
ifdef BUILTIN_LAUNCHER
OPTFLAGS+=-DBUILTIN_LAUNCHER
endif
ifdef BUILTIN_PREFS
OPTFLAGS+=-DBUILTIN_PREFS
endif
ifdef BUILTIN_COMMAND
OPTFLAGS+=-DBUILTIN_COMMAND
endif
ifdef BUILTIN_UNICORN
OPTFLAGS+=-DBUILTIN_UNICORN
endif

SYSDEFS=-DSYS_CPU=$(SYS_CPU) -DSYS_SIZE=$(SYS_SIZE) -DSYS_OS=$(SYS_OS) -DSYS_ENDIAN=$(SYS_ENDIAN)
CPPFLAGS=-Wall -Wno-unknown-pragmas -fsigned-char -Wno-multichar $(WARN_FLAGS) $(OPTIMIZATION) -fPIC -fno-stack-protector -I$(LIBPIT) -DSYSTEM_NAME=\"$(SYSNAME)\" -DSYSTEM_VERSION=\"$(VERSION)\" -DSYSTEM_OS=\"$(OS)\" -DAPPNAME="\"$(APPNAME)\"" $(FAPPID) $(CUSTOMFLAGS) $(SYSDEFS) $(OSDEFS) $(MUTE_DEBUG) $(MUTE_MONITOR) $(BUILD_DEBUG) -DLOGTRAP_SYS $(OPTFLAGS)
CFLAGS=$(CPPFLAGS) -ffreestanding $(CSTD)
HOSTCFLAGS=-Wall
FFLAGS=-fPIC $(OPTIMIZATION)

ifneq ($(REAL_OSNAME),Msys)
COLOR_GREEN=\033[0;1;32m
COLOR_CYAN=\033[0;1;36m
COLOR_RED=\033[0;1;31m
COLOR_END=\033[0m
endif

ifdef HOSTCC
%.o: %.c
	@echo Compiling $<
	@$(HOSTCC) $(CFLAGS) -c -o $@ $<
else ifdef WASM
%.wasm: %.c
	@echo Compiling $<
	@$(CC) $(CFLAGS) -c -o $@ $<
else
%.o: %.c
	@echo Compiling $<
	@$(CC) $(CFLAGS) -c -o $@ $<
endif

%.fo: %.f90
	@echo Compiling $<
	@$(FC) $(FFLAGS) -c -o $@ $<
