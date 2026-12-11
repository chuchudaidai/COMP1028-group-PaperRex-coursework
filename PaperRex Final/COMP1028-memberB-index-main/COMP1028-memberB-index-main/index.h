/*
 * index.h - COMP1028 倒排索引模块（Member B）
 *
 * 数据契约：Document 由 Member A 的 document.h 提供，字段为
 *     int   doc_id;
 *     char  filename[MAX_FILENAME];   // A 用定长数组
 *     char **terms;
 *     int   term_count;
 *     int   unique_term_count;
 * 本模块只读 Document，不修改、不释放它的内存。
 */

#ifndef INDEX_H
#define INDEX_H

#include "document.h"

/* 一条 posting：某个词在某篇文档里的出现情况 */
typedef struct Posting
{
    int             doc_id;
    int             tf;         /* term frequency：该词在这篇文档里出现几次 */
    struct Posting *next;
} Posting;

/* 倒排表里的一个词条 */
typedef struct IndexEntry
{
    char             *term;
    Posting          *postings;  /* 按 doc_id 升序的单链表 */
    Posting          *tail;      /* 建表时的尾指针，O(1) 追加用 */
    int               df;        /* document frequency：出现在几篇文档里 */
    int               cf;        /* collection frequency：全集合出现次数 */
    struct IndexEntry *next;     /* 哈希桶内链 */
} IndexEntry;

/* 一次查询的结果节点（链表，score 降序，同分按 doc_id 升序） */
typedef struct Result
{
    int           doc_id;
    double        score;
    int           matched_terms;  /* 命中了几个不同的查询词 */
    int           total_hits;     /* 这些词在该文档中的总出现次数 */
    struct Result *next;
} Result;

/* 索引本体 */
typedef struct InvertedIndex
{
    IndexEntry **buckets;
    int          bucket_count;
    int          term_count;     /* 词表大小 */
    int          posting_count;  /* posting 总条数 */
    int          doc_count;
    int          total_tokens;   /* 建索引时读到的词元总数 */
    int          max_doc_id;     /* 出现过的最大 doc_id，用于分配累加数组 */
} InvertedIndex;

/* 由 A 的文档数组建索引；n 为文档数。失败返回 NULL。 */
InvertedIndex *index_build(const Document *docs, int n);

/* 查词条，找不到返回 NULL */
IndexEntry *index_find(const InvertedIndex *index, const char *term);

/* 释放整个索引 */
void index_free(InvertedIndex *index);

/* 打印集合统计与索引统计（含最高频词 Top 10） */
void index_print_stats(const InvertedIndex *index, const Document *docs);

/* 索引持久化（文本格式，见 index.c 顶部说明）；成功返回 1 */
int index_save(const InvertedIndex *index, const char *path);
InvertedIndex *index_load(const char *path);

#endif /* INDEX_H */