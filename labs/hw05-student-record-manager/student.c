#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "student.h"

#define MAX_PACKED_BUFFER_SIZE 256 // Max possible size after pack before fitting into RECORD_SIZE
#define DELETED_MARKER '*'
#define DELETED_LIST_NULL -1

// Function Prototypes (as per skeleton, with new ones)
int readRecord(FILE *fp, STUDENT *s, int rrn);
void unpack(const char *recordbuf, STUDENT *s);
int writeRecord(FILE *fp, const STUDENT *s, int rrn);
void pack(char *recordbuf, const STUDENT *s);
// Note: 과제4의 append는 과제5의 insert로 대체/통합됨.
// int append(FILE *fp, char *sid, char *name, char *dept, char *addr, char *email); // No longer primary interface
void search(FILE *fp, enum FIELD f, char *keyval);
void print(const STUDENT *s[], int n);
enum FIELD getFieldID(char *fieldname);
int delete(FILE *fp, enum FIELD f, char *keyval);
int insert(FILE *fp, char *sid, char *name, char *dept, char *addr, char *email);

/*--------------------------------------------------
  pack: STUDENT -> recordbuf (널종료 문자열, '#'로 구분)
  (Provided in 과제4, seems okay for its purpose)
--------------------------------------------------*/
void pack(char *recordbuf, const STUDENT *s) {
    sprintf(recordbuf, "%s#%s#%s#%s#%s#",
            s->sid, s->name, s->dept, s->addr, s->email);
}

/*--------------------------------------------------
  unpack: recordbuf -> STUDENT (strtok으로 분리)
  (Provided in 과제4, needs to correctly handle fields possibly prefixed by '*' if sid is the first)
  It will correctly place '*' in s->sid[0] if the record was marked.
--------------------------------------------------*/
void unpack(const char *recordbuf, STUDENT *s) {
    char buf[RECORD_SIZE + 1]; // Use RECORD_SIZE for buffer, ensure space for null terminator
    strncpy(buf, recordbuf, RECORD_SIZE);
    buf[RECORD_SIZE] = '\0'; // Ensure null termination for strtok

    char *tok;

    // SID
    tok = strtok(buf, "#");
    if (tok) { strncpy(s->sid, tok, sizeof(s->sid)-1); s->sid[sizeof(s->sid)-1] = '\0'; }
    else { s->sid[0] = '\0'; }

    // NAME
    tok = strtok(NULL, "#");
    if (tok) { strncpy(s->name, tok, sizeof(s->name)-1); s->name[sizeof(s->name)-1] = '\0'; }
    else { s->name[0] = '\0'; }

    // DEPT
    tok = strtok(NULL, "#");
    if (tok) { strncpy(s->dept, tok, sizeof(s->dept)-1); s->dept[sizeof(s->dept)-1] = '\0'; }
    else { s->dept[0] = '\0'; }

    // ADDR
    tok = strtok(NULL, "#");
    if (tok) { strncpy(s->addr, tok, sizeof(s->addr)-1); s->addr[sizeof(s->addr)-1] = '\0'; }
    else { s->addr[0] = '\0'; }

    // EMAIL
    tok = strtok(NULL, "#");
    if (tok) { strncpy(s->email, tok, sizeof(s->email)-1); s->email[sizeof(s->email)-1] = '\0'; }
    else { s->email[0] = '\0'; }
}

/*--------------------------------------------------
  readRecord: rrn번째 레코드를 읽어 unpack
  For 과제5: Reads the record at the specific RRN.
  Returns 1 if read is successful (the block of data is read), 0 on fseek/fread error.
  The caller is responsible for checking if s->sid[0] is DELETED_MARKER.
--------------------------------------------------*/
int readRecord(FILE *fp, STUDENT *s, int rrn) {
    char recordbuf[RECORD_SIZE];
    long offset = (long)HEADER_SIZE + ((long)rrn * RECORD_SIZE);

    if (fseek(fp, offset, SEEK_SET) != 0) {
        // perror("readRecord fseek");
        return 0;
    }
    if (fread(recordbuf, RECORD_SIZE, 1, fp) != 1) {
        // perror("readRecord fread");
        // Check for EOF specifically if needed, though fixed size read might not show it clearly
        // if (feof(fp)) printf("Reached EOF while trying to read RRN %d\n", rrn);
        return 0;
    }

    unpack(recordbuf, s);
    return 1;
}

