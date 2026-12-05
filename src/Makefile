#
# Makefile
#

include ../lib/circle-stdlib/Config.mk

OBJS	= main.o kernel.o

JIB_DIR = ../lib/jib
JIB_OBJ = $(JIB_DIR)/target/armv6-none-eabihf/debug/libjib_computer.a
JIB_SRC = $(JIB_DIR)/src/circle.rs $(JIB_DIR)/src/lib.rs $(JIB_DIR)/Cargo.toml
JIB_HDR = jibcomputer.h

include $(CIRCLEHOME)/Rules.mk

INCLUDE := $(CIRCLE_STDLIB_INCLUDES) $(INCLUDE)

LIBS := $(CIRCLE_STDLIB_LIBS)
EXTRALIBS += $(JIB_OBJ)

$(JIB_OBJ): $(JIB_SRC)
	cd lib/jib && cargo +nightly build

$(JIB_HDR): $(JIB_SRC)
	cbindgen --output $(JIB_HDR) $(JIB_DIR)

-include $(DEPS)
