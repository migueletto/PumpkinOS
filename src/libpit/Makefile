include ../common.mak

CUSTOMFLAGS=-I$(SRC)/font -I$(SRC)/libfatfs -I$(SRC)/libbcm2835 -I./custom_malloc -D_DEFAULT_SOURCE

SOURCE=main.c sig.c sys.c math.c malloc.c strtol.c strtoul.c ctype.c bsearch.c sha1.c base64.c printf.c string.c ptr.c debug.c builtin.c list.c sock.c websocket.c io.c loadfile.c util.c bytes.c ts.c yuv.c graphic.c vfont.c surface.c time.c timeutc.c media.c xalloc.c endianness.c gps.c vfs.c vfslocal.c filter.c telnet.c ctelnet.c login.c pterm.c bmp.c findargs.c rgb.c average.c custom_malloc/custom_malloc.c

ifdef NODLIB

PROGRAM=$(BIN)/libpit.a
#OBJS=$(SOURCE:%.c=%.o) threadnull.o mutexnull.o fmodl.o strtod.o floatscan.o intscan.o qsort.o vsnprintf.o vsscanf.o
OBJS=$(SOURCE:%.c=%.o) script.o threadsc.o mutexsc.o httpc.o httpd.o template.o
all: $(PROGRAM)
$(PROGRAM): $(OBJS)
	@echo Creating libpit.a
	@$(AR) -cr $(PROGRAM) $(OBJS)

else

PROGRAM=$(BIN)/libpit$(SOEXT)
OBJS=$(SOURCE:%.c=%.o) script.o threadudp.o mutex.o httpc.o httpd.o template.o
all: $(PROGRAM)
$(PROGRAM): $(OBJS)
	@echo Linking libpit$(SOEXT)
	@$(CC) -shared -o $(PROGRAM) $(OBJS) -lpthread $(EXTLIBS) -lm
	@$(STRIP) $(PROGRAM)

endif

clean:
	@rm -f $(PROGRAM) $(OBJS)
