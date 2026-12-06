include ../common.mak
include ../commonp.mak

CRDATE := $(shell date +%s)

GIT := $(shell which git)
ifneq ($(GIT),)
ifneq ($(wildcard $(PUMPKINOS)/.git/HEAD),)
GIT_COMMIT_ID := -DGIT_COMMIT_ID=\"$(shell $(GIT) rev-parse --short HEAD)\"
GIT_CHANGED := $(shell $(GIT) status --porcelain)
ifneq ($(GIT_CHANGED),)
GIT_NOT_CLEAN=-DGIT_NOT_CLEAN
endif
GIT_TAG := $(shell $(GIT) name-rev --name-only --tags HEAD)
ifneq ($(GIT_TAG),undefined)
GIT_TAG_NAME := -DGIT_TAG_NAME=\"$(GIT_TAG)\"
endif
endif
endif

CUSTOMPFLAGS=-DCRDATE=$(CRDATE) -I./emulation -I./emulation/arm -I./emulation/darm -I./tos -Wno-multichar -I../libpit/custom_malloc/ -I../libemulation -DARMEMU -ffreestanding \
    $(HEAP_DEBUG) $(LOGTRAP) $(GIT_COMMIT_ID) $(GIT_NOT_CLEAN) $(GIT_TAG_NAME)

GPSLIB_SOURCE=GPSLib68K.c

GPDLIB_SOURCE=GPDLib.c

ARM_SOURCE=emulation/arm/armem.c emulation/arm/armemu.c emulation/arm/CPU.c emulation/arm/icache.c emulation/arm/MMU.c emulation/arm/RAM.c \
        emulation/arm/pxa_IC.c emulation/arm/cp15.c

DARM_SOURCE=emulation/darm/armv7.c emulation/darm/armv7-tbl.c emulation/darm/darm.c emulation/darm/darm-tbl.c emulation/darm/thumb.c \
         emulation/darm/thumb2.c emulation/darm/thumb2-decoder.c emulation/darm/thumb2-tbl.c emulation/darm/thumb-tbl.c

EMU_SYSTRAPS=emulation/AbtSysTrap.c emulation/AlmSysTrap.c emulation/AttnSysTrap.c emulation/BmpSysTrap.c emulation/CategorySysTrap.c emulation/ClipboardSysTrap.c emulation/CrcSysTrap.c emulation/CtlSysTrap.c emulation/DateSysTrap.c emulation/DaySysTrap.c emulation/DaysSysTrap.c emulation/DlkSysTrap.c emulation/DmSysTrap.c emulation/EncSysTrap.c emulation/ErrSysTrap.c emulation/EvtSysTrap.c emulation/ExgSysTrap.c emulation/FileSysTrap.c emulation/FldSysTrap.c emulation/FntSysTrap.c emulation/FontSysTrap.c emulation/FplSysTrap.c emulation/FrmSysTrap.c emulation/FtrSysTrap.c emulation/GetSysTrap.c emulation/GrfSysTrap.c emulation/GsiSysTrap.c emulation/HostSysTrap.c emulation/HwrSysTrap.c emulation/InsSysTrap.c emulation/KeySysTrap.c emulation/LocSysTrap.c emulation/LstSysTrap.c emulation/MemSysTrap.c emulation/MenuSysTrap.c emulation/PceSysTrap.c emulation/PenSysTrap.c emulation/PrefSysTrap.c emulation/PrgSysTrap.c emulation/PwdSysTrap.c emulation/RctSysTrap.c emulation/ResSysTrap.c emulation/SclSysTrap.c emulation/SecSysTrap.c emulation/SelectSysTrap.c emulation/SndSysTrap.c emulation/StrSysTrap.c emulation/TblSysTrap.c emulation/TimSysTrap.c emulation/TimeSysTrap.c emulation/UISysTrap.c emulation/WinSysTrap.c

