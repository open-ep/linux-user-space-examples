CC     ?= cc
CFLAGS ?= -std=gnu11 -O2 -Wall -Wextra
LDLIBS ?= -lgpiod

BOARDS := pixpaper-213-dual-test-kakip-story
COMMON := ../../../../common
HDRS   := $(wildcard *.h $(addprefix $(COMMON)/,*.h 2.13/*.h boards/*.h))
ART    := $(wildcard art/*)

.PHONY: all preview clean
all: $(BOARDS)

$(BOARDS): %: %.c $(HDRS)
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

build/story.epds: story2epd.py $(ART)
	python3 story2epd.py art/story.json -o $@

preview: story2epd.py $(ART)
	python3 story2epd.py art/story.json -o build/story.epds \
		--preview build/story.gif

clean:
	$(RM) $(BOARDS) build/story.epds build/story.gif
