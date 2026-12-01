# libvterm (third_party/libvterm-src, MIT, Paul Evans; the neovim/libvterm mirror) as a static lib for the 3DS.
include $(DEVKITARM)/base_rules
SRC := ../libvterm-src/src
OBJS := $(addprefix $(SRC)/, encoding.o keyboard.o mouse.o parser.o pen.o screen.o state.o unicode.o vterm.o)
CFLAGS := -O2 -std=c99 -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -D__3DS__ -I../libvterm-src/include -w
libvterm.a: $(OBJS)
	$(AR) rcs $@ $^
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
clean:
	rm -f $(OBJS) libvterm.a
