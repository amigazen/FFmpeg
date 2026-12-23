# FFreeplay: make BUILD=directory of an FFmpeg build (amigaos3/configure.sh)
BUILD ?= ../build
CC     = ../amigaos3/ac-cc
OUT    = $(BUILD)/player
OBJ    = $(addprefix $(OUT)/,main.o media.o convert.o rows.o c2p.o card.o audio.o time.o \
               display.o gui.o rexx.o text.o)
LIBS   = avformat avcodec swresample swscale avutil

$(BUILD)/FFreeplay: $(OBJ) $(foreach l,$(LIBS),$(BUILD)/lib$(l)/$(l).lib)
	$(CC) -o $@ $(OBJ) $(foreach l,$(LIBS),$(BUILD)/lib$(l)/$(l).lib) $(BUILD)/amigaos3/libos3.a

$(OUT)/%.o: %.s
	@mkdir -p $(OUT)
	$(CC) -c -o $@ $<

$(OUT)/%.o: %.c player.h cgx.h ahi.h
	@mkdir -p $(OUT)
	$(CC) -c -I$(BUILD) -I.. -o $@ $<

clean:
	rm -rf $(OUT) $(BUILD)/FFreeplay
.PHONY: clean

# tests/run.py needs these beside the player
testtools: $(OUT)/grab $(OUT)/rtgscreen $(OUT)/key
$(OUT)/grab $(OUT)/rtgscreen $(OUT)/key: $(OUT)/%: tests/%.c cgx.h
	@mkdir -p $(OUT)
	$(CC) -I. -o $@ $<
.PHONY: testtools
