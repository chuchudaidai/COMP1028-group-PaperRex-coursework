/*
 * search.c - 查询归一化、匹配、TF-IDF 打分、排序（Member B）
 *
 * 打分公式（确定性，无随机、无时间依赖）：
 *
 *      idf(t)   = log2( (N + 1) / (df(t) + 1) ) + 1
 *      w(t, d)  = 1 + log2( tf(t, d) )
 *      score(d) = Σ_{t ∈ query ∩ d}  w(t, d) · idf(t)
 *
 * 其中 N 为文档总数、df 为包含 t 的文档数、tf 为 t 在 d 中的出现次数。
 * 排序：score 降序；score 完全相同时按 doc_id 升序（兜底，保证结果稳定可复现）。
 *
 * 复杂度：单次查询 O(Q + Σ df(t) + M log M)，M 为命中文档数；
 * 对比"每次查询线性扫描整个集合"的 O(Q × W)，索引把 W（全集合词元数）
 * 换成了 df（只扫命中的 posting 链）。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#include "search.h"

/* 与 Member A 的 document.c 中 static 停用词表逐项一致（43 个词）。
 * A 未导出该表，B 只能镜像一份；两边若要改，必须同时改（见 README 第 5 节）。 */
static const char *STOP_WORDS[] =
{
    "a", "an", "and", "are", "as",
    "at", "be", "been", "but", "by",
    "for", "from", "had", "has", "have",
    "he", "her", "his", "i", "in",
    "is", "it", "its", "of", "on",
    "or", "our", "she", "that", "the",
    "their", "them", "there", "they", "this",
    "to", "was", "we", "were", "will",
    "with", "you", "your"
};

static int is_stop_word(const char *word)
{
    int i;
    int count = (int)(sizeof(STOP_WORDS) / sizeof(STOP_WORDS[0]));

    for (i = 0; i < count; i++)
    {
        if (strcmp(word, STOP_WORDS[i]) == 0)
            return 1;
    }

    return 0;
}

int query_split(const char *query, char tokens[][MAX_TERM_LEN], int max_terms)
{
    int  count  = 0;
    int  length = 0;
    char word[MAX_TERM_LEN];

    if (query == NULL || tokens == NULL || max_terms <= 0)
        return 0;

    while (*query != '\0')
    {
        unsigned char ch = (unsigned char)(*query);

        if (isalpha(ch))
        {
            if (length < MAX_TERM_LEN - 1)
                word[length++] = (char)tolower(ch);
        }
        else if (length > 0)
        {
            word[length] = '\0';

            if (!is_stop_word(word) && count < max_terms)
            {
                strcpy(tokens[count], word);
                count++;
            }

            length = 0;
        }

        query++;
    }

    if (length > 0)
    {
        word[length] = '\0';

        if (!is_stop_word(word) && count < max_terms)
        {
            strcpy(tokens[count], word);
            count++;
        }
    }

    return count;
}

typedef struct
{
    int    doc_id;
    double score;
    int    matched;
    int    hits;
} Candidate;

static int cmp_candidate(const void *a, const void *b)
{
    const Candidate *x = a;
    const Candidate *y = b;

    if (x->score > y->score)
        return -1;

    if (x->score < y->score)
        return 1;

    return (x->doc_id < y->doc_id) ? -1 : (x->doc_id > y->doc_id);
}

