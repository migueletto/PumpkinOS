include ../common.mak

PROGRAM=index
CUSTOMFLAGS=-I$(SRC)/libfatfs
SOURCE=main.c
OBJS=$(SOURCE:%.c=%.wasm)

pumpkin.zip: $(PROGRAM).html favicon.ico
	@echo Creating zip
	@zip -q pumpkin.zip $(PROGRAM).html $(PROGRAM).js $(PROGRAM).wasm favicon.ico

$(PROGRAM).html: template.html $(OBJS) $(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a
	@echo Building web resources
	@$(CC) -o $(PROGRAM).js -s JSPI $(OBJS) $(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a
	@cp template.html $(PROGRAM).html

clean:
	@rm -f $(PROGRAM).html $(PROGRAM).js $(PROGRAM).wasm $(OBJS) pumpkin.zip