/*--------------------------------------------------
  writeRecord: 새 레코드를 rrn번째 위치에 저장
  For 과제5: Writes the student data to the specific RRN.
  Ensures that exactly RECORD_SIZE bytes are written.
--------------------------------------------------*/
int writeRecord(FILE *fp, const STUDENT *s, int rrn) {
    char recordbuf_fixed[RECORD_SIZE];
    char packed_temp[MAX_PACKED_BUFFER_SIZE]; // Temporary buffer for pack output

    pack(packed_temp, s); // Pack into a temporary buffer

    memset(recordbuf_fixed, 0, RECORD_SIZE); // Initialize/pad the fixed-size buffer with nulls
    strncpy(recordbuf_fixed, packed_temp, RECORD_SIZE);
    // If packed_temp was longer than RECORD_SIZE (should not happen with current field limits),
    // it's truncated. If shorter, it's null-padded.
    // Ensure the last byte is not overwritten by strncpy if packed_temp is exactly RECORD_SIZE and not null-terminated.
    // However, pack adds '#' at the end, so strlen will be less than RECORD_SIZE if fields aren't maxed.
    // The memset ensures padding.

    long offset = (long)HEADER_SIZE + ((long)rrn * RECORD_SIZE);
    if (fseek(fp, offset, SEEK_SET) != 0) {
        // perror("writeRecord fseek");
        return 0;
    }
    if (fwrite(recordbuf_fixed, RECORD_SIZE, 1, fp) != 1) {
        // perror("writeRecord fwrite");
        return 0;
    }
    return 1;
}


/*--------------------------------------------------
  delete: 특정 조건 레코드 삭제 및 삭제 리스트 관리
--------------------------------------------------*/
int delete(FILE *fp, enum FIELD f, char *keyval) {
    int total_records;
    int deleted_list_head;
    int records_deleted_in_this_call = 0;

    // Read header
    if (fseek(fp, 0, SEEK_SET) != 0) { /*perror("delete fseek header read"); */ return 0; }
    if (fread(&total_records, sizeof(int), 1, fp) != 1) { /*perror("delete fread total_records"); */ return 0; }
    if (fread(&deleted_list_head, sizeof(int), 1, fp) != 1) { /*perror("delete fread deleted_list_head"); */ return 0; }

    // Determine the number of physical records to check
    long current_pos = ftell(fp); // Should be HEADER_SIZE
    if (fseek(fp, 0, SEEK_END) != 0) { /*perror("delete fseek end"); */ return 0; }
    long file_size = ftell(fp);
    if (fseek(fp, current_pos, SEEK_SET) != 0) { /*perror("delete fseek current_pos reset"); */ return 0; }

    if (file_size < HEADER_SIZE) return 0; // Empty or malformed file

    int num_physical_records = (file_size - HEADER_SIZE) / RECORD_SIZE;
    STUDENT s;

    for (int rrn = 0; rrn < num_physical_records; rrn++) {
        if (!readRecord(fp, &s, rrn)) {
            // fprintf(stderr, "Error reading record at rrn %d during delete.\n", rrn);
            continue; // Skip if record can't be read
        }

        if (s.sid[0] == DELETED_MARKER) {
            continue; // Already deleted
        }

        int match = 0;
        switch (f) {
            case SID:  if (strcmp(s.sid, keyval) == 0) match = 1; break;
            case NAME: if (strcmp(s.name, keyval) == 0) match = 1; break;
            case DEPT: if (strcmp(s.dept, keyval) == 0) match = 1; break;
            default:   /* fprintf(stderr, "Unsupported field for deletion.\n"); */ return 0; // Should not happen if getFieldID is used
        }

        if (match) {
            long record_offset = (long)HEADER_SIZE + ((long)rrn * RECORD_SIZE);

            // 1. Mark with '*'
            if (fseek(fp, record_offset, SEEK_SET) != 0) { /*perror("delete fseek mark"); */ continue; }
            char marker = DELETED_MARKER;
            if (fwrite(&marker, sizeof(char), 1, fp) != 1) { /*perror("delete fwrite mark"); */ continue; }

            // 2. Write old deleted_list_head into the deleted record's "next pointer" slot (bytes 1-4 of the record)
            //    The RRN is an int (4 bytes). The marker takes the 0th byte.
            //    So, the pointer is at offset + 1.
            if (fseek(fp, record_offset + 1, SEEK_SET) != 0) { /*perror("delete fseek next_ptr"); */ continue; }
            if (fwrite(&deleted_list_head, sizeof(int), 1, fp) != 1) { /*perror("delete fwrite next_ptr"); */ continue; }

            // 3. Update deleted_list_head in memory to current rrn
            deleted_list_head = rrn;

            // 4. Decrement total_records
            total_records--;
            records_deleted_in_this_call++;
        }
    }

    // Write updated header back to file
    if (fseek(fp, 0, SEEK_SET) != 0) { /*perror("delete fseek header write"); */ return 0; }
    if (fwrite(&total_records, sizeof(int), 1, fp) != 1) { /*perror("delete fwrite total_records update"); */ return 0; }
    if (fwrite(&deleted_list_head, sizeof(int), 1, fp) != 1) { /*perror("delete fwrite deleted_list_head update"); */ return 0; }

    fflush(fp);
    return records_deleted_in_this_call > 0 ? 1 : 0; // As per "성공적으로 수행하면 '1'" - assuming means at least one deletion
}

