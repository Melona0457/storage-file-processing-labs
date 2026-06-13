#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {

	if (argc < 4) {
		fprintf(stderr, "Usage : %s <dest_file> <src_file1> <src_file2>\n", argv[0]);
		exit(1);
	}

	char c;
	int fd1 = open(argv[1], O_WRONLY|O_CREAT|O_TRUNC,0751);
	if (fd1 < 0) {
		fprintf(stderr, "Error : Failed to create file %s\n", argv[1]);
		exit(1);
	}

	int fd2 = open(argv[2], O_RDONLY);
	if (fd2 < 0) {
		fprintf(stderr, "Error : Failed to create file %s\n", argv[2]);
		exit(1);
	}

	int fd3 = open(argv[3], O_RDONLY);
	if (fd3 < 0) {
		fprintf(stderr, "Error : Failed to create file %s\n", argv[3]);
		exit(1);
	}

	while (read(fd2, &c, 1) != 0) {
		write(fd1, &c, 1);
	}

	while (read(fd3, &c, 1) != 0) {
		write(fd1, &c, 1);
	}

	close(fd1);
	close(fd2);
	close(fd3);

	return 0;

}
