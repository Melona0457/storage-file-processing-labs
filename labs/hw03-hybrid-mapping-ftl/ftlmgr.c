#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hybridmapping.h"

// fdevicedriver.c에 정의된 함수를 extern 선언합니다.
extern int fdd_read(int ppn, char *pagebuf);
extern int fdd_write(int ppn, char *pagebuf);
extern int fdd_erase(int pbn);
extern FILE *flashmemoryfp;  // main.c에서 정의된 flashmemoryfp

/***************** Data Structures *****************/

// Mapping table entry (lbn: logical block number)
typedef struct {
    int pbn;         // 물리 블록 번호; 아직 할당되지 않으면 -1
    int last_offset; // 블록 내에서 마지막에 기록된 페이지의 오프셋; 없으면 -1
} MappingEntry;

// 전역 mapping table: 데이터 블록 수 만큼 할당 (DATABLKS_PER_DEVICE)
MappingEntry *mapping_table = NULL;

// free block을 관리하기 위한 linked list node
typedef struct FreeBlockNode {
    int pbn;
    struct FreeBlockNode *next;
} FreeBlockNode;

FreeBlockNode *free_block_head = NULL;

/***************** Free Block List 관련 함수 *****************/

// free block linked list의 헤드에서 pbn을 할당(pop)한다.
int allocate_free_block() {
    if (free_block_head == NULL) {
        fprintf(stderr, "allocate_free_block: free block 부족\n");
        return -1;
    }
    int pbn = free_block_head->pbn;
    FreeBlockNode *temp = free_block_head;
    free_block_head = free_block_head->next;
    free(temp);
    return pbn;
}

// pbn을 가진 블록을 linked list의 맨 앞에 삽입(push)
void insert_free_block(int pbn) {
    FreeBlockNode *node = (FreeBlockNode *)malloc(sizeof(FreeBlockNode));
    if(node == NULL) {
        fprintf(stderr, "메모리 할당 실패 in insert_free_block\n");
        exit(1);
    }
    node->pbn = pbn;
    node->next = free_block_head;
    free_block_head = node;
}

/***************** FTL Interface 함수 *****************/

