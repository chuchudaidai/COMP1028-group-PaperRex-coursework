/*
 * index.c - 倒排索引（Member B）
 *
 * 结构：哈希表（链地址法）+ 每个词条一条 posting 单链表。
 *   查找：O(1) 平均，最坏 O(T)（全部词落在一个桶里）
 *   建表：O(W)，W = 集合里的词元总数（每词一次哈希查找 + 一次尾插）
 *   单次查询：O(Q + Σ df(t))，Q = 查询词数；对比线性扫描 O(Q × W)，这是索引的意义。
 *
 * 持久化格式（index_save / index_load 一致）：
 *   HACKINDEX 1
 *   doc_count <n>
 *   total_tokens <t>
 *   term_count <k>
 *   <term> <df> <cf> <doc_id>:<tf> <doc_id>:<tf> ...
 * 词元只含字母，不含空格，因此空白分隔即可解析。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "index.h"

#define INITIAL_BUCKETS 1024
#define MAX_LOAD_FACTOR 2          /* term_count / bucket_count 上限 */
#define MAX_TERM_STORE  256

/* ---------------------------------------------------------------- helpers */

static unsigned long hash_term(const char *s)
{
    /* FNV-1a，32 位足够 */
    unsigned long h = 2166136261UL;

    while (*s)
    {
        h ^= (unsigned char)(*s++);
        h *= 16777619UL;
    }

    return h;
}

static char *dup_string(const char *s)
{
    size_t len = strlen(s) + 1;
    char  *p   = malloc(len);

    if (p != NULL)
        memcpy(p, s, len);

    return p;
}

static IndexEntry *entry_create(const char *term)
{
    IndexEntry *e = calloc(1, sizeof(IndexEntry));

    if (e == NULL)
        return NULL;

    e->term = dup_string(term);

    if (e->term == NULL)
    {
        free(e);
        return NULL;
    }

    return e;
}

/* 在单个桶的链上找词 */
static IndexEntry *bucket_find(IndexEntry *head, const char *term)
{
    IndexEntry *cur;

    for (cur = head; cur != NULL; cur = cur->next)
    {
        if (strcmp(cur->term, term) == 0)
            return cur;
    }

    return NULL;
}

/* 往 posting 链尾追加一个词元；同文档连续出现则只加 tf */
static int posting_add(IndexEntry *e, int doc_id)
{
    if (e->tail != NULL && e->tail->doc_id == doc_id)
    {
        e->tail->tf++;
        e->cf++;
        return 1;
    }

    {
        Posting *p = calloc(1, sizeof(Posting));

        if (p == NULL)
            return 0;

        p->doc_id = doc_id;
        p->tf     = 1;

        if (e->tail == NULL)
            e->postings = p;
        else
            e->tail->next = p;

        e->tail = p;
        e->df++;
        e->cf++;
    }

    return 1;
}

/* 桶数组扩容（翻倍后重新挂链） */
static int index_grow(InvertedIndex *idx)
{
    int          new_count = idx->bucket_count * 2;
    IndexEntry **new_buckets;
    int          i;

    new_buckets = calloc((size_t)new_count, sizeof(IndexEntry *));

    if (new_buckets == NULL)
        return 0;

    for (i = 0; i < idx->bucket_count; i++)
    {
        IndexEntry *cur = idx->buckets[i];

        while (cur != NULL)
        {
            IndexEntry *next = cur->next;
            unsigned long h   = hash_term(cur->term) & (unsigned long)(new_count - 1);

            cur->next          = new_buckets[h];
            new_buckets[h]     = cur;
            cur                = next;
        }
    }

    free(idx->buckets);
    idx->buckets      = new_buckets;
    idx->bucket_count = new_count;

    return 1;
}

static IndexEntry *index_intern(InvertedIndex *idx, const char *term)
{
    unsigned long h = hash_term(term) & (unsigned long)(idx->bucket_count - 1);
    IndexEntry   *e = bucket_find(idx->buckets[h], term);

    if (e != NULL)
        return e;

    e = entry_create(term);

    if (e == NULL)
        return NULL;

    e->next          = idx->buckets[h];
    idx->buckets[h]  = e;
    idx->term_count++;

    return e;
}

/* ---------------------------------------------------------------- build */

