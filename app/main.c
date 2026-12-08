/*
 * Example program: every line you type is printed to the kernel log through
 * the arhbp driver, until end of input (Ctrl-D). A line "/info", "/warn",
 * "/err" or "/debug" changes the level of the lines after it. Watch the log
 * in another terminal with `sudo dmesg -w`.
 * Replace it with your own.
 */
#include <stdio.h>
#include <stdlib.h>

#include <readline/history.h>
#include <readline/readline.h>

#include "arhbp.h"

int main(void)
{
	int fd = arhbp_open();
	if (fd < 0) {
		perror("open " ARHBP_DEVICE " (is the driver loaded?)");
		return EXIT_FAILURE;
	}

	unsigned int level = ARHBP_LEVEL_INFO;
	char prompt[16];
	char *line;

	for (;;) {
		snprintf(prompt, sizeof prompt, "%s> ", arhbp_level_name(level));
		line = readline(prompt);
		if (line == nullptr) {
			break;
		}
		if (line[0] != '\0') {
			add_history(line);
		}

		if (line[0] == '/') {
			int new_level = arhbp_level_from_name(line + 1);
			if (new_level < 0) {
				fprintf(stderr, "unknown level: %s\n",
					line + 1);
			} else if (arhbp_set_level(fd, new_level) < 0) {
				perror("arhbp_set_level");
			} else {
				level = new_level;
			}
		} else {
			int ret = arhbp_print(fd, line);
			if (ret == -1) {
				perror("arhbp_print");
			}
		}
		free(line);
	}

	arhbp_close(fd);
	return EXIT_SUCCESS;
}
