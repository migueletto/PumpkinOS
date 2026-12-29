include ../common.mak

CUSTOMFLAGS=-I$(SRC)/libfatfs
OBJS=main.o android_native_app_glue.o
LIBS=$(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(SRC)/libunicorn/libunicorn.a
ifdef BUILTIN_FILEIO
LIBS+=$(BIN)/libfatfs.a
endif
LDFLAGS=-shared -u ANativeActivity_onCreate -landroid -llog -lEGL -lGLESv3 -lm

BUILD_TOOLS ?= $(SDK)/build-tools/34.0.0
PLATFORM    ?= $(SDK)/platforms/android-$(ANDROID_API)/android.jar
AAPT2       := $(BUILD_TOOLS)/aapt2
ZIPALIGN    := $(BUILD_TOOLS)/zipalign
APKSIGNER   := $(BUILD_TOOLS)/apksigner
ADB         := $(SDK)/platform-tools/adb

BUILD       := .
LIB_DIR     := $(BUILD)/apk/lib/arm64-v8a
KEYSTORE    := $(BUILD)/debug.keystore
ASSETS      := $(BUILD)/assets
RES         := $(BUILD)/res

$(BUILD)/app.apk: $(BUILD)/unaligned.apk $(KEYSTORE)
	@echo Building app.apk
	@$(ZIPALIGN) -p -f 4 $(BUILD)/unaligned.apk $(BUILD)/aligned.apk
	@$(APKSIGNER) sign --ks $(KEYSTORE) --ks-pass pass:android --out $@ $(BUILD)/aligned.apk

$(BUILD)/unaligned.apk: AndroidManifest.xml $(LIB_DIR)/libmain.so $(wildcard $(VFS)/app_install/*.prc)
	@echo Building unaligned.apk
	@mkdir -p $(ASSETS)
	@cp $(VFS)/app_install/*.prc $(ASSETS)
	@$(AAPT2) compile --dir $(RES) -o $(RES)
	@$(AAPT2) link -I $(PLATFORM) --manifest AndroidManifest.xml -A $(ASSETS) -0 prc $(RES)/*.flat -o $@
	@cd $(BUILD)/apk && zip -q -0 -r ../unaligned.apk lib/

$(KEYSTORE):
	@echo Generating key
	@keytool -genkeypair -v -keystore $@ -storepass android -keypass android -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US" 2> /dev/null

$(LIB_DIR)/libmain.so: $(OBJS) $(LIBS)
	@mkdir -p $(LIB_DIR)
	@echo Linking libmain.so
	@$(CC) -o $(LIB_DIR)/libmain.so $(LDFLAGS) $(OBJS) $(LIBS)

main.o: main.c
	@echo Compiling $<
	@$(CC) $(CFLAGS) -c -o $@ $<

android_native_app_glue.o: $(GLUE_DIR)/android_native_app_glue.c
	@echo Compiling android_native_app_glue.c
	@$(CC) $(CFLAGS) -c -o $@ $<

run: $(BUILD)/app.apk
	$(ADB) install -r $<
	$(ADB) shell am start -n com.pumpkinos/android.app.NativeActivity
	$(ADB) logcat -c
	$(ADB) logcat PumpkinOS:V *:S

clean:
	@rm -f $(OBJS) $(LIB_DIR)/libmain.so $(BUILD)/app.apk $(BUILD)/aligned.apk $(BUILD)/unaligned.apk app.apk.idsig $(RES)/*.flat
	@rm -rf $(BUILD)/apk
	@rm -rf $(ASSETS)

keyclean:
	@rm -f $(KEYSTORE)
