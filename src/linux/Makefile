include ../common.mak

PROGRAM=$(PUMPKINOS)/pumpkin

SOURCE=main.c
OBJS=$(SOURCE:%.c=%.o)

ifdef NODLIB

$(PROGRAM): $(OBJS)
	@echo Linking pumpkin
	@$(CC) -o $(PROGRAM) $(OBJS) -L$(BIN) -Wl,--start-group -los -lpumpkin -lpit -lscriptlua $(UNICORN)/build/libunicorn.a -llsdl2 -lSDL2 -lGL -lm -Wl,--end-group

else

$(PROGRAM): $(OBJS)
	@echo Linking pumpkin
	@$(CC) -o $(PROGRAM) $(OBJS) -L$(BIN) -lpit -lpthread

endif

clean:
	@rm -f $(PROGRAM) $(OBJS)
