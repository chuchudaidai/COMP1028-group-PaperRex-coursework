# COMP1028 Coursework - Member B module
# 倒排索引 + 检索排序（index / search / collection / 菜单程序）
#
#   make            编译主程序 search_b
#   make test       编译并运行 41 项自测
#   make bench      编译并运行 "索引 vs 线性扫描" 计时对比
#   make run        编译并运行主程序（交互菜单）
#   make clean      删掉编译产物
#
# Windows 上用 MinGW-w64 的 gcc（例如 C:\msys64\mingw64\bin 下的 gcc），
# Linux / macOS / UNM 机房机器直接用 gcc 即可。

CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -O2 -I. -Ithird_party
LDLIBS  ?= -lm

CORE    = index.c search.c collection.c third_party/document.c
HEADERS = index.h search.h collection.h third_party/document.h

all: search_b

search_b: main.c $(CORE) $(HEADERS)
	$(CC) $(CFLAGS) main.c $(CORE) -o $@ $(LDLIBS)

test_b: tests/test_b.c $(CORE) $(HEADERS)
	$(CC) $(CFLAGS) tests/test_b.c $(CORE) -o $@ $(LDLIBS)

bench: tests/bench.c $(CORE) $(HEADERS)
	$(CC) $(CFLAGS) tests/bench.c $(CORE) -o $@ $(LDLIBS)

test: test_b
	./test_b

run: search_b
	./search_b

clean:
	rm -f search_b search_b.exe test_b test_b.exe bench bench.exe
	rm -f report.txt report.csv index.txt test_index.txt

.PHONY: all test run clean