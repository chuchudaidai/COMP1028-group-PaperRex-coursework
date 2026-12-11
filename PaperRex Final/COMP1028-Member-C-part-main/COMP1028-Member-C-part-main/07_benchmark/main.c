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

static void print_results(void)
{
    const Result *r;
    int rank = 0;

    printf("\n%-5s %-7s %-10s %-8s %-6s %s\n",
           "Rank", "DocID", "Score", "Matched", "Hits", "File");
    printf("-------------------------------------------------------------\n");
    for (r = last_results; r != NULL; r = r->next)
    {
        rank++;
        printf("%-5d %-7d %-10.4f %-8d %-6d %s\n", rank, r->doc_id, r->score,
               r->matched_terms, r->total_hits,
               (r->doc_id >= 0 && r->doc_id < doc_count)
                   ? docs[r->doc_id].filename : "(unknown)");
    }
}

static void do_search(void)
{
    char   query[LINE_SIZE], topbuf[LINE_SIZE];
    char   tokens[MAX_QUERY_TERMS][MAX_TERM_LEN];
    int    top_n = DEFAULT_TOP_N, n_tokens, i;
    clock_t t0;
    double ms;

    if (idx == NULL)
    {
        printf("Please load the collection and build the index first.\n");
        return;
    }
    read_line("Enter search query: ", query, sizeof query);

    n_tokens = query_split(query, tokens, MAX_QUERY_TERMS);
    if (n_tokens == 0)
    {
        printf("The query is empty (or contains only punctuation / stop words).\n");
        return;
    }

    read_line("How many results to show [10]: ", topbuf, sizeof topbuf);
    if (topbuf[0] != '\0' && (!parse_int(topbuf, &top_n) || top_n <= 0))
    {
        printf("Invalid number, using %d.\n", DEFAULT_TOP_N);
        top_n = DEFAULT_TOP_N;
    }

    printf("Searching for:");
    for (i = 0; i < n_tokens; i++)
        printf(" %s", tokens[i]);
    printf("\n");

    clear_results();
    t0 = clock();
    last_results = index_search(idx, doc_count, query, top_n);
    ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;

    snprintf(last_query, sizeof last_query, "%s", query);
    last_top_n = top_n;

    if (last_results == NULL)
    {
        printf("No matching documents found.\n");
        return;
    }
    print_results();
    printf("Search time: %.3f ms\n", ms);
}

static void do_stats(void)
{
    if (idx == NULL)
    {
        printf("Please load the collection and build the index first.\n");
        return;
    }
    index_print_stats(idx, docs);
}

static void do_view(void)
{
    char buf[LINE_SIZE];
    int  id, i, limit;

    if (doc_count == 0)
    {
        printf("Please load a collection first (option 1).\n");
        return;
    }
    read_line("Document ID: ", buf, sizeof buf);
    if (!parse_int(buf, &id) || id < 0 || id >= doc_count)
    {
        printf("Document ID must be a number from 0 to %d.\n", doc_count - 1);
        return;
    }
    printf("\nDocID %d | %s | %d terms (%d unique)\n", docs[id].doc_id,
           docs[id].filename, docs[id].term_count, docs[id].unique_term_count);
    limit = docs[id].term_count < 80 ? docs[id].term_count : 80;
    for (i = 0; i < limit; i++)
        printf("%s ", docs[id].terms[i]);
    if (docs[id].term_count > limit)
        printf("...");
    printf("\n");
}

static void do_save_report(void)
{
    if (last_results == NULL)
    {
        printf("No search results to save. Run a search first (option 4).\n");
        return;
    }
    if (results_save_text(docs, doc_count, last_results, last_query,
                          last_top_n, "report.txt"))
        printf("Saved report.txt\n");
    else
        printf("Could not save report.txt\n");

    if (results_save_csv(docs, doc_count, last_results, last_query,
                         "report.csv"))
        printf("Saved report.csv\n");
    else
        printf("Could not save report.csv\n");
}

