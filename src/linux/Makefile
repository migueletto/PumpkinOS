include ../common.mak

PROGRAM=$(PUMPKINOS)/pumpkin
CUSTOMFLAGS=-I$(SRC)/libfatfs

ifdef SLIM

SOURCE=smain.c
OBJS=$(SOURCE:%.c=%.o)

$(PROGRAM): $(OBJS) $(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a $(BIN)/liblsdl2.a
	@echo Linking pumpkin
	@$(CC) -o $(PROGRAM) $(OBJS) -Wl,--start-group $(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a $(BIN)/liblsdl2.a -lSDL2 -lGL -Wl,--end-group

else

SOURCE=main.c
OBJS=$(SOURCE:%.c=%.o)

$(PROGRAM): $(OBJS)
	@echo Linking pumpkin
	@$(CC) -o $(PROGRAM) $(OBJS) -L$(BIN) -lpit -lpthread

endif

clean:
	@rm -f $(PROGRAM) $(OBJS)

