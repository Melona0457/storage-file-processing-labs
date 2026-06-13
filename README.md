# Storage File Processing Labs

> 레코드 파일, flash translation layer, hybrid mapping, 학생 레코드 관리 기능을 구현한 파일처리 실습 모음입니다.

## Portfolio Focus

이 저장소는 파일을 단순히 읽고 쓰는 수준을 넘어, **레코드 단위 저장 방식과 flash memory의 page/block 접근 모델을 코드로 구현한 경험**을 보여줍니다. 저장장치 제약을 소프트웨어 계층에서 어떻게 관리하는지 과제별로 확인할 수 있습니다.

## Lab Index

| Folder | Topic | Main Files |
| --- | --- | --- |
| `labs/hw01-record-file-operations` | 레코드 파일 조작 | `copy.c`, `read.c`, `write.c`, `insert.c`, `delete.c`, `merge.c` |
| `labs/hw02-flash-translation-layer` | FTL 기초 | `fdevicedriver.c`, `ftlmgr.c`, `flash.h` |
| `labs/hw03-hybrid-mapping-ftl` | Hybrid mapping FTL | `main.c`, `ftlmgr.c`, `hybridmapping.h` |
| `labs/hw04-student-record-index` | 학생 레코드 index | `student.c`, `student.h` |
| `labs/hw05-student-record-manager` | 학생 레코드 관리 | `student.c`, `student.h` |

## Technical Highlights

- 고정 길이 레코드와 구조체 기반 데이터를 파일 offset에 맞춰 저장하고 조회했습니다.
- flash memory의 page read/write와 block erase 제약을 시뮬레이션했습니다.
- logical page number와 physical page number 사이의 mapping table을 관리했습니다.
- 학생 레코드 과제에서는 저장, 검색, 삭제 흐름을 구조체와 파일 I/O로 구현했습니다.

## Repository Structure

```text
labs/
  hw01-record-file-operations/
  hw02-flash-translation-layer/
  hw03-hybrid-mapping-ftl/
  hw04-student-record-index/
  hw05-student-record-manager/
```

## How to Build

과제별로 필요한 파일을 함께 컴파일합니다.

```bash
cd labs/hw03-hybrid-mapping-ftl
gcc -Wall -Wextra -o ftl main.c ftlmgr.c fdevicedriver.c
```

실행 인자는 원 수업 환경의 채점 스크립트와 연결되어 있어, 로컬에서는 과제별 main 함수와 입력 형식을 확인한 뒤 실행합니다.

## Public Release Notes

- 수업 명세, 보고서, 채점 스크립트, 실행 산출물은 포함하지 않았습니다.
- 공개용으로 소스 파일만 정리했습니다.
- 파일 처리 과제 특성상 생성되는 `.dat`, `.bin`, 임시 파일은 `.gitignore` 대상입니다.

## Retrospective

이 과제들은 자료구조가 메모리 안에서만 끝나지 않고 파일 offset, block erase, page mapping 같은 저장장치 제약과 연결된다는 점이 핵심이었습니다. 특히 FTL 구현을 통해 하드웨어 제약을 소프트웨어 추상화로 숨기는 방식이 실제 시스템 설계에서 얼마나 중요한지 배웠습니다.