static void do_index_file(void)
{
    char buf[LINE_SIZE];
    int  choice;

    printf("1. Save index to index.txt\n2. Load index from index.txt\n0. Back\n");
    read_line("Choose: ", buf, sizeof buf);
    if (!parse_int(buf, &choice))
        choice = 0;

    if (choice == 1)
    {
        if (idx == NULL)
            printf("No index to save yet.\n");
        else if (index_save(idx, "index.txt"))
            printf("Saved index.txt\n");
    }
    else if (choice == 2)
    {
        InvertedIndex *loaded = index_load("index.txt");
        if (loaded != NULL)
        {
            clear_results();
            clear_index();
            idx = loaded;
            printf("Loaded index: %d terms, %d postings.\n",
                   idx->term_count, idx->posting_count);
            if (doc_count == 0)
                printf("Note: load the collection too, so filenames can be shown.\n");
        }
    }
}

static int linear_scan(const char tokens[][MAX_TERM_LEN], int n_tokens)
{
    int d, t, k, matched_docs = 0;

    for (d = 0; d < doc_count; d++)
    {
        int hit = 0;
        for (k = 0; k < docs[d].term_count && !hit; k++)
            for (t = 0; t < n_tokens; t++)
                if (strcmp(docs[d].terms[k], tokens[t]) == 0)
                {
                    hit = 1;
                    break;
                }
        matched_docs += hit;
    }
    return matched_docs;
}

static void do_benchmark(void)
{
    char    query[LINE_SIZE], buf[LINE_SIZE];
    char    tokens[MAX_QUERY_TERMS][MAX_TERM_LEN];
    int     n_tokens, repeats = 1000, i, scan_hits = 0, idx_hits = 0;
    clock_t t0;
    double  idx_ms, lin_ms;
    Result *r, *p;

    if (idx == NULL)
    {
        printf("Please load the collection and build the index first.\n");
        return;
    }
    read_line("Benchmark query: ", query, sizeof query);
    n_tokens = query_split(query, tokens, MAX_QUERY_TERMS);
    if (n_tokens == 0)
    {
        printf("The query is empty.\n");
        return;
    }
    read_line("Repeat count [1000]: ", buf, sizeof buf);
    if (buf[0] != '\0' && (!parse_int(buf, &repeats) || repeats <= 0))
        repeats = 1000;

    t0 = clock();
    for (i = 0; i < repeats; i++)
    {
        r = index_search(idx, doc_count, query, doc_count);
        if (i == 0)
            for (p = r; p != NULL; p = p->next)
                idx_hits++;
        results_free(r);
    }
    idx_ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;

    t0 = clock();
    for (i = 0; i < repeats; i++)
        scan_hits = linear_scan((const char (*)[MAX_TERM_LEN])tokens, n_tokens);
    lin_ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;

    printf("\nDocuments: %d | repeats: %d | matching docs: index=%d scan=%d\n",
           doc_count, repeats, idx_hits, scan_hits);
    printf("%-16s %12s %14s\n", "Method", "Total (ms)", "Per query (ms)");
    printf("%-16s %12.2f %14.4f\n", "Inverted index", idx_ms, idx_ms / repeats);
    printf("%-16s %12.2f %14.4f\n", "Linear scan", lin_ms, lin_ms / repeats);
    if (idx_ms > 0.0)
        printf("Speed-up: %.1fx\n", lin_ms / idx_ms);
    printf("(Index timing includes scoring + sorting; scan only finds matches.)\n");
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
        case 3: do_stats();       break;
        case 4: do_search();      break;
        case 5: do_view();        break;
        case 6: do_save_report(); break;
        case 7: do_index_file();  break;
        case 8: do_benchmark();   break;
        default: break;
        }
    } while (choice != 9);

    clear_results();
    clear_index();
    clear_collection();
    printf("Goodbye\n");
    return 0;
}