InvertedIndex *index_build(const Document *docs, int n)
{
    InvertedIndex *idx;
    int            d;

    if (docs == NULL || n <= 0)
        return NULL;

    idx = calloc(1, sizeof(InvertedIndex));

    if (idx == NULL)
        return NULL;

    idx->bucket_count = INITIAL_BUCKETS;
    idx->buckets      = calloc((size_t)INITIAL_BUCKETS, sizeof(IndexEntry *));

    if (idx->buckets == NULL)
    {
        free(idx);
        return NULL;
    }

    idx->doc_count = n;

    for (d = 0; d < n; d++)
    {
        int t;

        if (docs[d].doc_id > idx->max_doc_id)
            idx->max_doc_id = docs[d].doc_id;

        for (t = 0; t < docs[d].term_count; t++)
        {
            const char *term = docs[d].terms[t];
            IndexEntry *e;

            if (term == NULL || term[0] == '\0')
                continue;

            e = index_intern(idx, term);

            if (e == NULL)
            {
                index_free(idx);
                return NULL;
            }

            if (!posting_add(e, docs[d].doc_id))
            {
                index_free(idx);
                return NULL;
            }

            idx->total_tokens++;
        }

        /* 词表膨胀时扩桶，保持装载因子在阈值内 */
        if (idx->term_count > idx->bucket_count * MAX_LOAD_FACTOR)
        {
            if (!index_grow(idx))
            {
                index_free(idx);
                return NULL;
            }
        }
    }

    /* 统计 posting 条数 */
    {
        int i;

        idx->posting_count = 0;

        for (i = 0; i < idx->bucket_count; i++)
        {
            IndexEntry *cur = idx->buckets[i];

            while (cur != NULL)
            {
                idx->posting_count += cur->df;
                cur = cur->next;
            }
        }
    }

    return idx;
}

IndexEntry *index_find(const InvertedIndex *index, const char *term)
{
    unsigned long h;

    if (index == NULL || term == NULL || index->bucket_count <= 0)
        return NULL;

    h = hash_term(term) & (unsigned long)(index->bucket_count - 1);

    return bucket_find(index->buckets[h], term);
}

void index_free(InvertedIndex *index)
{
    int i;

    if (index == NULL)
        return;

    if (index->buckets != NULL)
    {
        for (i = 0; i < index->bucket_count; i++)
        {
            IndexEntry *cur = index->buckets[i];

            while (cur != NULL)
            {
                IndexEntry *next_entry = cur->next;
                Posting    *p          = cur->postings;

                while (p != NULL)
                {
                    Posting *next_posting = p->next;
                    free(p);
                    p = next_posting;
                }

                free(cur->term);
                free(cur);
                cur = next_entry;
            }
        }

        free(index->buckets);
    }

    free(index);
}

/* ---------------------------------------------------------------- stats */

typedef struct
{
    const char *term;
    int         cf;
} FreqPair;

static int cmp_freq_desc(const void *a, const void *b)
{
    const FreqPair *x = a;
    const FreqPair *y = b;

    if (x->cf != y->cf)
        return (x->cf < y->cf) ? 1 : -1;

    return strcmp(x->term, y->term);
}

void index_print_stats(const InvertedIndex *index, const Document *docs)
{
    int       total_terms = 0;
    int       i;
    FreqPair *top;
    int       top_n = 10;
    int       filled = 0;

    if (index == NULL)
    {
        printf("  [统计] 索引尚未建立。\n");
        return;
    }

    if (docs != NULL)
    {
        for (i = 0; i < index->doc_count; i++)
            total_terms += docs[i].term_count;
    }

    printf("\n  --- 集合统计 ---\n");
    printf("  文档数            : %d\n", index->doc_count);
    printf("  词元总数          : %d\n", total_terms);
    printf("  平均每篇词数      : %.1f\n",
           index->doc_count > 0 ? (double)total_terms / index->doc_count : 0.0);

    printf("\n  --- 索引统计 ---\n");
    printf("  唯一词数(词表)    : %d\n", index->term_count);
    printf("  posting 条数      : %d\n", index->posting_count);
    printf("  平均 df           : %.2f\n",
           index->term_count > 0 ? (double)index->posting_count / index->term_count : 0.0);
    printf("  哈希桶数          : %d (装载因子 %.2f)\n",
           index->bucket_count,
           index->bucket_count > 0 ? (double)index->term_count / index->bucket_count : 0.0);
    printf("  建索引读取词元    : %d\n", index->total_tokens);

    /* 最高频词 Top 10 */
    top = calloc((size_t)top_n, sizeof(FreqPair));

    if (top == NULL)
        return;

    for (i = 0; i < index->bucket_count; i++)
    {
        IndexEntry *cur = index->buckets[i];

        while (cur != NULL)
        {
            FreqPair item;

            item.term = cur->term;
            item.cf   = cur->cf;

            if (filled < top_n)
            {
                top[filled++] = item;
                qsort(top, (size_t)filled, sizeof(FreqPair), cmp_freq_desc);
            }
            else if (item.cf > top[top_n - 1].cf)
            {
                top[top_n - 1] = item;
                qsort(top, (size_t)top_n, sizeof(FreqPair), cmp_freq_desc);
            }

            cur = cur->next;
        }
    }

    printf("\n  --- 最高频词 Top %d ---\n", filled);

    for (i = 0; i < filled; i++)
        printf("  %2d. %-20s cf=%d\n", i + 1, top[i].term, top[i].cf);

    free(top);
}

