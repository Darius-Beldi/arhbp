#include "arhbp.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static const char *const level_names[] = {
	[ARHBP_LEVEL_INFO] = "info",
	[ARHBP_LEVEL_WARN] = "warn",
	[ARHBP_LEVEL_ERR] = "err",
	[ARHBP_LEVEL_DEBUG] = "debug",
};

int arhbp_open(void)
{
	return open(ARHBP_DEVICE, O_WRONLY | O_CLOEXEC);
	
}

void arhbp_close(int fd)
{
	close(fd);
}

int arhbp_set_level(int fd, unsigned int level)
{
	__u32 arg = level;

	return ioctl(fd, ARHBP_IOC_SET_LEVEL, &arg);
}

int arhbp_print(int fd, const char *msg)
{
	size_t len = strlen(msg);

	/* The driver takes at most ARHBP_MAX_WRITE bytes per write(). */
	do {
		ssize_t n = write(fd, msg, len);
		if (n < 0) {
			if (errno == EINTR) {
				continue;
			}
			return -1;
		}
		msg += n;
		len -= n;
	} while (len > 0);

	return 0;
}

int arhbp_level_from_name(const char *name)
{
	for (size_t i = 0; i < sizeof(level_names) / sizeof(level_names[0]);
	     i++) {
		if (!strcmp(name, level_names[i])) {
			return i;
		}
	}
	return -1;
}

const char *arhbp_level_name(unsigned int level)
{
	if (level >= sizeof(level_names) / sizeof(level_names[0])) {
		return nullptr;
	}
	return level_names[level];
}
