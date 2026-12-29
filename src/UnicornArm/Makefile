# On Linux: install the Unicorn development package (on Debian it is called libunicorn-dev)
# Call this Makefile

# You can also download the Unicorn source code and compile it. In this case, you can specify just the "arm" architecture
# and the resulting library will be much smaller. The commands to compile Unicorn from source are:

# mkdir build
# cd build
# cmake -DUNICORN_ARCH="arm" -DCMAKE_BUILD_TYPE=Release ..

# After that, call this Makefile setting the UNICORN variable to the Unicorn source directory (without the 'build' subdirectory):
# make UNICORN=/some/path/Unicorn
# And it will use libunicorn.a, the static library you just compiled, avoiding the dependency on any other external library.

# On Windows: download the Unicorn static binary release for mingw64 from the official repository on github.
# At the time of this writing, the latest release is https://github.com/unicorn-engine/unicorn/releases/download/2.1.4/windows-mingw64-static.7z
# I have tested with 2.1.4 and 2.0.1, newer versions may or may not work.
# Extract the contents of the 7z archive on a local folder, for example /some/path/Unicorn.
# Call this Makefile with the command line:
# make UNICORN=/some/path/Unicorn

include ../common.mak

ifeq ($(OSNAME),GNU/Linux)
ifeq ($(UNICORN),)
ifeq ($(SYS_CPU),2)
UNICORN_INC=-I$(SRC)/libunicorn/include
UNICORN_LIB=$(SRC)/libunicorn/libunicorn.a
else
UNICORN_LIB=-lunicorn
endif
else
UNICORN_INC=-I$(UNICORN)/include
UNICORN_LIB=$(UNICORN)/build/libunicorn.a
endif
endif

ifeq ($(OSNAME),Msys)
ifeq ($(UNICORN),)
ifeq ($(SYS_CPU),2)
UNICORN_INC=-I$(SRC)/libunicorn/include
UNICORN_LIB=$(SRC)/libunicorn/libunicorn.a
else
$(error Missing UNICORN parameter (UNICORN must point to your Unicorn root directory))
endif
else
UNICORN_INC=-I$(UNICORN)/include
UNICORN_LIB=$(UNICORN)/lib/libunicorn.a
endif
endif

ifeq ($(OSNAME),Haiku)
ifeq ($(UNICORN),)
$(error Missing UNICORN parameter (UNICORN must point to your Unicorn root directory))
else
UNICORN_INC=-I$(UNICORN)/include
UNICORN_LIB=-L$(UNICORN)/build -lunicorn
endif
endif

ifeq ($(OSNAME),Android)
UNICORN_INC=-I$(SRC)/libunicorn/include -Dwchar_t=uint32_t
UNICORN_LIB=$(SRC)/libunicorn/libunicorn.a
endif

SOURCE=ucarm.c
APPNAME=UnicornArm
APPID=ucAr
APPTYPE=plgi

CUSTOMPFLAGS=-I$(SRC)/libpumpkin/emulation -I$(SRC)/libpumpkin/emulation/arm $(UNICORN_INC)
EXTRALIBS=$(UNICORN_LIB)

include ../commonp.mak
include ../app.mak

ifeq ($(OSNAME),Msys)
STRIP=strip
endif
