include ../common.mak

INCS=-I. -Iglib_compat -Iqemu -Iqemu/include -Iinclude -Iqemu/tcg -include arm.h -Iqemu/target/arm
ifeq ($(SYS_CPU),2)
INCS+=-Iqemu/tcg/i386
else ifeq ($(SYS_CPU),1)
INCS+=-Iqemu/tcg/aarch64
endif

CUSTOMFLAGS=-D_GNU_SOURCE -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE -DNEED_CPU_H -DNDEBUG -Wstrict-prototypes -Wredundant-decls -fno-strict-aliasing -fno-common -fwrapv -DUNICORN_HAS_ARM -Wexpansion-to-defined -Wendif-labels -Wno-shift-negative-value -Wno-missing-include-dirs -Wempty-body -Wnested-externs -Wformat-security -Wformat-y2k -Winit-self -Wignored-qualifiers -Wold-style-definition -Wtype-limits -fvisibility=hidden $(INCS)
# -DUNICORN_LOGGING
ifeq ($(SYS_CPU),2)
CUSTOMFLAGS+=-mcx16 -Wold-style-declaration
else ifeq ($(SYS_CPU),1)
CUSTOMFLAGS+=-Wno-typedef-redefinition -Dwchar_t=uint32_t
endif

GLIB_SOURCE=glib_compat/glib_compat.c glib_compat/gtestutils.c glib_compat/garray.c glib_compat/gtree.c glib_compat/grand.c glib_compat/glist.c glib_compat/gmem.c glib_compat/gpattern.c glib_compat/gslice.c

QEMU_SOURCE=qemu/util/bitmap.c qemu/util/bitops.c qemu/util/crc32c.c qemu/util/cutils.c qemu/util/getauxval.c qemu/util/guest-random.c qemu/util/host-utils.c qemu/util/osdep.c qemu/util/qdist.c qemu/util/qemu-timer.c qemu/util/qemu-timer-common.c qemu/util/range.c qemu/util/qht.c qemu/util/pagesize.c qemu/util/cacheinfo.c qemu/util/oslib-posix.c qemu/crypto/aes.c qemu/softmmu/cpus.c qemu/softmmu/ioport.c qemu/softmmu/memory.c qemu/softmmu/memory_mapping.c qemu/softmmu/unicorn_vtlb.c qemu/softmmu/vl.c qemu/fpu/softfloat.c qemu/tcg/optimize.c qemu/tcg/tcg.c qemu/tcg/tcg-op.c qemu/tcg/tcg-op-gvec.c qemu/tcg/tcg-op-vec.c qemu/accel/tcg/cpu-exec.c qemu/accel/tcg/cpu-exec-common.c qemu/accel/tcg/cputlb.c qemu/accel/tcg/tcg-all.c qemu/accel/tcg/tcg-runtime.c qemu/accel/tcg/tcg-runtime-gvec.c qemu/accel/tcg/translate-all.c qemu/accel/tcg/translator.c qemu/target/arm/cpu.c qemu/target/arm/crypto_helper.c qemu/target/arm/debug_helper.c qemu/target/arm/helper.c qemu/target/arm/iwmmxt_helper.c qemu/target/arm/m_helper.c qemu/target/arm/neon_helper.c qemu/target/arm/op_helper.c qemu/target/arm/psci.c qemu/target/arm/tlb_helper.c qemu/target/arm/translate.c qemu/target/arm/vec_helper.c qemu/target/arm/vfp_helper.c qemu/target/arm/unicorn_arm.c qemu/hw/core/cpu.c qemu/exec.c qemu/exec-vary.c

SOURCE=$(GLIB_SOURCE) $(QEMU_SOURCE) uc.c list.c

PROGRAM=libunicorn

OBJS=$(SOURCE:%.c=%.o)
ARCMD=$(AR) -cr

$(PROGRAM).a: $(OBJS)
	@echo Creating $(PROGRAM).a
	@$(ARCMD) $(PROGRAM).a $(OBJS)

clean:
	@rm -f $(PROGRAM).a $(OBJS)
