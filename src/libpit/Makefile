include ../common.mak

CUSTOMFLAGS=-I$(SRC)/font -I$(SRC)/libfatfs -I$(SRC)/libbcm2835 -I./custom_malloc -D_DEFAULT_SOURCE

SOURCE=main.c sig.c sys.c math.c malloc.c strtol.c strtoul.c ctype.c bsearch.c sha1.c base64.c printf.c string.c ptr.c debug.c builtin.c list.c sock.c websocket.c io.c loadfile.c util.c bytes.c ts.c yuv.c graphic.c vfont.c surface.c time.c timeutc.c media.c xalloc.c endianness.c gps.c vfs.c vfslocal.c filter.c telnet.c ctelnet.c login.c pterm.c bmp.c findargs.c rgb.c average.c custom_malloc/custom_malloc.c

ifdef NO_SCRIPT
SOURCE+=noscript.c
else
SOURCE+=script.c
endif

ifndef NO_HTTP
SOURCE+=httpc.c httpd.c template.c
endif

ifdef NO_PTHREAD
ifdef BAREMETAL
SOURCE+=threadsc.c mutexsc.c
else ifdef WASM
SOURCE+=threadnull.c mutexnull.c
endif
else
SOURCE+=threadudp.c mutex.c
endif

ifdef BUILTIN_STRTOD
SOURCE+=strtod.c floatscan.c intscan.c
endif

ifdef BUILTIN_QSORT
SOURCE+=qsort.c
endif

ifdef BUILTIN_PRINTF
SOURCE+=vsnprintf.c vsscanf.c
endif

ifdef BUILTIN_FMODL
SOURCE+=fmodl.c
endif

ifdef BAREMETAL
SOURCE+=bm.c
endif

ifndef NO_MATH
LM=-lm
endif

ifdef WASM
OBJS=$(SOURCE:%.c=%.wasm)
else
OBJS=$(SOURCE:%.c=%.o)
endif

ifdef NO_DLIB

PROGRAM=$(BIN)/libpit.a
all: $(PROGRAM)
$(PROGRAM): $(OBJS)
	@echo Creating libpit.a
	$(AR) -cr $(PROGRAM) $(OBJS)

else

PROGRAM=$(BIN)/libpit$(SOEXT)
all: $(PROGRAM)
$(PROGRAM): $(OBJS)
	@echo Linking libpit$(SOEXT)
	@$(CC) -shared -o $(PROGRAM) $(OBJS) -lpthread $(EXTLIBS) $(LM)
	@$(STRIP) $(PROGRAM)

endif

clean:
	@rm -f $(PROGRAM) $(OBJS)
