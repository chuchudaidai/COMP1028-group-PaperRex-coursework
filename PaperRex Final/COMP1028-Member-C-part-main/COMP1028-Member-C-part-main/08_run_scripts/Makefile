CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -O2 -I. -Ithird_party
LDLIBS  ?= -lm
SRC      = main.c index.c search.c collection.c third_party/document.c

all: search

search: $(SRC) index.h search.h collection.h third_party/document.h
	$(CC) $(CFLAGS) $(SRC) -o $@ $(LDLIBS)

run: search
	./search

clean:
	rm -f search search.exe report.txt report.csv index.txt
