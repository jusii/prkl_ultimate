CROSS	     = riscv32-unknown-elf-
ELFTYPE      = elf32-littleriscv
ARCHITECTURE = riscv
# CPU architecture and ABI
MARCH ?= rv32i
MABI  ?= ilp32
# Header of the .cfw file: the family and product the loader is offered to
PRODFAMILY = U64MK2
PRODNAME   = C64\ Ultimate

include ../../../common/environment.mk

FPGA_PATH ?= $(PATH_SW)/../external

PRJ      =  kickburn
FINAL    =  $(RESULT)/$(PRJ).cfw $(RESULT)/$(PRJ).app $(RESULT)/$(PRJ).elf $(OUTPUT)/$(PRJ).sim
CONFIRM_MSG ?= \"Program\"
APPL_NAME   ?= \"Ultimate Application\"

SRCS_C   =	itu.c \
			dump_hex.c \
			codec.c \
			assert.c \
			profiler.c \
			croutine.c \
            event_groups.c \
            list.c \
            queue.c \
            tasks.c \
            timers.c \
            port.c \
            heap_3.c \
            ff.c \
            ffsystem.c \
            ffunicode.c \
            time.c \
            mdio.c \
			cmd_buffer.c \
            riscv_main.c \
             
SRCS_CC	 =  u64ii_init.cc \
			color_timings.cc \
			hdmi_scan.cc \
			usb_hwinit.cc \
			memory.cc \
			i2c_drv.cc \
			hw_i2c_drv.cc \
			nau8822.cc \
			small_printf.cc \
			flash.cc \
			w25q_flash.cc \
			s25fl_flash.cc \
			s25fl_l_flash.cc \
			pattern.cc \
			config.cc \
			filemanager.cc \
			file_device.cc \
			file_partition.cc \
			filesystem_root.cc \
			init_function.cc \
			c64.cc \
			u64_machine.cc \
			screen.cc \
			screen_vt100.cc \
			keyboard_c64.cc \
			keyboard_usb.cc \
			keyboard_vt100.cc \
			mystring.cc \
			size_str.cc \
			rtc_dummy.cc \
			task_menu.cc \
			userinterface.cc \
			ui_elements.cc \
			stream.cc \
			host_stream.cc \
			prog_flash.cc \
			product.cc \
			stream_uart.cc \
			path.cc \
			blockdev.cc \
			blockdev_flash.cc \
			disk.cc \
			partition.cc \
			file_system.cc \
			diskio.cc \
			directory.cc \
			file.cc \
			filesystem_fat.cc \
			dma_uart.cc \
			esp32.cc \
			wifi_cmd.cc \
			\
			usb_base.cc \
			usb_device.cc \
			usb_hub.cc \
			usb_hid.cc \
			\
			kickstart_u64ii.cc

VPATH +=	.
VPATH +=	$(PATH_SW)/FreeRTOS/Source/portable/risc-v
VPATH +=	$(PATH_SW)/FreeRTOS/Source/portable/risc-v/chip_specific_extensions/RV32I_CLINT_no_extensions
VPATH +=	$(PATH_SW)/portable/riscv
#VPATH +=	$(PATH_SW)/6502/sidcrt/target
VPATH +=	$(PATH_SW)/u64
VPATH +=    $(PATH_SW)/application/update_u2p
VPATH +=    $(PATH_SW)/../html
VPATH +=	$(PATH_SW)/u64ctrl/main
#VPATH +=    $(FPGA_PATH)
VPATH +=    ../ultimate/result

SRCS_ASM = kickstart_binaries_u64ii.s

SRCS_ASMS = crt0.S port_asm.S

SRCS_6502 = 

SRCS_BIN = chars.bin

# The Web Remote Control page and the scripts it loads, written to /Flash/html on request
SRCS_HTML = index.html
SRCS_JS = special.js cbm_prg_studio.js

SRCS_IEC = 

SRCS_NANO = nano_minimal.nan

PATH_INC =  $(addprefix -I, $(VPATH))
OPTIONS  = -march=$(MARCH) -mabi=$(MABI) -gdwarf-2 -ffunction-sections -DRISCV -Os -DOS -DUSB2513 -DRISC=1 -DSAFEMODE=1 -DIOBASE=0x10000000 -DU2P_IO_BASE=0x10100000
OPTIONS += -DCLOCK_FREQ=100000000 -DU64=2 -Wno-write-strings -fdata-sections -nostartfiles -mno-fdiv -DRECOVERYAPP=1
OPTIONS += -DCOMMERCIAL=1
# BRANDING=1 uses the Commodore names and logo in the user interface
BRANDING ?= 0
ifeq ($(BRANDING),1)
OPTIONS += -DBRANDING=1
endif
OPTIONS += -DKICKSTART=1
OPTIONS += -DKICKBURN=1
OPTIONS += -DCONFIRM_MSG="$(CONFIRM_MSG)"
OPTIONS += -DAPPL_NAME="$(APPL_NAME)"
COPTIONS = $(OPTIONS) -std=gnu99
CPPOPT   = $(OPTIONS) -std=gnu++11 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fpermissive
LINK 	 = ../update/linker.x
LIBS     = #../../../libs/riscv/lwip/result/liblwip.a
LFLAGS   = --gc-sections
LINKMETHOD = ld

include ../../../common/rules.mk

ifeq ($(BRANDING),1)
# The branded web page is the stock one with a few texts replaced
$(OUTPUT)/index.html: $(PATH_SW)/../html/index.html $(PATH_SW)/../html/index_c64u.sed
	@mkdir -p $(OUTPUT)
	@sed -f $(PATH_SW)/../html/index_c64u.sed $< > $@

index.o: $(OUTPUT)/index.html
	@echo Converting $(<F) html to $(@F)..
	@$(eval was := _binary_$(subst .,_,$(subst /,_,$(subst -,_,$<))))
	@$(eval becomes := _$(subst .,_,$(subst -,_,$(<F))))
	@$(OBJCOPY) -I binary -O $(ELFTYPE) --binary-architecture $(ARCHITECTURE) $< $(OUTPUT)/$@ \
	--rename-section .data=.rodata,alloc,load,readonly,data,contents \
	--redefine-sym $(was)_start=$(becomes)_start \
	--redefine-sym $(was)_size=$(becomes)_size \
	--redefine-sym $(was)_end=$(becomes)_end
endif

ultimate.chk: ../ultimate/result/ultimate.app
	@echo Calculating checksum of $< binary to $(@F)..
	@$(CHECKSUM) $< $(OUTPUT)/$(@F)

kickstart_binaries_u64ii.o: ../ultimate/result/ultimate.app

../ultimate/result/ultimate.app::
	make -C ../ultimate

kickstart_u64ii.o: kickstart_u64ii.cc $(INCLUDES) $(CHK_BIN) ultimate.chk
	@echo "Compiling $(notdir $<)"
	@cat $(addprefix $(OUTPUT)/,$(CHK_BIN)) $(OUTPUT)/ultimate.chk >$(OUTPUT)/checksums.h
	@$(CPP) $(CPPOPT) $(PATH_INC) -B. -c -Wa,-ahlms=$(OUTPUT)/$(@:.o=.lst) -o $(OUTPUT)/$(@F) $<


