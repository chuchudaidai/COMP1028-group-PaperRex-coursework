/*
 * test_b.c - Member B 模块的自测（assert 风格，失败即计数并继续）
 *
 * 不依赖真实语料文件：直接构造 Document 结构体，测索引 / 检索 / 排序 / 持久化。
 * 编译：
 *   gcc -std=c11 -Wall -Wextra -O2 tests/test_b.c index.c search.c \
 *       third_party/document.c -o test_b -lm
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "index.h"
#include "search.h"

static int passed = 0;
static int failed = 0;

#define CHECK(cond, msg)                                            \
    do {                                                            \
        if (cond) {                                                 \
            passed++;                                               \
            printf("  [PASS] %s\n", (msg));                         \
        } else {                                                    \
            failed++;                                               \
            printf("  [FAIL] %s  (line %d)\n", (msg), __LINE__);    \
        }                                                           \
    } while (0)

/* 造一个文档：terms 以 NULL 结尾 */
static void make_doc(Document *d, int doc_id, const char *filename,
                     const char *const *terms)
{
    int n = 0;
    int i;

    while (terms[n] != NULL)
        n++;

    memset(d, 0, sizeof *d);

    d->doc_id     = doc_id;
    d->term_count = n;
    d->terms      = malloc((size_t)n * sizeof(char *));

    for (i = 0; i < n; i++)
    {
        d->terms[i] = malloc(strlen(terms[i]) + 1);
        strcpy(d->terms[i], terms[i]);
    }

    snprintf(d->filename, MAX_FILENAME, "%s", filename);

    /* unique 只是 A 的统计字段，这里粗略置为 n */
    d->unique_term_count = n;
}

static void drop_doc(Document *d)
{
    int i;

    for (i = 0; i < d->term_count; i++)
        free(d->terms[i]);

    free(d->terms);
    d->terms      = NULL;
    d->term_count = 0;
}

static int count_results(const Result *r)
{
    int n = 0;

    while (r != NULL)
    {
        n++;
        r = r->next;
    }

    return n;
}