Result *index_search(const InvertedIndex *index, int n, const char *query, int top_n)
{
    char        tokens[MAX_QUERY_TERMS][MAX_TERM_LEN];
    int         q;
    int         doc_total;
    int         size;
    Candidate  *cand;
    Candidate  *hit_list;
    int         hit_count = 0;
    int         i;
    Result     *head = NULL;
    Result     *tail = NULL;

    if (index == NULL || query == NULL)
        return NULL;

    q = query_split(query, tokens, MAX_QUERY_TERMS);

    if (q == 0)
        return NULL;

    if (top_n <= 0)
        top_n = DEFAULT_TOP_N;

    doc_total = (n > 0) ? n : index->doc_count;

    size = index->max_doc_id + 1;

    if (size < doc_total)
        size = doc_total;

    if (size <= 0)
        return NULL;

    cand = calloc((size_t)size, sizeof(Candidate));

    if (cand == NULL)
        return NULL;

    for (i = 0; i < size; i++)
        cand[i].doc_id = i;

    for (i = 0; i < q; i++)
    {
        IndexEntry *e = index_find(index, tokens[i]);
        Posting    *p;
        double      idf;

        if (e == NULL)
            continue;

        idf = log2(((double)doc_total + 1.0) / ((double)e->df + 1.0)) + 1.0;

        for (p = e->postings; p != NULL; p = p->next)
        {
            if (p->doc_id < 0 || p->doc_id >= size)
                continue;

            cand[p->doc_id].score += (1.0 + log2((double)p->tf)) * idf;
            cand[p->doc_id].matched++;
            cand[p->doc_id].hits += p->tf;
        }
    }

    hit_list = malloc((size_t)size * sizeof(Candidate));

    if (hit_list == NULL)
    {
        free(cand);
        return NULL;
    }

    for (i = 0; i < size; i++)
    {
        if (cand[i].matched > 0)
            hit_list[hit_count++] = cand[i];
    }

    free(cand);

    if (hit_count == 0)
    {
        free(hit_list);
        return NULL;
    }

    qsort(hit_list, (size_t)hit_count, sizeof(Candidate), cmp_candidate);

    if (top_n > hit_count)
        top_n = hit_count;

    for (i = 0; i < top_n; i++)
    {
        Result *node = calloc(1, sizeof(Result));

        if (node == NULL)
        {
            results_free(head);
            free(hit_list);
            return NULL;
        }

        node->doc_id        = hit_list[i].doc_id;
        node->score         = hit_list[i].score;
        node->matched_terms = hit_list[i].matched;
        node->total_hits    = hit_list[i].hits;

        if (tail == NULL)
            head = node;
        else
            tail->next = node;

        tail = node;
    }

    free(hit_list);

    return head;
}

void results_free(Result *results)
{
    while (results != NULL)
    {
        Result *next = results->next;
        free(results);
        results = next;
    }
}

static const char *filename_of(const Document *docs, int doc_count, int doc_id)
{
    if (docs == NULL || doc_id < 0 || doc_id >= doc_count)
        return "(unknown)";

    return docs[doc_id].filename;
}

int results_save_text(const Document *docs, int doc_count, const Result *results,
                      const char *query, int top_n, const char *path)
{
    FILE       *fp;
    const Result *r;
    int         rank = 0;

    if (path == NULL)
        return 0;

    fp = fopen(path, "w");

    if (fp == NULL)
    {
        printf("  [错误] 无法写入报告文件：%s\n", path);
        return 0;
    }

    fprintf(fp, "COMP1028 Document Search - Search Report\n");
    fprintf(fp, "Query      : %s\n", (query != NULL) ? query : "");
    fprintf(fp, "Top-N      : %d\n", top_n);
    fprintf(fp, "Scoring    : score = sum over query terms of (1 + log2(tf)) * (log2((N+1)/(df+1)) + 1)\n");
    fprintf(fp, "Tie-break  : ascending doc_id\n");
    fprintf(fp, "------------------------------------------------------------\n");
    fprintf(fp, "%-4s %-6s %-9s %-8s %-8s %s\n",
            "rank", "doc_id", "score", "matched", "hits", "filename");

    for (r = results; r != NULL; r = r->next)
    {
        rank++;
        fprintf(fp, "%-4d %-6d %-9.4f %-8d %-8d %s\n",
                rank, r->doc_id, r->score, r->matched_terms, r->total_hits,
                filename_of(docs, doc_count, r->doc_id));
    }

    if (rank == 0)
        fprintf(fp, "(no matching document)\n");

    fprintf(fp, "------------------------------------------------------------\n");
    fprintf(fp, "Total shown: %d\n", rank);

    fclose(fp);

    printf("  [报告] 已写入 %s（%d 条结果）\n", path, rank);

    return 1;
}

int results_save_csv(const Document *docs, int doc_count, const Result *results,
                     const char *query, const char *path)
{
    FILE         *fp;
    const Result *r;
    int           rank = 0;

    if (path == NULL)
        return 0;

    fp = fopen(path, "w");

    if (fp == NULL)
    {
        printf("  [错误] 无法写入 CSV：%s\n", path);
        return 0;
    }

    fprintf(fp, "rank,doc_id,filename,score,matched_terms,total_hits,query\n");

    for (r = results; r != NULL; r = r->next)
    {
        rank++;
        fprintf(fp, "%d,%d,%s,%.4f,%d,%d,\"%s\"\n",
                rank, r->doc_id,
                filename_of(docs, doc_count, r->doc_id),
                r->score, r->matched_terms, r->total_hits,
                (query != NULL) ? query : "");
    }

    fclose(fp);

    printf("  [报告] 已写入 %s（%d 条结果）\n", path, rank);

    return 1;
}