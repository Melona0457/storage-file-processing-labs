#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
	long offset = atol(argv[1]);
	int bytenum = atoi(argv[2]);
	int fd = open(argv[3], O_RDWR);

	int size = lseek(fd, 0, SEEK_END);

	if (bytenum == 0) {
		close(fd);
		return 0;
	}

	if (offset >= size) {
		close(fd);
		return 0;
	}

	if (offset + bytenum > size) {
		bytenum = size - offset;
	}


		lseek(fd, offset + bytenum, SEEK_SET);
		long tail = size - (offset + bytenum);
		char *save = malloc(tail);

		read(fd, save, tail);

		lseek(fd, offset, SEEK_SET);
		write(fd, save, tail);

		free(save);
	
		ftruncate(fd, size-bytenum);	
		
		close(fd);
		return 0;
}
