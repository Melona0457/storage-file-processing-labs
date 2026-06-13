#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "student.h"

#define MAX_RECORD_LEN 256

//함수 원형(prototype)
int readRecord(FILE *fp, STUDENT *s, int rrn);
void unpack(const char *recordbuf, STUDENT *s);
int writeRecord(FILE *fp, const STUDENT *s, int rrn);
void pack(char *recordbuf, const STUDENT *s);
int append(FILE *fp, char *sid, char *name, char *dept, char *addr, char *email);
void search(FILE *fp, enum FIELD f, char *keyval);
void print(const STUDENT *s[], int n);
enum FIELD getFieldID(char *fieldname);

/*--------------------------------------------------
  pack: STUDENT -> recordbuf (널종료 문자열, '#'로 구분)
--------------------------------------------------*/
void pack(char *recordbuf, const STUDENT *s) {
    sprintf(recordbuf, "%s#%s#%s#%s#%s#",
            s->sid, s->name, s->dept, s->addr, s->email);
}

/*--------------------------------------------------
  unpack: recordbuf -> STUDENT (strtok으로 분리)
--------------------------------------------------*/
void unpack(const char *recordbuf, STUDENT *s) {
    char buf[MAX_RECORD_LEN];
    strncpy(buf, recordbuf, MAX_RECORD_LEN-1);
    buf[MAX_RECORD_LEN-1] = '\0';

    char *tok = strtok(buf, "#");
    if (tok) { strncpy(s->sid, tok, sizeof(s->sid)-1); s->sid[8] = '\0'; }
    tok = strtok(NULL, "#");
    if (tok) { strncpy(s->name, tok, sizeof(s->name)-1); s->name[10] = '\0'; }
    tok = strtok(NULL, "#");
    if (tok) { strncpy(s->dept, tok, sizeof(s->dept)-1); s->dept[12] = '\0'; }
    tok = strtok(NULL, "#");
    if (tok) { strncpy(s->addr, tok, sizeof(s->addr)-1); s->addr[30] = '\0'; }
    tok = strtok(NULL, "#");
    if (tok) { strncpy(s->email, tok, sizeof(s->email)-1); s->email[20] = '\0'; }
}

/*--------------------------------------------------
  readRecord: rrn번째 레코드를 읽어 unpack
--------------------------------------------------*/
int readRecord(FILE *fp, STUDENT *s, int rrn) {
    if (fseek(fp, HEADER_SIZE, SEEK_SET) != 0) return 0;

    int current = 0, delim = 0, idx = 0;
    char buf[MAX_RECORD_LEN];
    int ch;

    while ((ch = fgetc(fp)) != EOF) {
        buf[idx++] = (char)ch;
        if (ch == '#') delim++;
        if (delim == 5) {
            buf[idx] = '\0';
            if (current == rrn) {
                unpack(buf, s);
                return 1;
            }
            current++;
            idx = 0;
            delim = 0;
        }
    }
    return 0;
}

/*--------------------------------------------------
  writeRecord: 새 레코드를 파일 끝에 추가
--------------------------------------------------*/
int writeRecord(FILE *fp, const STUDENT *s, int rrn) {
    char buf[MAX_RECORD_LEN];
    pack(buf, s);
    size_t len = strlen(buf);
    if (fseek(fp, 0, SEEK_END) != 0) return 0;
    if (fwrite(buf, 1, len, fp) != len) return 0;
    fflush(fp);
    return 1;
}

/*--------------------------------------------------
  append: 헤더에서 count 읽고 writeRecord -> 헤더 갱신
--------------------------------------------------*/
int append(FILE *fp, char *sid, char *name, char *dept, char *addr, char *email) {
    int count;
    if (fseek(fp, 0, SEEK_SET) != 0) return 0;
    if (fread(&count, sizeof(int), 1, fp) != 1) return 0;

    STUDENT s = {0};
    strncpy(s.sid, sid, 8);
    strncpy(s.name, name, 10);
    strncpy(s.dept, dept, 12);
    strncpy(s.addr, addr, 30);
    strncpy(s.email, email, 20);

    if (!writeRecord(fp, &s, count)) return 0;

    count++;
    if (fseek(fp, 0, SEEK_SET) != 0) return 0;
    if (fwrite(&count, sizeof(int), 1, fp) != 1) return 0;
    fflush(fp);

    return 1;
}

