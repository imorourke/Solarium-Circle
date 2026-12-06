#
# Makefile
#

include ../lib/circle-stdlib/Config.mk

OBJS	= main.o kernel.o

JIB_DIR = ../lib/jiblink
JIB_OBJ = $(JIB_DIR)/target/armv6-none-eabihf/release/libjiblink.a
JIB_SRC = $(JIB_DIR)/src/embed.rs $(JIB_DIR)/src/lib.rs $(JIB_DIR)/src/rtc_timer_dev.rs $(JIB_DIR)/src/rtc_clock_dev.rs $(JIB_DIR)/Cargo.toml $(JIB_DIR)/Cargo.lock $(JIB_DIR)/cbindgen.toml
JIB_HDR = jiblink.h

include $(CIRCLEHOME)/Rules.mk

DEFINE += -DDEFAULT_FONT=Font12x22
INCLUDE := $(CIRCLE_STDLIB_INCLUDES) $(INCLUDE)

LIBS := $(CIRCLE_STDLIB_LIBS)
EXTRALIBS += $(JIB_OBJ)

$(JIB_OBJ): $(JIB_SRC)
	cd $(JIB_DIR) && cargo +nightly build -Zbuild-std=core,alloc --target armv6-none-eabihf --release

$(JIB_HDR): $(JIB_OBJ)
	cbindgen --output $(JIB_HDR) $(JIB_DIR)

-include $(DEPS)
