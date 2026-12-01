/* newlib on devkitARM has no sys/uio.h; libssh2 only needs the struct (it never calls writev/readv). */
#pragma once
#include <stddef.h>
struct iovec { void *iov_base; size_t iov_len; };
