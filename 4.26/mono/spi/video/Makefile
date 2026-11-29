# Local build for the 4.26" mono video player.

CC     ?= cc
CFLAGS ?= -std=gnu11 -Wall -Wextra \
          -Wno-error=incompatible-pointer-types \
          -Werror=implicit-function-declaration
LDLIBS ?= -lgpiod

COMMON := video_app.h
RPI5   := pixpaper-426-m-test-rpi5-video
KAKIP  := pixpaper-426-m-test-kakip-video

.PHONY: all clean
all: $(RPI5)

# make pixpaper-426-m-test-kakip-video   (libgpiod 1.x or 2.x)
$(KAKIP): $(KAKIP).c $(COMMON) ../../../../common/gpiod_compat.h
	$(CC) $(CFLAGS) $(EXTRA_CFLAGS) -I. $< -o $@ $(LDLIBS)

$(RPI5): $(RPI5).c $(COMMON)
	@grep -qs gpiod_chip_request_lines /usr/include/gpiod.h || { \
	    echo "this player needs libgpiod v2 headers; /usr/include/gpiod.h is $(if $(wildcard /usr/include/gpiod.h),v1,missing) -- apt install libgpiod-dev" >&2; \
	    exit 1; }
	$(CC) $(CFLAGS) $(EXTRA_CFLAGS) -I. $< -o $@ $(LDLIBS)

clean:
	$(RM) $(RPI5) $(KAKIP)
