# libssh2 (third_party/libssh2-src, tag libssh2-1.11.1, BSD-3-Clause) as a static lib for the 3DS, on
# devkitPro's 3ds-mbedtls 2.28 (Apache-2.0). Runs inside the devkitarm image; the top Makefile calls it.
# The same shape as shelf-3ds/third_party/libnfs-3ds.
include $(DEVKITARM)/base_rules
SRC := ../libssh2-src/src
OBJS := $(addprefix $(SRC)/, agent.o bcrypt_pbkdf.o blowfish.o chacha.o channel.o cipher-chachapoly.o comp.o \
	crypt.o crypto.o global.o hostkey.o keepalive.o kex.o knownhost.o mac.o misc.o packet.o pem.o poly1305.o \
	publickey.o scp.o session.o sftp.o transport.o userauth.o userauth_kbd_packet.o version.o)
CFLAGS := -O2 -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -D__3DS__ -DHAVE_CONFIG_H -DLIBSSH2_LIBRARY \
	-I. -I$(DEVKITPRO)/libctru/include -I$(DEVKITPRO)/portlibs/3ds/include -I../libssh2-src/include -w
libssh2.a: $(OBJS)
	$(AR) rcs $@ $^
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
clean:
	rm -f $(OBJS) libssh2.a