/*--------------------------------------------------
  insert: 새 레코드 삽입 (삭제 공간 재활용 또는 append)
--------------------------------------------------*/
int insert(FILE *fp, char *sid, char *name, char *dept, char *addr, char *email) {
    int total_records;
    int deleted_list_head;

    // Read header
    if (fseek(fp, 0, SEEK_SET) != 0) { /*perror("insert fseek header read"); */ return 0; }
    if (fread(&total_records, sizeof(int), 1, fp) != 1) { /*perror("insert fread total_records"); */ return 0; }
    if (fread(&deleted_list_head, sizeof(int), 1, fp) != 1) { /*perror("insert fread deleted_list_head"); */ return 0; }

    STUDENT new_s;
    strncpy(new_s.sid, sid, sizeof(new_s.sid)-1); new_s.sid[sizeof(new_s.sid)-1] = '\0';
    strncpy(new_s.name, name, sizeof(new_s.name)-1); new_s.name[sizeof(new_s.name)-1] = '\0';
    strncpy(new_s.dept, dept, sizeof(new_s.dept)-1); new_s.dept[sizeof(new_s.dept)-1] = '\0';
    strncpy(new_s.addr, addr, sizeof(new_s.addr)-1); new_s.addr[sizeof(new_s.addr)-1] = '\0';
    strncpy(new_s.email, email, sizeof(new_s.email)-1); new_s.email[sizeof(new_s.email)-1] = '\0';

    int target_rrn;

    if (deleted_list_head != DELETED_LIST_NULL) { // Reuse deleted record slot
        target_rrn = deleted_list_head;
        long record_offset = (long)HEADER_SIZE + ((long)target_rrn * RECORD_SIZE);

        // Read the RRN of the next deleted record from the current head's link
        // The link is stored at offset + 1 (after the '*') for 4 bytes.
        if (fseek(fp, record_offset + 1, SEEK_SET) != 0) { /*perror("insert fseek next_ptr_read"); */ return 0; }
        int next_deleted_rrn;
        if (fread(&next_deleted_rrn, sizeof(int), 1, fp) != 1) { /*perror("insert fread next_ptr_read"); */ return 0; }
        
        deleted_list_head = next_deleted_rrn; // Update head for header

        if (!writeRecord(fp, &new_s, target_rrn)) {
            // fprintf(stderr, "Failed to write record during insert (reuse) at rrn %d\n", target_rrn);
            return 0;
        }
    } else { // Append new record
        if (fseek(fp, 0, SEEK_END) != 0) { /*perror("insert fseek end for append"); */ return 0; }
        long file_size = ftell(fp);
        target_rrn = (file_size - HEADER_SIZE) / RECORD_SIZE; // RRN for the new record

        if (!writeRecord(fp, &new_s, target_rrn)) {
            // fprintf(stderr, "Failed to write record during insert (append) at rrn %d\n", target_rrn);
            return 0;
        }
    }

    total_records++;

    // Write updated header
    if (fseek(fp, 0, SEEK_SET) != 0) { /*perror("insert fseek header write"); */ return 0; }
    if (fwrite(&total_records, sizeof(int), 1, fp) != 1) { /*perror("insert fwrite total_records update"); */ return 0; }
    if (fwrite(&deleted_list_head, sizeof(int), 1, fp) != 1) { /*perror("insert fwrite deleted_list_head update"); */ return 0; }

    fflush(fp);
    return 1;
}


