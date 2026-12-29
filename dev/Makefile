PS5_HOST ?= ps5
PS5_PORT ?= 9021

ifdef PS5_PAYLOAD_SDK
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
else
    $(error PS5_PAYLOAD_SDK is undefined)
endif

PAYLOAD_VERSION ?= v1.2.0
ELF := PlayTime-$(PAYLOAD_VERSION).elf

# 1: open the PS5 browser at http://127.0.0.1:<port> when the payload starts.
# 0: do not; use this when a host app opens the page itself (LAUNCH_BROWSER=0).
LAUNCH_BROWSER ?= 1

SOURCES := main.c games.c icons.c server.c sqlite/sqlite3.c
HEADERS := config.h games.h icons.h server.h sqlite/sqlite3.h \
           stb/stb_image.h stb/stb_image_write.h
ASSETS  := web/index.html web/favicon.png

CPPFLAGS := -DPAYLOAD_VERSION=\"$(PAYLOAD_VERSION)\" \
            -DPLAYTIME_LAUNCH_BROWSER=$(LAUNCH_BROWSER) \
            -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION \
            -DSQLITE_OMIT_SHARED_CACHE -DSQLITE_TEMP_STORE=2
CFLAGS := -Wall -Werror -Os
LDLIBS := -lkernel_sys -lSceUserService -lSceSystemService -lm

.PHONY: all clean test debug

all: $(ELF)

$(ELF): $(SOURCES) $(HEADERS) $(ASSETS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SOURCES) $(LDLIBS)

clean:
	rm -f PlayTime-*.elf

test: $(ELF)
	$(PS5_DEPLOY) -h $(PS5_HOST) -p $(PS5_PORT) $^

debug: $(ELF)
	gdb-multiarch \
	-ex "set architecture i386:x86-64" \
	-ex "target extended-remote $(PS5_HOST):2159" \
	-ex "file $(ELF)" \
	-ex "remote put $(ELF) /data/$(ELF)" \
	-ex "set remote exec-file /data/$(ELF)" \
	-ex "start"
