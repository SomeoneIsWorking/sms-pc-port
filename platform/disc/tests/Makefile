# Host test for platform/disc (reads the user's disc image read-only).
#   make run ISO=/path/game.iso FILES=/path/extracted/files [FULL=1]
#   make run ISO=/path/game.iso RVZ=/path/game.rvz
ARCH ?= -m32
CXX  ?= g++
CXXFLAGS ?= -O2 -g -std=gnu++11 -Wall -D_FILE_OFFSET_BITS=64
WORK ?= $(abspath ../../..)/build-disc-test
ZSTD := ../../../zstd/lib
ZSTD_SRC := $(wildcard $(ZSTD)/common/*.c $(ZSTD)/decompress/*.c)
ZSTD_OBJ := $(patsubst $(ZSTD)/%.c,$(WORK)/zstd/%.o,$(ZSTD_SRC))
$(WORK)/zstd/%.o: $(ZSTD)/%.c
	mkdir -p $(dir $@)
	$(CC) $(ARCH) -O2 -DZSTD_DISABLE_ASM=1 -DZSTD_MULTITHREAD=0 -DZSTD_LEGACY_SUPPORT=0 -c -o $@ $<
$(WORK)/disc_test: disc_test.cc ../gcdisc.cpp ../gcdisc.h ../rvz.cpp ../rvz.h $(ZSTD_OBJ)
	mkdir -p $(WORK)
	$(CXX) $(ARCH) $(CXXFLAGS) -I../../../src -I$(ZSTD) -o $@ disc_test.cc ../gcdisc.cpp ../rvz.cpp $(ZSTD_OBJ) -lpthread
run: $(WORK)/disc_test
	TMPDIR=$(WORK) $(WORK)/disc_test
clean:
	rm -rf $(WORK)
.PHONY: run clean