/* ---------------------------------------------------------------- persist */

int index_save(const InvertedIndex *index, const char *path)
{
    FILE *fp;
    int   i;
    int   written = 0;

    if (index == NULL || path == NULL)
        return 0;

    fp = fopen(path, "w");

    if (fp == NULL)
    {
        printf("  [错误] 无法写入索引文件：%s\n", path);
        return 0;
    }

    fprintf(fp, "HACKINDEX 1\n");
    fprintf(fp, "doc_count %d\n", index->doc_count);
    fprintf(fp, "total_tokens %d\n", index->total_tokens);
    fprintf(fp, "term_count %d\n", index->term_count);

    for (i = 0; i < index->bucket_count; i++)
    {
        IndexEntry *cur = index->buckets[i];

        while (cur != NULL)
        {
            Posting *p;

            fprintf(fp, "%s %d %d", cur->term, cur->df, cur->cf);

            for (p = cur->postings; p != NULL; p = p->next)
                fprintf(fp, " %d:%d", p->doc_id, p->tf);

            fprintf(fp, "\n");
            written++;
            cur = cur->next;
        }
    }

    fclose(fp);

    printf("  [索引] 已保存 %d 个词条到 %s\n", written, path);

    return 1;
}

InvertedIndex *index_load(const char *path)
{
    FILE          *fp;
    InvertedIndex *idx;
    char           line[MAX_TERM_STORE * 8];
    int            version = 0;

    if (path == NULL)
        return NULL;

    fp = fopen(path, "r");

    if (fp == NULL)
    {
        printf("  [错误] 无法打开索引文件：%s\n", path);
        return NULL;
    }

    if (fgets(line, sizeof line, fp) == NULL ||
        sscanf(line, "HACKINDEX %d", &version) != 1 ||
        version != 1)
    {
        printf("  [错误] 索引文件格式不正确：%s\n", path);
        fclose(fp);
        return NULL;
    }

    idx = calloc(1, sizeof(InvertedIndex));

    if (idx == NULL)
    {
        fclose(fp);
        return NULL;
    }

    idx->bucket_count = INITIAL_BUCKETS;
    idx->buckets      = calloc((size_t)INITIAL_BUCKETS, sizeof(IndexEntry *));

    if (idx->buckets == NULL)
    {
        free(idx);
        fclose(fp);
        return NULL;
    }

    /* 三行头部 */
    while (fgets(line, sizeof line, fp) != NULL)
    {
        int value;

        if (sscanf(line, "doc_count %d", &value) == 1)
            idx->doc_count = value;
        else if (sscanf(line, "total_tokens %d", &value) == 1)
            idx->total_tokens = value;
        else if (sscanf(line, "term_count %d", &value) == 1)
        {
            idx->term_count = value;
            break;
        }
    }

    while (fgets(line, sizeof line, fp) != NULL)
    {
        char term[MAX_TERM_STORE];
        int  df = 0;
        int  cf = 0;
        int  offset = 0;
        IndexEntry *e;

        if (sscanf(line, "%255s %d %d%n", term, &df, &cf, &offset) != 3)
            continue;

        e = entry_create(term);

        if (e == NULL)
        {
            index_free(idx);
            fclose(fp);
            return NULL;
        }

        e->df = df;
        e->cf = cf;

        {
            const char *cursor = line + offset;

            while (*cursor != '\0')
            {
                int doc_id = 0;
                int tf     = 0;
                int used   = 0;

                if (sscanf(cursor, " %d:%d%n", &doc_id, &tf, &used) != 2)
                    break;

                {
                    Posting *p = calloc(1, sizeof(Posting));

                    if (p == NULL)
                    {
                        free(e->term);
                        free(e);
                        index_free(idx);
                        fclose(fp);
                        return NULL;
                    }

                    p->doc_id = doc_id;
                    p->tf     = tf;

                    if (doc_id > idx->max_doc_id)
                        idx->max_doc_id = doc_id;

                    if (e->tail == NULL)
                        e->postings = p;
                    else
                        e->tail->next = p;

                    e->tail = p;
                }

                cursor += used;
            }
        }

        {
            unsigned long h = hash_term(e->term) & (unsigned long)(idx->bucket_count - 1);

            e->next         = idx->buckets[h];
            idx->buckets[h] = e;
        }

        idx->posting_count += e->df;
    }

    fclose(fp);

    if (idx->term_count <= 0)
    {
        index_free(idx);
        return NULL;
    }

    return idx;
}