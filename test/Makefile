JIB_DIR = ../lib/jiblink
JIB_OBJ = $(JIB_DIR)/target/debug/libjiblink.a
JIB_SRC = $(JIB_DIR)/src/embed.rs $(JIB_DIR)/src/lib.rs $(JIB_DIR)/src/rtc_timer_dev.rs $(JIB_DIR)/src/rtc_clock_dev.rs $(JIB_DIR)/Cargo.toml $(JIB_DIR)/Cargo.lock $(JIB_DIR)/cbindgen.toml
JIB_HDR = jiblink.h

EXE_NAME = main.o
SRC = main.cpp

all: $(EXE_NAME)

$(JIB_HDR): $(JIB_SRC)
	cbindgen --output $(JIB_HDR) $(JIB_DIR)

$(EXE_NAME): $(JIB_OBJ) $(JIB_HDR) $(SRC) ../src/auto_cmd.h
	g++ -g -o $(EXE_NAME) $(SRC) $(JIB_OBJ)

$(JIB_OBJ): $(JIB_SRC)
	cd $(JIB_DIR) && cargo +nightly build -Zbuild-std=core,alloc


.PHONY: clean
clean:
	rm -rf $(JIB_HDR) $(EXE_NAME)
	cd $(JIB_DIR) && cargo clean
