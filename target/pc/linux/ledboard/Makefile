#
# Host test of the light board code (u64/bling_board.cc) with a stand-in for its registers
# (software/test/led_board/led_board_test.cc).
#
#   make          build
#   make test     build and run
#   make golden BLING=<older bling_board.cc>   write software/test/led_board/golden.inc again
#
PRJ      =  ledboard
FINAL    =  $(RESULT)/$(PRJ)

include ../../../common/environment.mk

VPATH +=	$(PATH_SW)/test/led_board
VPATH +=	$(PATH_SW)/u64
VPATH +=	$(PATH_SW)/chan_fat/ff14/source
VPATH :=    $(PATH_SW)/test/led_board/stubs $(PATH_SW)/test/stubs $(PATH_SW)/test/configio/stubs $(PATH_SW)/chan_fat/pc $(VPATH)

CROSS     =
CC		  = $(CROSS)gcc
CPP		  = $(CROSS)g++
LD		  = $(CROSS)ld
OBJDUMP   = $(CROSS)objdump
OBJCOPY	  = $(CROSS)objcopy
SIZE	  = $(CROSS)size

.SUFFIXES:

SRCS_C   =	dump_hex.c \
            ff.c \
            ffunicode.c \
            ffsystem.c

# The file under test; "make golden" takes an older one, which has no power_led.cc
BLING     ?= $(PATH_SW)/u64/bling_board.cc
POWER_LED ?= power_led.cc

SRCS_CC	 =  small_printf.cc \
			mystring.cc \
			file_device.cc \
			file_partition.cc \
			path.cc \
			pattern.cc \
			blockdev.cc \
			blockdev_emul.cc \
			blockdev_file.cc \
			blockdev_ram.cc \
			disk.cc \
			partition.cc \
			file_system.cc \
			diskio.cc \
			directory.cc \
			file.cc \
			filesystem_fat.cc \
			filesystem_d64.cc \
			filesystem_t64.cc \
			filesystem_root.cc \
			filesystem_iso9660.cc \
			filemanager.cc \
			embedded_d64.cc \
			size_str.cc \
			init_function.cc \
			config.cc \
			$(POWER_LED) \
			led_board_test.cc

SRCS_ASM =
SRCS_6502 =
SRCS_BIN =
SRCS_IEC =
SRCS_NANO =

PATH_INC =  $(addprefix -I, $(VPATH)) -I$(RESULT)
OPTIONS  = -g -ffunction-sections -O1 -DRUNS_ON_PC -DSAFEMODE -DRECOVERYAPP -Wno-format -Wno-format-extra-args
COPTIONS = $(OPTIONS) -std=c99
CPPOPT   = $(OPTIONS) -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-access-control -fpermissive
ifeq ($(OLD),1)
CPPOPT  += -DMAKE_GOLDEN
PATH_INC := -I$(dir $(BLING)) $(PATH_INC)
endif
LIBS     = -lgcc
LFLAGS   = --gc-sections

include ../../../common/rules.mk

# Three changes to the file under test: the registers are the object of the test, the settings
# are not in a flash, and effects(), where the effects keep their state, counts its calls.
$(RESULT)/bling_board_under_test.inc: $(BLING) | $(RESULT)
	@sed -e 's/^#define LEDSTRIP_DATA .*/#define LEDSTRIP_DATA led_registers/' \
	     -e 's/^    register_store(0x44524557, \(.*\), cfg_definition);/    cfg = new ConfigStore(NULL, \1, cfg_definition, this);/' \
	     -e '/^static struct t_effects &effects(void)/{n;s/{/{ effects_used++;/;}' $(BLING) > $@

led_board_test.o: $(RESULT)/bling_board_under_test.inc

$(RESULT)/$(PRJ): $(OBJS_C) $(OBJS_CC) $(OBJS_ASM) $(OBJS_6502) $(OBJS_BIN) $(OBJS_IEC) $(OBJS_NANO)
	@echo Linking...
	$(CPP) $(ALL_OBJS) $(LLIB) -o $(RESULT)/$(PRJ) $(LIBS)

test: all
	@$(RESULT)/$(PRJ)

# The checksums of an older bling_board.cc (with its bling_board.h beside it)
golden:
	@$(MAKE) --no-print-directory clean >/dev/null
	@$(MAKE) --no-print-directory POWER_LED= BLING=$(BLING) OLD=1 all >/dev/null
	@$(RESULT)/$(PRJ) 2> $(PATH_SW)/test/led_board/golden.inc >/dev/null
	@$(MAKE) --no-print-directory clean >/dev/null
