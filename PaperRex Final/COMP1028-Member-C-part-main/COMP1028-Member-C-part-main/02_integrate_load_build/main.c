#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "document.h"
#include "index.h"
#include "search.h"
#include "collection.h"

#define LINE_SIZE 512

static Document       docs[MAX_DOCS];
static int            doc_count = 0;
static InvertedIndex *idx       = NULL;
static Result        *last_results = NULL;
static char           last_query[LINE_SIZE] = "";
static int            last_top_n = DEFAULT_TOP_N;

static int read_line(const char *prompt, char *buf, size_t size)
{
    size_t len;
    int ch;

    printf("%s", prompt);
    fflush(stdout);

    if (fgets(buf, (int)size, stdin) == NULL)
    {
        buf[0] = '\0';
        return 0;
    }

    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n')
        buf[len - 1] = '\0';
    else
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
    return 1;
}

static int parse_int(const char *text, int *value)
{
    char *end;
    long v;

    if (text[0] == '\0')
        return 0;
    v = strtol(text, &end, 10);
    while (*end == ' ' || *end == '\t')
        end++;
    if (*end != '\0' || v < -1000000L || v > 1000000L)
        return 0;
    *value = (int)v;
    return 1;
}

static void clear_results(void)
{
    results_free(last_results);
    last_results = NULL;
    last_query[0] = '\0';
}

static void clear_index(void)
{
    if (idx != NULL)
    {
        index_free(idx);
        idx = NULL;
    }
}

static void clear_collection(void)
{
    int i;
    for (i = 0; i < doc_count; i++)
        free_document(&docs[i]);
    doc_count = 0;
}

static void do_load(void)
{
    char path[LINE_SIZE];
    int  loaded, i;
    long total = 0;

    read_line("Folder containing .txt files [documents]: ", path, sizeof path);
    if (path[0] == '\0')
        strcpy(path, "documents");

    clear_results();
    clear_index();
    clear_collection();

    loaded = b_load_collection(path, docs, MAX_DOCS, &doc_count);
    if (loaded < 0)
    {
        printf("Error: cannot open folder \"%s\".\n", path);
        doc_count = 0;
        return;
    }
    if (loaded == 0)
    {
        printf("No readable .txt files in \"%s\".\n", path);
        return;
    }
    for (i = 0; i < doc_count; i++)
        total += docs[i].term_count;

    printf("Loaded %d documents, %ld terms (after stop-word removal).\n",
           doc_count, total);
    printf("Next: choose 2 to build the index.\n");
}

static void do_build(void)
{
    clock_t t0;
    double  ms;

    if (doc_count == 0)
    {
        printf("Please load a collection first (option 1).\n");
        return;
    }
    clear_results();
    clear_index();

    t0  = clock();
    idx = index_build(docs, doc_count);
    ms  = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;

    if (idx == NULL)
    {
        printf("Index build failed (out of memory or empty input).\n");
        return;
    }
    printf("Index built in %.1f ms: %d unique terms, %d postings.\n",
           ms, idx->term_count, idx->posting_count);
}

int main(void)
{
    char line[LINE_SIZE];
    int  choice = 0;

    do
    {
        printf("\n===== COMP1028 Document Search System =====\n");
        printf("1. Load Collection\n");
        printf("2. Build Index\n");
        printf("3. Show Statistics\n");
        printf("4. Search\n");
        printf("5. View Document\n");
        printf("6. Save Report\n");
        printf("7. Save / Load Index\n");
        printf("8. Benchmark (index vs linear scan)\n");
        printf("9. Exit\n");

        if (!read_line("Choose one option (1-9): ", line, sizeof line))
        {
            printf("\nInput ended.\n");
            break;
        }
        if (!parse_int(line, &choice) || choice < 1 || choice > 9)
        {
            printf("Invalid option. Please enter a number from 1 to 9.\n");
            choice = 0;
            continue;
        }

        switch (choice)
        {
        case 1: do_load();        break;
        case 2: do_build();       break;
        default: break;
        }
    } while (choice != 9);

    clear_results();
    clear_index();
    clear_collection();
    printf("Goodbye\n");
    return 0;
}
