include ../common.mak

PROGRAM=index
CUSTOMFLAGS=-I$(SRC)/libfatfs
SOURCE=main.c
OBJS=$(SOURCE:%.c=%.wasm)

$(PROGRAM).html: $(OBJS) $(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a
	@echo Building wasm artifacts
	@$(CC) -o $(PROGRAM).js -s JSPI $(OBJS) $(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a
	@cp template.html $(PROGRAM).html

clean:
	@rm -f $(PROGRAM).html $(PROGRAM).js $(PROGRAM).wasm $(OBJS)
