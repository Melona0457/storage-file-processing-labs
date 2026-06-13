#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
	long offset = atol(argv[1]);
	int fd = open(argv[3], O_RDWR);

	int size = lseek(fd, 0, SEEK_END);

	int len = strlen(argv[2]);

	lseek(fd, offset, SEEK_SET);

	if (offset == size) {
		for (int i = 0; i < len; i++) {
			write(fd, argv[2]+i, 1);
		}
	}
	else {
		lseek(fd, offset+1, SEEK_SET);
		
		long tail = size - (offset + 1);
		char *save = malloc(tail);

		read(fd, save, tail);

		lseek(fd, offset+1, SEEK_SET);
		write(fd, argv[2], len);

		write(fd, save, tail);

		free(save);
	}

	close(fd);
	return 0;
}

