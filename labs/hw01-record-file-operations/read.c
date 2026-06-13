#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
	if (argc < 4) {
		fprintf(stderr, "Usage : %s <offset> <bytenum> <filename>\n", argv[0]);
		exit(1);
	}

	char c;
	long offset = atol(argv[1]);
	int bytenum = atoi(argv[2]);

	int fd = open(argv[3], O_RDWR);
	if (fd < 0) {
		fprintf(stderr, "Error : failed to open %s\n", argv[3]);
		exit(1);
	}

	lseek(fd,offset, SEEK_SET);

	while (bytenum-- != 0) {
		int size = read(fd, &c, 1);
		if (size == 1) {
			printf("%c", c);
		}
		else {
			break;
		}
	}
	printf("\n");
	close(fd);

	return 0;
}
	