EMU_SOURCE=emulation/emupalmos.c emulation/armsyscall.c emulation/omtrap.c emulation/pinstrap.c emulation/hdtrap.c emulation/serialtrap.c emulation/fstrap.c emulation/intltrap.c \
        emulation/flpemtrap.c emulation/flptrap.c emulation/accessortrap.c emulation/expansiontrap.c emulation/tsmtrap.c emulation/lmtrap.c emulation/navtrap.c emulation/netlibtrap.c \
        emulation/inetlibtrap.c emulation/gpdlibtrap.c emulation/sonyhrtrap.c emulation/irlibtrap.c emulation/btlibtrap.c emulation/camlibtrap.c emulation/photolibtrap.c \
        emulation/oemtrap.c emulation/systrap.c $(EMU_SYSTRAPS) emulation/m68k/m68kcpu.c emulation/softfloat/softfloat.c emulation/m68k/m68kops.c emulation/disasm.c \
        emulation/emu_notif_serde.c emulation/emu_launch_serde.c $(ARM_SOURCE) $(DARM_SOURCE) emulator.c

TOS_SOURCE=tos/tos.c tos/gemdos_impl.c tos/bios_impl.c tos/xbios_impl.c tos/vdi.c tos/aes.c

GLUE_SOURCE=BmpGlue.c CtlGlue.c DateGlue.c FldGlue.c FntGlue.c FrmGlue.c LstGlue.c MemGlue.c TblGlue.c TxtGlue.c WinGlue.c

SOURCE=launch_serde.c notif_serde.c build.c pumpkin.c deploy.c storage.c script.c fill.c AboutBox.c AddressSortLib.c AlarmMgr.c AttentionMgr.c Bitmap.c CharAttr.c ColorTable.c BtLib.c CamLib.c PhotoLib.c Category.c Clipboard.c ConnectionMgr.c ConsoleMgr.c Control.c CPMLib68KInterface.c SonyLib.c Crc.c DateTime.c Day.c DebugMgr.c DLServer.c Encrypt.c md5.c sha1.c ErrorBase.c Event.c ExgLib.c ExgMgr.c ExpansionMgr.c FatalAlert.c FeatureMgr.c Field.c FileStream.c Find.c FixedMath.c FloatMgr.c Font.c FontSelect.c Form.c FSLib.c Graffiti.c GraffitiReference.c GraffitiShift.c HAL.c HostControl.c IMCUtils.c INetMgr.c InsPoint.c IntlMgr.c IrLib.c Keyboard.c KeyMgr.c Launcher.c List.c LocaleMgr.c Localize.c Lz77Mgr.c Menu.c ModemMgr.c NetBitUtils.c NetMgr.c OverlayMgr.c Password.c PceNativeCall.c PdiLib.c PenInputMgr.c PenMgr.c PhoneLookup.c Preferences.c PrivateRecords.c Progress.c Rect.c ScrollBar.c SelTime.c SelDay.c SelTimeZone.c SerialLinkMgr.c SerialMgr.c SerialMgrOld.c SerialSdrv.c SerialVdrv.c SlotDrvrLib.c SoundMgr.c SslLib.c StringMgr.c SysEvtMgr.c SystemMgr.c SysUtils.c Table.c TelephonyMgr.c TextMgr.c TextServicesMgr.c TimeMgr.c UDAMgr.c UIColor.c UIControls.c UIResources.c VFSMgr.c VFSExplorer.c FileBrowser.c Window.c WindowAccessor.c FormAccessor.c HsExt.c Chat.c cmheap.c grail.c wav.c dia.c taskbar.c wman.c peditor.c syntax.c edit.c RegistryMgr.c language.c calibrate.c unzip.c junzip.c puff.c plibc.c dosbox.c ssfn_font.c logtrap.c $(GLUE_SOURCE) $(GPSLIB_SOURCE) $(GPDLIB_SOURCE) $(EMU_SOURCE) $(TOS_SOURCE)
#pumpkin_syscall.c

ifeq ($(OSNAME),Emscripten)

LAUNCHER=$(SRC)/Launcher
LAUNCHER_SOURCE=$(LAUNCHER)/Launcher.c $(LAUNCHER)/editstr.c $(LAUNCHER)/editbmp.c $(LAUNCHER)/editform.c $(LAUNCHER)/editbin.c $(LAUNCHER)/editsurf.c $(LAUNCHER)/editreg.c
LAUNCHER_OBJS=$(LAUNCHER_SOURCE:%.c=%.wasm)

