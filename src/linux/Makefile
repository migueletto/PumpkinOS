include ../common.mak

PROGRAM=$(PUMPKINOS)/pumpkin
SOURCE=main.c
OBJS=$(SOURCE:%.c=%.o)

$(PROGRAM): $(OBJS)
	@echo Linking pumpkin
	@$(CC) -o $(PROGRAM) $(OBJS) -L$(BIN) -lpit -lpthread

clean:
	@rm -f $(PROGRAM) $(OBJS)
