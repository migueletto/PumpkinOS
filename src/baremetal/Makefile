include ../common.mak

PROGRAM=pumpkin.app
CUSTOMFLAGS=-I$(SRC)/libfatfs
SOURCE=crt0.c main.c
OBJS=$(SOURCE:%.c=%.o)

$(PROGRAM): $(OBJS) $(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a
	@echo Linking pumpkin
	ld -T c.ld -Map=output.map -o $(PROGRAM) $(OBJS) --start-group $(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a --end-group

clean:
	@rm -f $(PROGRAM) $(OBJS) output.map
