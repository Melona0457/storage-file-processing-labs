#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
	char buffer[10];
	ssize_t bRead;

	int fd1 = open(argv[1], O_RDONLY);
	if (fd1 < 0) {
		fprintf(stderr, "argv[1] file error\n");
		exit(1);
	}
	int fd2 = open(argv[2], O_WRONLY|O_CREAT|O_TRUNC,0751);
	if (fd2 < 0) {
		fprintf(stderr, "argv[2] file error\n");
		exit(1);
	}

	while ((bRead = read(fd1, buffer, 10)) > 0) {
		ssize_t bWRite = write(fd2, buffer, bRead);
	}
	close(fd1);
	close(fd2);

	return 0;
}