PROGRAM=$(BIN)/libpumpkin.a
OBJS=$(SOURCE:%.c=%.wasm)
$(PROGRAM): $(OBJS) $(LAUNCHER_OBJS)
	@echo Creating libpumpkin.a
	@$(EM_AR) -cru $(PROGRAM) $(OBJS) $(LAUNCHER_OBJS)

emulation/systrap.wasm: emulation/systrap.c emulation/sc_case.c
	@echo Compiling $<
	@$(EM_CC) $(CFLAGS) -c emulation/systrap.c -o emulation/systrap.wasm

else ifeq ($(OSNAME),Kernel)

LAUNCHER=$(SRC)/Launcher
LAUNCHER_SOURCE=$(LAUNCHER)/Launcher.c $(LAUNCHER)/editstr.c $(LAUNCHER)/editbmp.c $(LAUNCHER)/editform.c $(LAUNCHER)/editbin.c $(LAUNCHER)/editsurf.c
LAUNCHER_OBJS=$(LAUNCHER_SOURCE:%.c=%.o)

PROGRAM=$(BIN)/libpumpkin.a
OBJS=$(SOURCE:%.c=%.o)
$(PROGRAM): $(OBJS) $(LAUNCHER_OBJS)
	@echo Creating libpumpkin.a
	@$(AR) -cr $(PROGRAM) $(OBJS) $(LAUNCHER_OBJS)

emulation/systrap.o: emulation/systrap.c emulation/sc_case.c
	@echo Compiling $<
	@$(CC) $(CFLAGS) -c emulation/systrap.c -o emulation/systrap.o

else

PROGRAM=$(BIN)/libpumpkin$(SOEXT)
OBJS=$(SOURCE:%.c=%.o)
$(PROGRAM): $(OBJS)
	@echo Linking libpumpkin$(SOEXT)
	@$(CC) -shared -o $(PROGRAM) $(OBJS) $(EXTLIBS) -L$(BIN) -lpit -lm
	@$(STRIP) $(PROGRAM)

emulation/systrap.o: emulation/systrap.c emulation/sc_case.c
	@echo Compiling $<
	@$(CC) $(CFLAGS) -c emulation/systrap.c -o emulation/systrap.o

endif

ifneq ($(GIT_COMMIT_ID),)
build.o: build.c $(PUMPKINOS)/.git/HEAD $(PUMPKINOS)/.git/index
	@echo Compiling $<
	@$(CC) $(CFLAGS) -c -o $@ $<
endif

notif_serde.c: notifications.struct $(LIBPUMPKIN)/serde.sh
	@echo Generating $@
	@$(LIBPUMPKIN)/serde.sh notif $<

emulation/emu_notif_serde.c: notifications.struct $(LIBPUMPKIN)/serde.sh
	@echo Generating $@
	@$(LIBPUMPKIN)/serde.sh notif $<

launch_serde.c: launchcodes.struct $(LIBPUMPKIN)/serde.sh
	@echo Generating $@
	@$(LIBPUMPKIN)/serde.sh launch $<

emulation/emu_launch_serde.c: launchcodes.struct $(LIBPUMPKIN)/serde.sh
	@echo Generating $@
	@$(LIBPUMPKIN)/serde.sh launch $<

logtrap.o: trapArgs.c trapArgs_SONY_HR_LIB.c m68kdasm.c logtrap.c
	@echo Compiling logtrap.c
	@$(CC) $(CFLAGS) -c -o $@ logtrap.c

logtrap.wasm: trapArgs.c trapArgs_SONY_HR_LIB.c m68kdasm.c logtrap.c
	@echo Compiling logtrap.c
	@$(EM_CC) $(CFLAGS) -c -o $@ logtrap.c

trapArgs.c: traps.txt gen_log.sh
	@echo Generating $@
	@./gen_log.sh 0

trapArgs_SONY_HR_LIB.c: traps.txt gen_log.sh
	@echo Generating $@
	@./gen_log.sh SONY_HR_LIB

clean:
	@rm -f $(PROGRAM) $(OBJS) $(LAUNCHER_OBJS) notif_serde.h notif_serde.c emulation/emu_notif_serde.h emulation/emu_notif_serde.c launch_serde.h launch_serde.c emulation/emu_launch_serde.h emulation/emu_launch_serde.c trapArgs.c trapArgs_SONY_HR_LIB.c