int main(void)
{
    Document docs[3];
    const char *t0[] = { "alpha", "beta", "beta", NULL };
    const char *t1[] = { "beta", "gamma", NULL };
    const char *t2[] = { "alpha", "alpha", "delta", NULL };
    InvertedIndex *idx;
    InvertedIndex *loaded;
    IndexEntry    *e;
    Result        *r;
    char           tokens[MAX_QUERY_TERMS][MAX_TERM_LEN];
    int            q;

    printf("==== Member B self test ====\n\n");

    make_doc(&docs[0], 0, "doc0.txt", t0);
    make_doc(&docs[1], 1, "doc1.txt", t1);
    make_doc(&docs[2], 2, "doc2.txt", t2);

    /* ---------- 建索引 ---------- */
    printf("[1] index_build\n");
    idx = index_build(docs, 3);
    CHECK(idx != NULL, "index built");
    CHECK(idx->doc_count == 3, "doc_count = 3");
    CHECK(idx->term_count == 4, "unique terms = 4 (alpha,beta,gamma,delta)");
    CHECK(idx->posting_count == 6, "postings = 6 (alpha:2 beta:2 gamma:1 delta:1)");
    CHECK(idx->total_tokens == 8, "total tokens = 8 (3 + 2 + 3)");

    /* ---------- 词条与 tf/df/cf ---------- */
    printf("\n[2] posting lists\n");
    e = index_find(idx, "beta");
    CHECK(e != NULL, "find beta");
    CHECK(e != NULL && e->df == 2, "beta df = 2");
    CHECK(e != NULL && e->cf == 3, "beta cf = 3");
    CHECK(e != NULL && e->postings != NULL && e->postings->doc_id == 0,
          "beta first posting doc 0 (ascending order)");
    CHECK(e != NULL && e->postings != NULL && e->postings->tf == 2,
          "beta tf in doc0 = 2");
    CHECK(e != NULL && e->postings->next != NULL &&
          e->postings->next->doc_id == 1, "beta second posting doc 1");
    CHECK(index_find(idx, "zulu") == NULL, "unknown term returns NULL");

    /* ---------- 查询归一化 ---------- */
    printf("\n[3] query normalization\n");
    q = query_split("  ALPHA,   beta!! ", tokens, MAX_QUERY_TERMS);
    CHECK(q == 2, "two tokens after trim/punctuation/case");
    CHECK(q == 2 && strcmp(tokens[0], "alpha") == 0, "lowercased token 1");
    CHECK(q == 2 && strcmp(tokens[1], "beta") == 0, "token 2");
    q = query_split("the of and", tokens, MAX_QUERY_TERMS);
    CHECK(q == 0, "stop words only -> 0 tokens");
    q = query_split("", tokens, MAX_QUERY_TERMS);
    CHECK(q == 0, "empty query -> 0 tokens");
    q = query_split("alpha   alpha", tokens, MAX_QUERY_TERMS);
    CHECK(q == 2, "repeated terms kept as 2 tokens (dedup happens in scoring)");

    /* ---------- 单词语义与 tf 排序 ---------- */
    printf("\n[4] single-term search\n");
    r = index_search(idx, 3, "alpha", 10);
    CHECK(r != NULL, "alpha matches 2 docs");
    CHECK(count_results(r) == 2, "two results returned");
    CHECK(r != NULL && r->doc_id == 2, "doc2 first (tf=2 beats tf=1)");
    CHECK(r != NULL && r->next != NULL && r->next->doc_id == 0,
          "doc0 second (tie-break path)");
    results_free(r);

    /* ---------- 多词查询 ---------- */
    printf("\n[5] multi-term search\n");
    r = index_search(idx, 3, "beta gamma", 10);
    CHECK(r != NULL && r->doc_id == 1, "doc1 ranks first (matches both terms)");
    CHECK(r != NULL && r->matched_terms == 2, "doc1 matched 2 query terms");
    results_free(r);

    /* ---------- 无结果 ---------- */
    printf("\n[6] no match / invalid input\n");
    r = index_search(idx, 3, "zulu", 10);
    CHECK(r == NULL, "unknown term -> NULL");
    results_free(r);
    r = index_search(idx, 3, "", 10);
    CHECK(r == NULL, "empty query -> NULL");
    results_free(r);
    r = index_search(idx, 3, "the and of", 10);
    CHECK(r == NULL, "stop words only -> NULL");
    results_free(r);
    r = index_search(NULL, 3, "alpha", 10);
    CHECK(r == NULL, "NULL index -> NULL");
    results_free(r);

    /* ---------- top-N 截断 ---------- */
    printf("\n[7] top-N\n");
    r = index_search(idx, 3, "alpha beta", 1);
    CHECK(count_results(r) == 1, "top_n = 1 returns exactly 1");
    results_free(r);
    r = index_search(idx, 3, "alpha", 0);
    CHECK(count_results(r) == 2, "top_n <= 0 falls back to default and is capped by hits");
    results_free(r);

    /* ---------- 同分兜底：doc_id 升序 ---------- */
    printf("\n[8] tie-break by doc_id\n");
    {
        Document tie[2];
        const char *same[] = { "omega", NULL };
        InvertedIndex *tie_idx;
        Result *tr;

        make_doc(&tie[0], 0, "a.txt", same);
        make_doc(&tie[1], 1, "b.txt", same);
        tie_idx = index_build(tie, 2);
        tr      = index_search(tie_idx, 2, "omega", 10);

        CHECK(tr != NULL && tr->doc_id == 0, "equal score -> smaller doc_id first");
        CHECK(tr != NULL && tr->next != NULL && tr->next->doc_id == 1,
              "then the larger doc_id");

        results_free(tr);
        index_free(tie_idx);
        drop_doc(&tie[0]);
        drop_doc(&tie[1]);
    }

    /* ---------- 持久化往返 ---------- */
    printf("\n[9] index save / load\n");
    CHECK(index_save(idx, "test_index.txt") == 1, "index saved");
    loaded = index_load("test_index.txt");
    CHECK(loaded != NULL, "index loaded");
    CHECK(loaded != NULL && loaded->term_count == idx->term_count, "term_count preserved");
    CHECK(loaded != NULL && loaded->posting_count == idx->posting_count,
          "posting_count preserved");
    CHECK(loaded != NULL && loaded->doc_count == 3, "doc_count preserved");
    {
        IndexEntry *lb = (loaded != NULL) ? index_find(loaded, "beta") : NULL;
        CHECK(lb != NULL && lb->postings != NULL && lb->postings->tf == 2,
              "tf preserved through round trip");
        CHECK(lb != NULL && lb->postings->next != NULL &&
              lb->postings->next->doc_id == 1, "posting order preserved");
    }
    if (loaded != NULL)
    {
        Result *lr = index_search(loaded, 3, "alpha", 10);
        CHECK(lr != NULL && lr->doc_id == 2, "search on loaded index works");
        results_free(lr);
    }
    index_free(loaded);

    CHECK(index_load("no_such_file.txt") == NULL, "missing index file -> NULL");

    /* ---------- 清理 ---------- */
    index_free(idx);
    index_free(NULL);           /* 不应崩溃 */
    results_free(NULL);
    drop_doc(&docs[0]);
    drop_doc(&docs[1]);
    drop_doc(&docs[2]);

    printf("\n==== %d passed, %d failed ====\n", passed, failed);

    return (failed == 0) ? 0 : 1;
}