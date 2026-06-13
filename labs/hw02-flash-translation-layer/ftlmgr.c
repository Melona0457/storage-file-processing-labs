#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "flash.h"

// Flash device driver 함수 정의
int fdd_read(int ppn, char *pagebuf);
int fdd_write(int ppn, char *pagebuf);
int fdd_erase(int pbn);

// Flash memory 파일 포인터 (device driver에서 공유됨)
FILE *flashmemoryfp;

int main(int argc, char *argv[])
{
    if(argc < 2) {
        fprintf(stderr, "input error\n");
        return 1;
    }

    char cmd = argv[1][0];

    // (1) Flash 파일 생성 ('c' 명령어)
    if (cmd == 'c') {
        if (argc != 4) {
            fprintf(stderr, "make input error\n");
            return 1;
        }

        int blocks = atoi(argv[3]);  // 블록 수
        flashmemoryfp = fopen(argv[2], "wb+");  // Flash 파일 생성
        if (flashmemoryfp == NULL) {
            fprintf(stderr, "create file error\n");
            return 1;
        }

        int total_size = blocks * BLOCK_SIZE;  // 전체 파일 크기 계산
        char *init_buf = malloc(total_size);   // 초기화 버퍼 동적 할당
        if (init_buf == NULL) {
            fprintf(stderr, "memory allocation error\n");
            fclose(flashmemoryfp);
            return 1;
        }

        memset(init_buf, 0xFF, total_size);     // Flash 초기값은 모두 0xFF
        fwrite(init_buf, total_size, 1, flashmemoryfp);  // 파일에 기록
        fflush(flashmemoryfp);
        free(init_buf);
        fclose(flashmemoryfp);
        return 0;
    }

    // (2) 페이지 쓰기 ('w' 명령어)
    else if (cmd == 'w') {
        if (argc != 6) {
            fprintf(stderr, "write error\n");
            return 1;
        }

        flashmemoryfp = fopen(argv[2], "rb+");
        if (flashmemoryfp == NULL) {
            fprintf(stderr, "open file error\n");
            return 1;
        }

        int ppn = atoi(argv[3]);
        char *sectordata = argv[4];
        int sparedata = atoi(argv[5]);

        char pagebuf[PAGE_SIZE];
        memset(pagebuf, 0xFF, PAGE_SIZE);

        int s_len = strlen(sectordata);
        if (s_len > SECTOR_SIZE)
            s_len = SECTOR_SIZE;

        // sector 영역에 문자열 복사
        memcpy(pagebuf, sectordata, s_len);
        // spare 영역에 정수값 저장
        memcpy(pagebuf + SECTOR_SIZE, &sparedata, sizeof(int));

        if(fdd_write(ppn, pagebuf) != 1)
            fprintf(stderr, "ppn = %d, page write error\n", ppn);

        fclose(flashmemoryfp);
        return 0;
    }

    // (3) 페이지 읽기 ('r' 명령어)
    else if (cmd == 'r') {
        if (argc != 4) {
            fprintf(stderr, "read input error\n");
            return 1;
        }

        flashmemoryfp = fopen(argv[2], "rb");
        if (flashmemoryfp == NULL) {
            fprintf(stderr, "file open error\n");
            return 1;
        }

        int ppn = atoi(argv[3]);
        char pagebuf[PAGE_SIZE];

        if (fdd_read(ppn, pagebuf) != 1) {
            fprintf(stderr, "ppn = %d, page read error\n", ppn);
            fclose(flashmemoryfp);
            return 1;
        }

        // sector 영역 출력
        for (int i = 0; i < SECTOR_SIZE; i++) {
            if ((unsigned char)pagebuf[i] == 0xFF)
                break;
            printf("%c", pagebuf[i]);
        }

        int spare = 0;
        memcpy(&spare, pagebuf + SECTOR_SIZE, sizeof(int));

        // spare 영역이 유효한 경우 출력
        if (*(int *)(pagebuf + SECTOR_SIZE) != -1)
            printf(" %d\n", spare);

        fclose(flashmemoryfp);
        return 0;
    }

    // (4) 블록 소거 ('e' 명령어)
    else if (cmd == 'e') {
        if (argc != 4) {
            fprintf(stderr, "erase input error\n");
            return 1;
        }

        flashmemoryfp = fopen(argv[2], "rb+");
        if (flashmemoryfp == NULL) {
            fprintf(stderr, "open file error\n");
            return 1;
        }

        int pbn = atoi(argv[3]);
        if (fdd_erase(pbn) != 1)
            fprintf(stderr, "pbn = %d, block erase error\n", pbn);

        fclose(flashmemoryfp);
        return 0;
    }

    // (5) In-place update ('u' 명령어)
    else if (cmd == 'u') {
        if (argc != 6) {
            fprintf(stderr, "inplace input error\n");
            return 1;
        }

        flashmemoryfp = fopen(argv[2], "rb+");
        if (flashmemoryfp == NULL) {
            fprintf(stderr, "open file error\n");
            return 1;
        }

        int ppn = atoi(argv[3]);
        char *sectordata = argv[4];
        int sparedata = atoi(argv[5]);

        // 현재 페이지가 속한 블록 위치 계산
        int block_num = ppn / PAGE_NUM;
        int page_idx = ppn % PAGE_NUM;
        int start_ppn = block_num * PAGE_NUM;

        // 마지막 블록(빈 블록)은 업데이트에 사용 금지
        fseek(flashmemoryfp, 0, SEEK_END);
        int file_size = ftell(flashmemoryfp);
        int total_blocks = file_size / BLOCK_SIZE;
        int empty_block = total_blocks - 1;

        if (block_num == empty_block) {
            fprintf(stderr, "Cannot update last block\n");
            fclose(flashmemoryfp);
            return 1;
        }

        int read_count = 0, write_count = 0, erase_count = 0;

        // 원래 블록 내 모든 페이지 읽기
        char block_pages[PAGE_NUM][PAGE_SIZE];
        for (int i = 0; i < PAGE_NUM; i++) {
            if (fdd_read(start_ppn + i, block_pages[i]) == 1)
                read_count++;
            else
                fprintf(stderr, "Error reading page %d in block %d\n", i, block_num);
        }

        // 새로운 데이터로 페이지 구성
        char new_page[PAGE_SIZE];
        memset(new_page, 0xFF, PAGE_SIZE);
        int s_len = strlen(sectordata);
        if (s_len > SECTOR_SIZE)
            s_len = SECTOR_SIZE;
        memcpy(new_page, sectordata, s_len);
        memcpy(new_page + SECTOR_SIZE, &sparedata, sizeof(int));
        memcpy(block_pages[page_idx], new_page, PAGE_SIZE);

        // 유효한 페이지만 선택 (0xFF가 아닌 데이터 존재 시)
        int valid_indices[PAGE_NUM];
        int valid_count = 0;
        for (int i = 0; i < PAGE_NUM; i++) {
            if (i == page_idx) continue;
            if ((unsigned char)block_pages[i][0] != 0xFF)
                valid_indices[valid_count++] = i;
        }

        // 유효 페이지가 없다면 바로 erase + write
        if (valid_count == 0) {
            if (fdd_erase(block_num) == 1)
                erase_count++;
            if (fdd_write(ppn, new_page) == 1)
                write_count++;

            printf("#reads=%d #writes=%d #erases=%d\n", read_count-1, write_count, erase_count);
            fclose(flashmemoryfp);
            return 0;
        }

        // temp 블록 = 마지막 블록
        int temp_start_ppn = empty_block * PAGE_NUM;

        // 유효한 페이지를 temp 블록에 복사
        for (int i = 0; i < valid_count; i++) {
            int idx = valid_indices[i];
            int dst_ppn = temp_start_ppn + idx;
            if (fdd_write(dst_ppn, block_pages[idx]) == 1)
                write_count++;
        }

        // 원래 블록 소거
        if (fdd_erase(block_num) == 1)
            erase_count++;

        // temp 블록의 유효 페이지를 원래 위치에 복원
        for (int i = 0; i < valid_count; i++) {
            int idx = valid_indices[i];
            int src_ppn = temp_start_ppn + idx;
            int dst_ppn = start_ppn + idx;
            if (fdd_read(src_ppn, new_page) == 1) {
                read_count++;
                if (fdd_write(dst_ppn, new_page) == 1)
                    write_count++;
            }
        }

        // 업데이트 대상 페이지 쓰기
        if (fdd_write(ppn, new_page) == 1)
            write_count++;

        // temp 블록 정리
        if (valid_count > 0) {
            if (fdd_erase(empty_block) == 1)
                erase_count++;
        }

        printf("#reads=%d #writes=%d #erases=%d\n", read_count-1, write_count, erase_count);
        fclose(flashmemoryfp);
        return 0;
    }

    // 알 수 없는 명령어 처리
    else {
        fprintf(stderr, "unknown command\n");
        return 1;
    }
}

