/*
 * search.h - 查询处理与相关度打分（Member B）
 *
 * 归一化规则与 Member A 的 document.c 完全一致：
 *   逐字符扫描，isalpha 的字符转小写并累积；其余字符（标点、数字、空白、撇号）
 *   一律视为词的分隔符；取出的词若非停用词则保留。
 * 停用词表与 A 的 43 个词逐项相同（见 search.c 顶部 STOP_WORDS）。
 */

#ifndef SEARCH_H
#define SEARCH_H

#include "index.h"

#define MAX_QUERY_TERMS 32
#define MAX_TERM_LEN    256
#define DEFAULT_TOP_N   10

/* 把查询串切成词元，返回词元个数（0 表示空查询/全是停用词） */
int query_split(const char *query, char tokens[][MAX_TERM_LEN], int max_terms);

/*
 * 检索并排序。
 *   index   : 已建好的索引
 *   n       : 文档数（<=0 时用 index->doc_count）
 *   query   : 查询串
 *   top_n   : 最多返回几条（<=0 用 DEFAULT_TOP_N）
 * 返回按 score 降序、同分 doc_id 升序的链表；无结果返回 NULL。
 */
Result *index_search(const InvertedIndex *index, int n, const char *query, int top_n);

/* 释放一次查询返回的链表 */
void results_free(Result *results);

/* 把结果写成给人看的文本报告 */
int results_save_text(const Document *docs, int doc_count, const Result *results,
                      const char *query, int top_n, const char *path);

/* 把结果写成 CSV（rank,doc_id,filename,score,matched_terms,total_hits） */
int results_save_csv(const Document *docs, int doc_count, const Result *results,
                     const char *query, const char *path);

#endif /* SEARCH_H */