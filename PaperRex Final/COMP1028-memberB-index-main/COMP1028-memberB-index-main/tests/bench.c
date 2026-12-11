/*
 * bench.c - 索引检索 vs 线性扫描的耗时对比（Member B）
 *
 * 做法：在内存里造一份确定性语料（同一随机种子），
 *   1) 建倒排索引后跑 Q 次查询；
 *   2) 用"每篇文档逐词比对"的线性扫描跑同样的 Q 次查询；
 * 用 clock() 计时并打印平均耗时与加速比。
 *
 * 编译：
 *   gcc -std=c11 -O2 tests/bench.c index.c search.c third_party/document.c -o bench -lm
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "index.h"
#include "search.h"

#define DOC_COUNT   200
#define TERMS_PER_DOC 500
#define VOCAB_SIZE  2000
#define QUERY_COUNT 2000

static unsigned long long rng_state = 12345ULL;

static int count_results_c(const Result *r)
{
    int n = 0;

    while (r != NULL)
    {
        n++;
        r = r->next;
    }

    return n;
}

static unsigned long long next_rand(void)
{
    rng_state = rng_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (rng_state >> 33);
}

static void build_corpus(Document *docs, char vocabulary[][16])
{
    int i;
    int t;

    /* 词表必须是小写纯字母：document 层（Member A）已把词元归一化成小写字母，
     * 带数字或符号的"词"永远匹配不到，这里不能用来造语料。 */
    for (i = 0; i < VOCAB_SIZE; i++)
        snprintf(vocabulary[i], 16, "w%c%c%c",
                 (char)('a' + (i / 676) % 26),
                 (char)('a' + (i / 26) % 26),
                 (char)('a' + i % 26));

    for (i = 0; i < DOC_COUNT; i++)
    {
        docs[i].doc_id     = i;
        docs[i].term_count = TERMS_PER_DOC;
        docs[i].unique_term_count = TERMS_PER_DOC;
        docs[i].terms      = malloc((size_t)TERMS_PER_DOC * sizeof(char *));

        snprintf(docs[i].filename, MAX_FILENAME, "synthetic_%03d.txt", i);

        for (t = 0; t < TERMS_PER_DOC; t++)
        {
            const char *word = vocabulary[(int)(next_rand() % VOCAB_SIZE)];

            docs[i].terms[t] = malloc(strlen(word) + 1);
            strcpy(docs[i].terms[t], word);
        }
    }
}

static void free_corpus(Document *docs)
{
    int i;
    int t;

    for (i = 0; i < DOC_COUNT; i++)
    {
        for (t = 0; t < docs[i].term_count; t++)
            free(docs[i].terms[t]);

        free(docs[i].terms);
        docs[i].terms      = NULL;
        docs[i].term_count = 0;
    }
}

/* 线性扫描：不看索引，直接把每篇文档的每个词和查询词比一遍 */
static int linear_scan(const Document *docs, int n,
                       const char *const *tokens, int q, int *out_hits)
{
    int matched = 0;
    int d;
    int i;

    for (d = 0; d < n; d++)
    {
        int hits = 0;

        for (i = 0; i < docs[d].term_count; i++)
        {
            int k;

            for (k = 0; k < q; k++)
            {
                if (strcmp(docs[d].terms[i], tokens[k]) == 0)
                    hits++;
            }
        }

        out_hits[d] = hits;

        if (hits > 0)
            matched++;
    }

    return matched;
}

int main(void)
{
    Document docs[DOC_COUNT];
    char     vocabulary[VOCAB_SIZE][16];
    InvertedIndex *index;
    char     queries[QUERY_COUNT][32];
    clock_t  start;
    clock_t  finish;
    double   indexed_ms;
    double   linear_ms;
    long     checksum_index = 0;
    long     checksum_linear = 0;
    int      i;

    printf("==== Member B benchmark ====\n");
    printf("docs=%d  terms/doc=%d  vocabulary=%d  queries=%d\n\n",
           DOC_COUNT, TERMS_PER_DOC, VOCAB_SIZE, QUERY_COUNT);

    build_corpus(docs, vocabulary);

    start = clock();
    index = index_build(docs, DOC_COUNT);
    finish = clock();

    if (index == NULL)
    {
        printf("index_build failed\n");
        free_corpus(docs);
        return 1;
    }

    printf("index build      : %.1f ms  (terms=%d, postings=%d, tokens=%d)\n",
           (double)(finish - start) * 1000.0 / CLOCKS_PER_SEC,
           index->term_count, index->posting_count, index->total_tokens);

    /* 查询词直接取词表里的真实词，保证两边都能命中，比较才公平 */
    for (i = 0; i < QUERY_COUNT; i++)
        snprintf(queries[i], sizeof queries[i], "%s",
                 vocabulary[(int)(next_rand() % VOCAB_SIZE)]);
    /* --- indexed search --- */
    start = clock();

    for (i = 0; i < QUERY_COUNT; i++)
    {
        Result *r = index_search(index, DOC_COUNT, queries[i], 10);

        checksum_index += count_results_c(r);
        results_free(r);
    }

    finish = clock();
    indexed_ms = (double)(finish - start) * 1000.0 / CLOCKS_PER_SEC;

    /* --- linear scan --- */
    {
        int hits[DOC_COUNT];

        start = clock();

        for (i = 0; i < QUERY_COUNT; i++)
        {
            char tokens[MAX_QUERY_TERMS][MAX_TERM_LEN];
            int  q = query_split(queries[i], tokens, MAX_QUERY_TERMS);
            const char *ptrs[MAX_QUERY_TERMS];
            int  k;
            int  matched;

            for (k = 0; k < q; k++)
                ptrs[k] = tokens[k];

            matched = linear_scan(docs, DOC_COUNT, ptrs, q, hits);

            checksum_linear += (matched < 10) ? matched : 10;
        }

        finish = clock();
        linear_ms = (double)(finish - start) * 1000.0 / CLOCKS_PER_SEC;
    }

    printf("\n%-22s %-12s %-12s\n", "method", "total (ms)", "per query (ms)");
    printf("----------------------------------------------------\n");
    printf("%-22s %-12.2f %-12.3f\n", "inverted index", indexed_ms,
           indexed_ms / QUERY_COUNT);
    printf("%-22s %-12.2f %-12.3f\n", "linear scan", linear_ms,
           linear_ms / QUERY_COUNT);
    printf("----------------------------------------------------\n");
    printf("speed-up              : %.1fx\n",
           (linear_ms > 0.0) ? linear_ms / indexed_ms : 0.0);
    printf("sanity (top-10 hits)  : index=%ld  linear=%ld\n",
           checksum_index, checksum_linear);

    printf("\nnote: clock() 分辨率约 1 ms，单次查询耗时仅供参考。\n");

    index_free(index);
    free_corpus(docs);

    return 0;
}