// (1) ftl_open()
// - mapping table을 동적할당하여 각 entry의 pbn과 last_offset을 -1로 초기화  
// - BLOCKS_PER_DEVICE 개수 만큼 free block linked list를 오름차순(0부터)으로 초기화
void ftl_open() {
    int i;
    // mapping table 생성
    mapping_table = (MappingEntry *)malloc(sizeof(MappingEntry) * DATABLKS_PER_DEVICE);
    if(mapping_table == NULL) {
        fprintf(stderr, "mapping table 메모리 할당 실패\n");
        exit(1);
    }
    for(i = 0; i < DATABLKS_PER_DEVICE; i++) {
        mapping_table[i].pbn = -1;
        mapping_table[i].last_offset = -1;
    }
    
    // free block linked list 초기화 (BLOCKS_PER_DEVICE개의 노드를 오름차순으로)
    free_block_head = NULL;
    FreeBlockNode *tail = NULL;
    for (i = 0; i < BLOCKS_PER_DEVICE; i++) {
        FreeBlockNode *node = (FreeBlockNode *)malloc(sizeof(FreeBlockNode));
        if(node == NULL) {
            fprintf(stderr, "free block 노드 메모리 할당 실패\n");
            exit(1);
        }
        node->pbn = i;
        node->next = NULL;
        if(free_block_head == NULL) {
            free_block_head = node;
            tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
    }
    return;
}

// (2) ftl_write(int lsn, char *sectorbuf)
// lsn은 logical sector 번호 (lpn)로, sectorbuf에는 512바이트의 데이터가 있음.
// 하이브리드 매핑 기법에 따라 해당 lsn이 포함되는 논리 블록(lbn)을 결정한 후,
// 해당 블록의 현재 free page(=last_offset+1)에 새 데이터를 기록한다.
// 만약 현재 블록이 가득 찼다면, 새로운 free 블록을 할당하여
// 기존 블록의 유효 데이터(최신 버전)와 새 데이터를 복사하는 블록 migration을 수행한다.
void ftl_write(int lsn, char *sectorbuf) {
    int lbn = lsn / PAGES_PER_BLOCK;  // 논리 블록 번호
    int relative = lsn % PAGES_PER_BLOCK;  // 블록 내 상대 번호 (migration 시 사용)
    if(lbn < 0 || lbn >= DATABLKS_PER_DEVICE) {
        fprintf(stderr, "ftl_write: 유효하지 않은 lsn %d\n", lsn);
        return;
    }
    
    // 아직 물리 블록이 할당되지 않은 경우 free block에서 새 블록 할당
    if(mapping_table[lbn].pbn == -1) {
        int new_pbn = allocate_free_block();
        if(new_pbn < 0) {
            fprintf(stderr, "ftl_write: free block 할당 실패\n");
            return;
        }
        mapping_table[lbn].pbn = new_pbn;
        mapping_table[lbn].last_offset = -1;  // 아직 기록된 페이지 없음
    }
    int pbn = mapping_table[lbn].pbn;
    int last_offset = mapping_table[lbn].last_offset;
    
    // 현재 블록에 빈 페이지가 존재하는 경우: last_offset < (PAGES_PER_BLOCK - 1)
    if(last_offset < PAGES_PER_BLOCK - 1) {
        int new_offset = last_offset + 1;
        char pagebuf[PAGE_SIZE];
        // 페이지 전체를 초기화 (0xFF)
        memset(pagebuf, 0xFF, PAGE_SIZE);
        // sector 영역에 512B 데이터 복사
        memcpy(pagebuf, sectorbuf, SECTOR_SIZE);
        // spare 영역의 맨 왼쪽 4바이트에 lsn을 binary 방식으로 기록
        memcpy(pagebuf + SECTOR_SIZE, &lsn, sizeof(int));
        // 물리 페이지 번호: 해당 블록의 시작 ppn + new_offset
        int ppn = pbn * PAGES_PER_BLOCK + new_offset;
        if(fdd_write(ppn, pagebuf) < 0) {
            fprintf(stderr, "ftl_write: fdd_write 오류, ppn %d\n", ppn);
            return;
        }
        mapping_table[lbn].last_offset = new_offset;
    }
    // 현재 블록이 가득 찬 경우 -> 블록 migration 필요
    else {
        // 새 free block을 할당받는다.
        int new_pbn = allocate_free_block();
        if(new_pbn < 0) {
            fprintf(stderr, "ftl_write: migration용 free block 할당 실패\n");
            return;
        }
        // migration: 기존 블록(pbn) 내 유효 페이지를 찾기 위해 각 상대 위치(0 ~ PAGES_PER_BLOCK-1)
        // 에 대해 최신의 페이지만 복사하도록 한다.
        // 임시 배열에 각 상대 번호별 유효 페이지를 보관한다.
        char valid_pages[PAGES_PER_BLOCK][PAGE_SIZE];
        int valid_flag[PAGES_PER_BLOCK];
        for (int i = 0; i < PAGES_PER_BLOCK; i++) {
            valid_flag[i] = 0;
        }
        // 기존 블록에서 작성된 페이지들을 확인 (전체 블록이 가득 찼으므로 0~PAGES_PER_BLOCK-1)
        for (int offset = 0; offset < PAGES_PER_BLOCK; offset++) {
            int ppn = pbn * PAGES_PER_BLOCK + offset;
            char temp_page[PAGE_SIZE];
            if(fdd_read(ppn, temp_page) < 0) {
                fprintf(stderr, "ftl_write: fdd_read 오류, ppn %d\n", ppn);
                continue;
            }
            int stored_lsn;
            memcpy(&stored_lsn, temp_page + SECTOR_SIZE, sizeof(int));
            // 초기화된 페이지는 spare 영역이 모두 0xFF(-1)로 채워짐으로 판단
            if(stored_lsn == -1) continue;
            // 이 페이지가 속해야 할 상대 번호 계산:
            int rel = stored_lsn - (lbn * PAGES_PER_BLOCK);
            if(rel < 0 || rel >= PAGES_PER_BLOCK) continue;  // 본 블록이 아니면 무시
            // later write가 있을수록 높은 offset에 위치하므로 무조건 덮어쓴다.
            memcpy(valid_pages[rel], temp_page, PAGE_SIZE);
            valid_flag[rel] = 1;
        }
        // 새 쓰기 내용을 반영: 현재 lsn에 대한 데이터로 교체
        char new_page[PAGE_SIZE];
        memset(new_page, 0xFF, PAGE_SIZE);
        memcpy(new_page, sectorbuf, SECTOR_SIZE);
        memcpy(new_page + SECTOR_SIZE, &lsn, sizeof(int));
        memcpy(valid_pages[relative], new_page, PAGE_SIZE);
        valid_flag[relative] = 1;
        
        // 새 블록(new_pbn)에 valid한 페이지들을 순차적으로 기록한다.
        int new_offset = 0;
        for (int r = 0; r < PAGES_PER_BLOCK; r++) {
            if(valid_flag[r]) {
                int new_ppn = new_pbn * PAGES_PER_BLOCK + new_offset;
                if(fdd_write(new_ppn, valid_pages[r]) < 0) {
                    fprintf(stderr, "ftl_write: migration 중 fdd_write 오류, ppn %d\n", new_ppn);
                    return;
                }
                new_offset++;
            }
        }
        // 새 블록의 마지막 쓰여진 오프셋은 (new_offset - 1)
        mapping_table[lbn].pbn = new_pbn;
        mapping_table[lbn].last_offset = (new_offset > 0) ? new_offset - 1 : -1;
        // 기존 블록(pbn)은 erase 후 free block linked list의 맨 앞에 삽입
        if(fdd_erase(pbn) < 0) {
            fprintf(stderr, "ftl_write: fdd_erase 오류, pbn %d\n", pbn);
        }
        insert_free_block(pbn);
    }
    return;
}

// (3) ftl_read(int lsn, char *sectorbuf)
// 주어진 lsn에 대해 mapping table에 기록된 물리 블록(pbn)에서 최신 페이지를 찾아,
// sector 영역(512B)을 sectorbuf로 복사한다.
// 검색은 해당 블록의 마지막에 쓰여진 페이지부터 역순으로 수행한다.
void ftl_read(int lsn, char *sectorbuf) {
    int lbn = lsn / PAGES_PER_BLOCK;
    if(lbn < 0 || lbn >= DATABLKS_PER_DEVICE) {
        fprintf(stderr, "ftl_read: 유효하지 않은 lsn %d\n", lsn);
        return;
    }
    if(mapping_table[lbn].pbn == -1) {
        fprintf(stderr, "ftl_read: lsn %d에 할당된 블록 없음\n", lsn);
        return;
    }
    int pbn = mapping_table[lbn].pbn;
    int last_offset = mapping_table[lbn].last_offset;
    int found = 0;
    char pagebuf[PAGE_SIZE];
    // 최신 페이지를 찾기 위해 역순 탐색
    for (int offset = last_offset; offset >= 0; offset--) {
        int ppn = pbn * PAGES_PER_BLOCK + offset;
        if(fdd_read(ppn, pagebuf) < 0)
            continue;
        int stored_lsn;
        memcpy(&stored_lsn, pagebuf + SECTOR_SIZE, sizeof(int));
        if(stored_lsn == lsn) {
            memcpy(sectorbuf, pagebuf, SECTOR_SIZE);
            found = 1;
            break;
        }
    }
    if(!found)
        fprintf(stderr, "ftl_read: lsn %d 데이터 없음\n", lsn);
    return;
}

// (4) ftl_print()
// mapping table의 내용을 "lbn pbn last_offset" 포맷으로 출력
void ftl_print() {
    int i;
    printf("lbn pbn last_offset\n");
    for(i = 0; i < DATABLKS_PER_DEVICE; i++) {
        printf("%d %d %d\n", i, mapping_table[i].pbn, mapping_table[i].last_offset);
    }
    return;
}


