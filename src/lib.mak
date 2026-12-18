ifdef WASM
OBJS=$(SOURCE:%.c=%.wasm)
else
OBJS=$(SOURCE:%.c=%.o)
endif
LIB=$(BIN)/$(PROGRAM)
ARCMD=$(AR) -cr

ifdef NO_DLIB

$(LIB).a: $(OBJS)
	@echo Creating $(PROGRAM).a
	@$(ARCMD) $(LIB).a $(OBJS)

else

$(LIB)$(SOEXT): $(EXTDEPS) $(OBJS)
	@echo Linking $(PROGRAM)$(SOEXT)
	@$(CC) -shared -o $(LIB)$(SOEXT) $(OBJS) -L$(BIN) -lpit $(LIBS)
	@$(STRIP) $(LIB)$(SOEXT)

endif

clean: $(EXTCLEANDEPS)
	@rm -f $(LIB)$(SOEXT) $(LIB).a $(OBJS) $(EXTCLEAN)
