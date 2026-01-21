CC := gcc
CFLAGS := -std=c99 -I ./include/ -fPIC -D_DEFAULT_SOURCE
CFLAGS_RELEASE := -O3
CFLAGS_DEBUG := -O0 -g2 -fsanitize=leak -fsanitize=undefined -fstack-protector-all -Wall -Wextra -Wmismatched-dealloc -D__DEBUG__

CFLAGS_TST_DEBUG := -std=c99 -I ./include/ -D_DEFAULT_SOURCE -DATLIB_INTERNALS -O0 -g2 -fsanitize=leak -fsanitize=undefined -fstack-protector-all -Wall -Wextra -Wmismatched-dealloc -D__DEBUG__
CFLAGS_TST_RELEASE := -std=c99 -I ./include/ -D_DEFAULT_SOURCE -DATLIB_INTERNALS -O3

SRC := ./src
TST := ./test
BIN := ./bin
LIB := $(shell eval echo ~$$USER)/.atlib

C_SRC := $(wildcard $(SRC)/*.c)
C_OBJ_RLS := ${C_SRC:%.c=%.o} 
C_OBJ_DBG := ${C_SRC:%.c=%_debug.o}

C_TST := $(wildcard $(TST)/*.c)
C_TST_OBJ_RLS := ${C_TST:%.c=%}
C_TST_OBJ_DBG := ${C_TST:%.c=%_debug}
C_TST_OBJS := $(C_TST_OBJ_RLS) $(C_TST_OBJ_DBG)

SCRIPTS := $(wildcard $(TST)/*.py)

VERSION := 0.1.0a
TARGET_RELEASE_NAME := libatlib.so.$(VERSION)
TARGET_RELEASE := $(BIN)/$(TARGET_RELEASE_NAME)
TARGET_DEBUG_NAME := libatlib_debug.so.$(VERSION)
TARGET_DEBUG := $(BIN)/$(TARGET_DEBUG_NAME)

.PHONY: all clean install test pys run_test

all: $(TARGET_RELEASE) $(TARGET_DEBUG)

test: export LD_LIBRARY_PATH=$(shell pwd)/$(BIN)
test: CFLAGS := $(CFLAGS) -DATLIB_INTERNALS
#test: $(TARGET_RELEASE) $(TARGET_DEBUG) $(C_TST_OBJ_RLS) $(C_TST_OBJ_DBG)
test: pys
test: $(TARGET_RELEASE) $(TARGET_DEBUG)
test: run_test

pys: $(SCRIPTS)
	@(./$< && echo "Script $<... \033[32;1;4mPASSED!\033[0m\n") || \
		echo "Script $<... \033[31;1;4mFAILED!\033[0m\n"

run_test: $(C_TST_OBJS)
	@(./$< 2>&1 && echo "Test $@... \033[32;1;4mPASSED!\033[0m\n") || \
		echo "Test $@... \033[31;1;4mFAILED!\033[0m\n"

$(C_TST_OBJ_RLS): $(C_TST)
	@$(CC) $< -lat $(CFLAGS_TST_RELEASE) -o $@

$(C_TST_OBJ_DBG): $(C_TST)
	@$(CC) $< -lat_debug $(CFLAGS_TST_DEBUG) -o $@

$(TARGET_RELEASE): $(C_OBJ_RLS)
	$(CC) -shared $^ -o $@

$(TARGET_DEBUG): $(C_OBJ_DBG)
	$(CC) -shared $^ -o $@
	@echo ''

%.o: %.c
	$(CC) $(CFLAGS) $(CFLAGS_RELEASE) -c $< -o $@

%_debug.o: %.c
	$(CC) $(CFLAGS) $(CFLAGS_DEBUG)  -c $< -o $@

install:
	@ln -sf $(subst /./,/,$(shell pwd)/$(TARGET_RELEASE)) $(LIB)/$(TARGET_RELEASE_NAME)
	@ln -sf $(subst /./,/,$(shell pwd)/$(TARGET_DEBUG)) $(LIB)/$(TARGET_DEBUG_NAME)
	@sudo ln -sf $(LIB)/$(TARGET_RELEASE_NAME) /usr/lib/libat.so
	@sudo ln -sf $(LIB)/$(TARGET_DEBUG_NAME) /usr/lib/libat_debug.so

clean:
	@rm -rf $(TARGET_RELEASE) $(TARGET_DEBUG) $(C_OBJ_RLS) $(C_OBJ_DBG) $(C_TST_OBJ_RLS) $(C_TST_OBJ_DBG)
