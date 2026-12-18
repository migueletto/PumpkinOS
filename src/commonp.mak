PCC       = m68k-palmos-gcc
ifdef WASM
PILRCFLAGS = -D WASM
endif
PILRC     = $(TOOLS)/pilrc -q -allowLargeRes $(PILRCFLAGS)
PRCBUILD  = $(TOOLS)/prcbuild
BUILDPRC  = build-prc
DLIBID    = $(shell expr $(SYS_OS) \* 64 + $(SYS_CPU) \* 8 + $(SYS_SIZE))
DLIB      = $(shell printf "dlib%04x.bin" $(DLIBID))

PALMOS    = $(SRC)/PalmOS
CUSTOMFLAGS=-DUNIX -I$(SRC)/libpumpkin -I$(SRC)/font -I$(PALMOS) -I$(PALMOS)/Core -I$(PALMOS)/Core/System -I$(PALMOS)/Dynamic -I$(PALMOS)/Core/UI -I$(PALMOS)/Libraries -I$(PALMOS)/Libraries/PalmOSGlue -I$(PALMOS)/Libraries/Pdi -I$(PALMOS)/Libraries/CPMLib -I$(PALMOS)/Libraries/INet -I$(PALMOS)/Libraries/SSL -I$(PALMOS)/Extensions/ExpansionMgr -I$(PALMOS)/Extensions/Bluetooth -I$(PALMOS)/Core/Hardware -I$(PALMOS)/Garmin -I$(PALMOS)/PalmOne -I$(PALMOS)/PalmOne/Common/System -I$(PALMOS)/PalmOne/68K/System -I$(PALMOS)/PalmOne/68K/Libraries/filebrowser -I$(PALMOS)/PalmOne/Common/Libraries/filebrowser -I$(PALMOS)/Sony -I$(PALMOS)/Sony/System -I$(PALMOS)/Sony/Libraries $(CUSTOMPFLAGS) -I$(PALMOS)/PalmOne/Common/Libraries/CameraMgr -I$(PALMOS)/PalmOne/68K/Libraries/CameraMgr -I$(PALMOS)/PalmOne/Common/Libraries/Imaging -I$(PALMOS)/PalmOne/68K/Libraries/Imaging