/*--------------------------------------------------
  search: readRecord로 순차검색, print 이용 출력
  For 과제5: Skips records marked as deleted.
--------------------------------------------------*/
void search(FILE *fp, enum FIELD f, char *keyval) {
    int header_total_records; // Active records count from header
    if (fseek(fp, 0, SEEK_SET) != 0) { /*perror("search fseek header"); */ return; }
    if (fread(&header_total_records, sizeof(int), 1, fp) != 1) { /*perror("search fread header"); */ return; }
    // We don't need deleted_list_head for search itself.

    // Determine the number of physical records to check based on file size
    long current_pos = ftell(fp); // Should be after reading first int from header
    if (fseek(fp, 0, SEEK_END) != 0) { /*perror("search fseek end"); */ return; }
    long file_size = ftell(fp);
    if (fseek(fp, current_pos, SEEK_SET) != 0) { /*perror("search fseek current_pos reset"); */ return; }
    
    if (file_size < HEADER_SIZE) { // Empty file
        print(NULL, 0);
        return;
    }
    int num_physical_records = (file_size - HEADER_SIZE) / RECORD_SIZE;

    STUDENT **results = NULL;
    if (num_physical_records > 0) { // Only allocate if there's potential for records
         results = malloc(num_physical_records * sizeof(STUDENT *)); // Max possible needed
         if (!results) { /*perror("search malloc results"); */ return; }
    }
    int found_count = 0;

    for (int rrn = 0; rrn < num_physical_records; rrn++) {
        STUDENT *s = malloc(sizeof(STUDENT));
        if (!s) { /*perror("search malloc student"); */ break; } // Critical error

        if (!readRecord(fp, s, rrn)) {
            // fprintf(stderr, "Error reading record at rrn %d during search.\n", rrn);
            free(s);
            continue;
        }

        if (s->sid[0] == DELETED_MARKER) { // Skip deleted records
            free(s);
            continue;
        }

        int match = 0;
        switch (f) {
            case SID:  if (strcmp(s->sid, keyval) == 0) match = 1; break;
            case NAME: if (strcmp(s->name, keyval) == 0) match = 1; break;
            case DEPT: if (strcmp(s->dept, keyval) == 0) match = 1; break;
            default:   /*fprintf(stderr, "Unsupported field for search.\n");*/ free(s); continue; // Should not happen
        }

        if (match) {
            if (found_count < num_physical_records) { // Should always be true if allocated enough
                results[found_count++] = s;
            } else { // Should not happen with pre-allocation based on physical records
                free(s);
            }
        } else {
            free(s);
        }
    }

    print((const STUDENT **)results, found_count);

    for (int i = 0; i < found_count; i++) {
        free(results[i]);
    }
    if (results) free(results);
}

/*--------------------------------------------------
  print: 검색 결과 출력 (Provided, unchanged)
--------------------------------------------------*/
void print(const STUDENT *s[], int n) {
    printf("#records = %d\n", n);
    for (int i = 0; i < n; i++) {
        if (s[i] != NULL) { // Added null check for safety, though logic should prevent it
            printf("%s#%s#%s#%s#%s#\n",
                   s[i]->sid, s[i]->name,
                   s[i]->dept, s[i]->addr,
                   s[i]->email);
        }
    }
}

/*--------------------------------------------------
  getFieldID: 문자열 -> enum FIELD (Provided, unchanged)
--------------------------------------------------*/
enum FIELD getFieldID(char *fieldname) {
    if (strcmp(fieldname, "SID") == 0)   return SID;
    if (strcmp(fieldname, "NAME") == 0)  return NAME;
    if (strcmp(fieldname, "DEPT") == 0)  return DEPT;
    // 과제4에서는 ADDR, EMAIL도 있었으나, 검색/삭제 조건은 SID, NAME, DEPT만 사용.
    // 과제5 명세: "검색 키로 사용하는 필드명으로 SID, NAME, DEPT 등 세 개만을 사용하며"
    // "검색 조건의 필드는 학번(SID), 이름(NAME), 학과(DEPT) 셋 중 하나를 사용한다."
    // If other fields are passed for search/delete, it's an error or undefined.
    // For robustness, can add:
    // if (strcmp(fieldname, "ADDR") == 0)  return ADDR;
    // if (strcmp(fieldname, "EMAIL") == 0) return EMAIL;
    fprintf(stderr, "Unknown or unsupported field name for operation: %s\n", fieldname);
    exit(1); // Or return an error indicator
}

