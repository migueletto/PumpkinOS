include ../common.mak

CUSTOMFLAGS=-I$(SRC)/libfatfs
OBJS=main.o android_native_app_glue.o
LIBS=$(BIN)/libpumpkin.a $(BIN)/libpit.a $(BIN)/libos.a $(BIN)/libfatfs.a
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

$(BUILD)/app.apk: $(BUILD)/unaligned.apk $(KEYSTORE)
	@echo Building app.apk
	@$(ZIPALIGN) -p -f 4 $(BUILD)/unaligned.apk $(BUILD)/aligned.apk
	@$(APKSIGNER) sign --ks $(KEYSTORE) --ks-pass pass:android --out $@ $(BUILD)/aligned.apk

$(BUILD)/unaligned.apk: AndroidManifest.xml $(LIB_DIR)/libmain.so
	@echo Building unaligned.apk
	@$(AAPT2) compile --dir res/ -o $(BUILD)/res/
	@$(AAPT2) link -I $(PLATFORM) --manifest AndroidManifest.xml $(BUILD)/res/*.flat -o $@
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

clean:
	@rm -f $(OBJS) $(LIB_DIR)/libmain.so $(BUILD)/app.apk $(BUILD)/aligned.apk $(BUILD)/unaligned.apk app.apk.idsig $(KEYSTORE)
	@rm -rf $(BUILD)/apk
