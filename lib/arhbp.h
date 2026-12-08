/*
 * libarhbp: the arhbp driver (/dev/arhbp) from user space.
 *
 * Programs call these functions instead of using the driver's ioctls
 * themselves. Every function returns 0 (or a file descriptor) on success, and
 * -1 with errno set on failure, like a system call.
 */
#ifndef ARHBP_H
#define ARHBP_H

#include "arhbp_ioctl.h"

/* Opens /dev/arhbp for writing. Returns the file descriptor. */
int arhbp_open(void);

/* Closes a descriptor from arhbp_open(). */
void arhbp_close(int fd);

/* Messages written after this are printed at level (ARHBP_LEVEL_*). */
int arhbp_set_level(int fd, unsigned int level);

/*
 * Prints msg to the kernel log. A message longer than ARHBP_MAX_WRITE bytes
 * comes out as several messages.
 */
int arhbp_print(int fd, const char *msg);

/* "info", "warn", "err", "debug" <-> ARHBP_LEVEL_*. -1 / nullptr if unknown. */
int arhbp_level_from_name(const char *name);
const char *arhbp_level_name(unsigned int level);

#endif /* ARHBP_H */