/*--------------------------------------------------
  main: 옵션 처리 (-a from 과제4 is replaced by -i)
--------------------------------------------------*/
int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr,
                "Usage:\n"
                "  %s -i <file> \"sid\" \"name\" \"dept\" \"addr\" \"email\" (Insert)\n"
                "  %s -d <file> \"FIELD=value\" (Delete)\n"
                "  %s -s <file> \"FIELD=value\" (Search)\n",
                argv[0], argv[0], argv[0]);
        return 1;
    }

    char *opt = argv[1];
    char *fname = argv[2];
    FILE *fp;

    // Try to open existing file for read/write binary
    fp = fopen(fname, "r+b");
    if (!fp) {
        // If opening with r+b fails, file might not exist. Try to create it.
        fp = fopen(fname, "w+b"); // Create new file / truncate existing
        if (!fp) {
            perror("Failed to open or create file");
            return 1;
        }
        // Initialize header for a new file
        int initial_total_records = 0;
        int initial_deleted_head = DELETED_LIST_NULL; // -1 for empty deleted list
        if (fwrite(&initial_total_records, sizeof(int), 1, fp) != 1) {
            perror("Failed to write initial total_records to new file");
            fclose(fp);
            return 1;
        }
        if (fwrite(&initial_deleted_head, sizeof(int), 1, fp) != 1) {
            perror("Failed to write initial deleted_head to new file");
            fclose(fp);
            return 1;
        }
        fflush(fp);
        // Since we just created it with w+b, we might want to close and reopen with r+b
        // to ensure read operations work as expected, or simply ensure subsequent
        // fseeks are from SEEK_SET. For simplicity, we'll continue with the w+b handle
        // assuming operations will correctly seek. A safer approach is close and reopen.
        // For this assignment, continuing with 'fp' should be fine.
    }


    if (strcmp(opt, "-i") == 0) { // Insert (replaces 과제4's -a append)
        if (argc != 8) {
            fprintf(stderr, "Invalid insert args. Usage: %s -i <file> \"sid\" \"name\" \"dept\" \"addr\" \"email\"\n", argv[0]);
            fclose(fp);
            return 1;
        }
        if (!insert(fp, argv[3], argv[4], argv[5], argv[6], argv[7])) {
            // fprintf(stderr, "Insert operation failed.\n"); // Output not required by spec
        }
    } else if (strcmp(opt, "-s") == 0) { // Search
        if (argc != 4) {
            fprintf(stderr, "Invalid search args. Usage: %s -s <file> \"FIELD=value\"\n", argv[0]);
            fclose(fp);
            return 1;
        }
        char cond_buffer[100]; // Buffer for mutable string
        strncpy(cond_buffer, argv[3], sizeof(cond_buffer)-1);
        cond_buffer[sizeof(cond_buffer)-1] = '\0';

        char *fieldname = strtok(cond_buffer, "=");
        char *keyval = strtok(NULL, "=");

        if (!fieldname || !keyval) {
            fprintf(stderr, "Bad search condition format. Expected \"FIELD=value\".\n");
            fclose(fp);
            return 1;
        }
        enum FIELD f_id = getFieldID(fieldname); // getFieldID will exit if fieldname is invalid
        search(fp, f_id, keyval);

    } else if (strcmp(opt, "-d") == 0) { // Delete
         if (argc != 4) {
            fprintf(stderr, "Invalid delete args. Usage: %s -d <file> \"FIELD=value\"\n", argv[0]);
            fclose(fp);
            return 1;
        }
        char cond_buffer[100]; // Buffer for mutable string
        strncpy(cond_buffer, argv[3], sizeof(cond_buffer)-1);
        cond_buffer[sizeof(cond_buffer)-1] = '\0';
        
        char *fieldname = strtok(cond_buffer, "=");
        char *keyval = strtok(NULL, "=");

        if (!fieldname || !keyval) {
            fprintf(stderr, "Bad delete condition format. Expected \"FIELD=value\".\n");
            fclose(fp);
            return 1;
        }
        enum FIELD f_id = getFieldID(fieldname); // getFieldID will exit if fieldname is invalid
        if (!delete(fp, f_id, keyval)) {
            // fprintf(stderr, "Delete operation failed or no records matched.\n"); // Output not required
        }
    }
    else {
        fprintf(stderr, "Unknown option: %s\n", opt);
        fclose(fp);
        return 1;
    }

    fclose(fp);
    return 0;
}
