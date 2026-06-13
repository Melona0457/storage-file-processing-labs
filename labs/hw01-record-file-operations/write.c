#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
	long offset = atol(argv[1]);
	int fd = open(argv[3], O_RDWR);

	int len = strlen(argv[2]);

	lseek(fd, offset, SEEK_SET);

//	while (len-- != 0) {
//		write(fd, argv[2], 1);
//	}

	for (int i = 0; i < len; i++) {
		write(fd, argv[2]+i, 1);
	}

	close(fd);

	return 0;
}