/*--------------------------------------------------
  search: readRecord로 순차검색, print 이용 출력
--------------------------------------------------*/
void search(FILE *fp, enum FIELD f, char *keyval) {
    int count;
    if (fseek(fp, 0, SEEK_SET) != 0) return;
    if (fread(&count, sizeof(int), 1, fp) != 1) return;

    STUDENT **results = malloc(count * sizeof(STUDENT *));
    int found = 0;

    for (int i = 0; i < count; i++) {
        STUDENT *s = malloc(sizeof(STUDENT));
        if (!readRecord(fp, s, i)) {
            free(s);
            continue;
        }
        int match = 0;
        if      (f == SID)  match = (strcmp(s->sid,  keyval) == 0);
        else if (f == NAME) match = (strcmp(s->name, keyval) == 0);
        else if (f == DEPT) match = (strcmp(s->dept, keyval) == 0);

        if (match) results[found++] = s;
        else        free(s);
    }

    print((const STUDENT **)results, found);
    for (int i = 0; i < found; i++) free(results[i]);
    free(results);
}

/*--------------------------------------------------
  print: 검색 결과 출력
--------------------------------------------------*/
void print(const STUDENT *s[], int n) {
    printf("#records = %d\n", n);
    for (int i = 0; i < n; i++) {
        printf("%s#%s#%s#%s#%s#\n",
               s[i]->sid, s[i]->name,
               s[i]->dept, s[i]->addr,
               s[i]->email);
    }
}

/*--------------------------------------------------
  getFieldID: 문자열 -> enum FIELD
--------------------------------------------------*/
enum FIELD getFieldID(char *fieldname) {
    if (strcmp(fieldname, "SID") == 0)   return SID;
    if (strcmp(fieldname, "NAME") == 0)  return NAME;
    if (strcmp(fieldname, "DEPT") == 0)  return DEPT;
    if (strcmp(fieldname, "ADDR") == 0)  return ADDR;
    if (strcmp(fieldname, "EMAIL") == 0) return EMAIL;
    fprintf(stderr, "Unknown field name: %s\n", fieldname);
    exit(1);
}

/*--------------------------------------------------
  main: -a/–s 옵션 처리
--------------------------------------------------*/
int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr,
            "Usage:\n"
            "  %s -a <file> \"sid\" \"name\" \"dept\" \"addr\" \"email\"\n"
            "  %s -s <file> \"FIELD=value\"\n",
            argv[0], argv[0]);
        return 1;
    }

    char *opt   = argv[1];
    char *fname = argv[2];
    FILE *fp = fopen(fname, "r+b");

    /* 파일 없으면 생성 + 헤더 초기화 */
    if (!fp) {
        fp = fopen(fname, "w+b");
        if (!fp) { perror("fopen"); return 1; }
        int zero = 0;
        fwrite(&zero, sizeof(int), 1, fp);
        fwrite(&zero, sizeof(int), 1, fp);
    }

    if (strcmp(opt, "-a") == 0) {
        if (argc != 8) { fprintf(stderr, "Invalid append args\n"); return 1; }
        if (!append(fp, argv[3], argv[4], argv[5], argv[6], argv[7])) {
            fprintf(stderr, "Append failed\n");
        }
    }
    else if (strcmp(opt, "-s") == 0) {
        if (argc != 4) { fprintf(stderr, "Invalid search args\n"); return 1; }
        char *cond = argv[3];
        char *eq   = strchr(cond, '=');
        if (!eq) { fprintf(stderr, "Bad condition format\n"); return 1; }
        *eq = '\0';
        enum FIELD f = getFieldID(cond);
        search(fp, f, eq + 1);
    }
    else {
        fprintf(stderr, "Unknown option: %s\n", opt);
    }

    fclose(fp);
    return 0;
}

