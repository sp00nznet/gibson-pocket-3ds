APP_TITLE       := GIBSON POCKET
APP_DESCRIPTION := SSH terminal, green on black
APP_AUTHOR      := sp00nznet
TARGET          := gibson-pocket
LIBS            := -lssh2 -lvterm -lmbedtls -lmbedx509 -lmbedcrypto -lcitro2d -lcitro3d -lctru -lm
LIBDIRS          = $(PORTLIBS) $(CTRULIB) $(TOPDIR)/third_party/out
include $(dir $(lastword $(MAKEFILE_LIST)))common.mk
CFLAGS          += -std=gnu11

# The two vendored libs (submodules + small build dirs, the shelf-3ds/third_party/libnfs-3ds pattern),
# staged into third_party/out/{lib,include} so common.mk's LIBDIRS finds them.
.PHONY: deps
deps:
	@$(MAKE) --no-print-directory -C third_party/libssh2-3ds
	@$(MAKE) --no-print-directory -C third_party/libvterm-3ds
	@mkdir -p third_party/out/lib third_party/out/include
	@cp third_party/libssh2-3ds/libssh2.a third_party/libvterm-3ds/libvterm.a third_party/out/lib/
	@cp third_party/libssh2-src/include/*.h third_party/libvterm-src/include/*.h third_party/out/include/
