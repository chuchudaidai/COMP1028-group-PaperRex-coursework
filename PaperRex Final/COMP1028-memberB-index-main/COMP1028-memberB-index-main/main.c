/*
 * main.c - COMP1028 文档检索系统：Member B 的独立可运行版本
 *
 * 只依赖 Member A 的 document.h（Document + load_document/free_document），
 * 加上 B 自己的 index / search / collection 三个模块。
 *
 * 菜单：1 加载文档集  2 建索引  3 统计  4 检索  5 查看文档
 *       6 保存报告    7 索引存/取  0 退出
 *
 * 编译（MinGW / Linux 均可）：
 *   gcc -std=c11 -Wall -Wextra -O2 main.c index.c search.c collection.c \
 *       third_party/document.c -o search -lm
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "document.h"
#include "index.h"
#include "search.h"
#include "collection.h"

#define MAX_LINE 512

static Document       docs[MAX_DOCS];
static int            doc_count = 0;
static InvertedIndex *index     = NULL;
static Result        *last_results = NULL;
static char           last_query[MAX_LINE] = "";
static int            last_top_n = DEFAULT_TOP_N;

/* ---------------------------------------------------------------- input */

/* 返回 1 读到一行，0 表示输入结束（EOF），用于非交互运行时不至于死循环 */
static int read_line(const char *prompt, char *buffer, size_t size)
{
    char *newline;

    printf("%s", prompt);
    fflush(stdout);

    if (fgets(buffer, (int)size, stdin) == NULL)
    {
        buffer[0] = '\0';
        return 0;
    }

    newline = strchr(buffer, '\n');

    if (newline != NULL)
        *newline = '\0';

    return 1;
}

static int read_int(const char *prompt, int fallback)
{
    char buffer[MAX_LINE];
    char *end = NULL;
    long value;

    read_line(prompt, buffer, sizeof buffer);

    if (buffer[0] == '\0')
        return fallback;

    value = strtol(buffer, &end, 10);

    if (end == buffer)
        return fallback;

    while (end != NULL && *end != '\0' && isspace((unsigned char)*end))
        end++;

    if (end != NULL && *end != '\0')
        return fallback;

    return (int)value;
}

/* ---------------------------------------------------------------- state */

static void clear_results(void)
{
    results_free(last_results);
    last_results = NULL;
    last_query[0] = '\0';
}

static void clear_collection(void)
{
    int i;

    for (i = 0; i < doc_count; i++)
        free_document(&docs[i]);

    doc_count = 0;
}

static void clear_index(void)
{
    if (index != NULL)
    {
        index_free(index);
        index = NULL;
    }
}

/* ---------------------------------------------------------------- menus */

static void menu_load(void)
{
    char path[MAX_LINE];
    int  loaded;

    read_line("Collection folder [documents]: ", path, sizeof path);

    if (path[0] == '\0')
        strcpy(path, "documents");

    clear_results();
    clear_collection();
    clear_index();

    loaded = b_load_collection(path, docs, MAX_DOCS, &doc_count);

    if (loaded < 0)
    {
        printf("  [错误] 打不开目录：%s\n", path);
        doc_count = 0;
        return;
    }

    if (loaded == 0)
    {
        printf("  [提示] 目录里没有可读的 .txt 文件：%s\n", path);
        return;
    }

    printf("  [完成] 已加载 %d 篇文档（doc_id 从 0 开始，按文件名升序）。\n", loaded);
}

static void menu_build(void)
{
    if (doc_count == 0)
    {
        printf("  [提示] 请先加载文档集（菜单 1）。\n");
        return;
    }

    clear_index();
    index = index_build(docs, doc_count);

    if (index == NULL)
    {
        printf("  [错误] 建索引失败（内存不足或输入为空）。\n");
        return;
    }

    printf("  [完成] 索引建立：%d 个唯一词，%d 条 posting，读取词元 %d 个。\n",
           index->term_count, index->posting_count, index->total_tokens);
}

static void menu_stats(void)
{
    if (index == NULL)
    {
        printf("  [提示] 索引尚未建立（菜单 2）。\n");
        return;
    }

    index_print_stats(index, docs);

    if (doc_count > 0)
    {
        int i;

        printf("\n  --- 每篇文档 ---\n");
        printf("  %-6s %-10s %-10s %s\n", "doc_id", "terms", "unique", "filename");

        for (i = 0; i < doc_count; i++)
            printf("  %-6d %-10d %-10d %s\n",
                   docs[i].doc_id, docs[i].term_count,
                   docs[i].unique_term_count, docs[i].filename);
    }
}

static void print_results(const char *query)
{
    const Result *r;
    int           rank = 0;

    if (last_results == NULL)
    {
        printf("  [结果] 没有匹配的文档（查询：%s）。\n", query);
        return;
    }

    printf("\n  %-4s %-6s %-10s %-8s %-6s %s\n",
           "rank", "doc_id", "score", "matched", "hits", "filename");
    printf("  ------------------------------------------------------------\n");

    for (r = last_results; r != NULL; r = r->next)
    {
        rank++;
        printf("  %-4d %-6d %-10.4f %-8d %-6d %s\n",
               rank, r->doc_id, r->score, r->matched_terms, r->total_hits,
               (r->doc_id >= 0 && r->doc_id < doc_count)
                   ? docs[r->doc_id].filename : "(unknown)");
    }

    printf("  ------------------------------------------------------------\n");
    printf("  共 %d 条结果（Top-%d）。\n", rank, last_top_n);
}

static void menu_search(void)
{
    char query[MAX_LINE];
    int  top_n;

    if (index == NULL)
    {
        printf("  [提示] 请先建索引（菜单 2）。\n");
        return;
    }

    read_line("Query: ", query, sizeof query);

    if (query[0] == '\0')
    {
        printf("  [提示] 查询不能为空。\n");
        return;
    }

    top_n = read_int("Top-N [10]: ", DEFAULT_TOP_N);

    if (top_n <= 0)
    {
        printf("  [提示] Top-N 必须是正整数，已改用 10。\n");
        top_n = DEFAULT_TOP_N;
    }

    clear_results();
    last_results = index_search(index, doc_count, query, top_n);
    last_top_n   = top_n;

    snprintf(last_query, sizeof last_query, "%s", query);

    print_results(query);
}

static void menu_view(void)
{
    int id;
    int i;
    int limit;

    if (doc_count == 0)
    {
        printf("  [提示] 请先加载文档集（菜单 1）。\n");
        return;
    }

    id = read_int("doc_id: ", -1);

    if (id < 0 || id >= doc_count)
    {
        printf("  [提示] doc_id 必须在 0..%d 之间。\n", doc_count - 1);
        return;
    }

    printf("\n  doc_id   : %d\n", docs[id].doc_id);
    printf("  filename : %s\n", docs[id].filename);
    printf("  terms    : %d（unique %d）\n",
           docs[id].term_count, docs[id].unique_term_count);

    limit = docs[id].term_count;

    if (limit > 60)
        limit = 60;

    printf("  tokens   :");

    for (i = 0; i < limit; i++)
        printf(" %s", docs[id].terms[i]);

    if (docs[id].term_count > limit)
        printf(" ...");

    printf("\n");
}

static void menu_save(void)
{
    if (last_results == NULL)
    {
        printf("  [提示] 还没有可保存的检索结果，请先执行菜单 4。\n");
        return;
    }

    results_save_text(docs, doc_count, last_results, last_query, last_top_n,
                      "report.txt");
    results_save_csv(docs, doc_count, last_results, last_query, "report.csv");
}

static void menu_index_io(void)
{
    int choice;

    printf("  1 保存索引到文件   2 从文件读取索引   0 返回\n");
    choice = read_int("  选择: ", 0);

    if (choice == 1)
    {
        if (index == NULL)
        {
            printf("  [提示] 索引尚未建立。\n");
            return;
        }

        index_save(index, "index.txt");
    }
    else if (choice == 2)
    {
        InvertedIndex *loaded = index_load("index.txt");

        if (loaded == NULL)
            return;

        clear_index();
        index = loaded;

        printf("  [完成] 已载入索引：%d 个唯一词，%d 条 posting。\n",
               index->term_count, index->posting_count);
    }
}

/* ---------------------------------------------------------------- main */

int main(void)
{
    int running = 1;

    printf("============================================================\n");
    printf(" COMP1028 - Document Search and Information Retrieval System\n");
    printf(" Member B module: inverted index + ranking search\n");
    printf("============================================================\n");

    while (running)
    {
        char line[MAX_LINE];
        int  choice;

        printf("\n--- MENU -----------------------------------------------\n");
        printf("  1. Load Collection\n");
        printf("  2. Build Index\n");
        printf("  3. Show Statistics\n");
        printf("  4. Search\n");
        printf("  5. View Document\n");
        printf("  6. Save Results (report.txt / report.csv)\n");
        printf("  7. Save / Load Index\n");
        printf("  0. Exit\n");
        printf("--------------------------------------------------------\n");

        if (!read_line("Choice: ", line, sizeof line))
            break;

        if (line[0] == '\0')
            continue;

        choice = atoi(line);

        switch (choice)
        {
        case 1: menu_load();  break;
        case 2: menu_build(); break;
        case 3: menu_stats(); break;
        case 4: menu_search(); break;
        case 5: menu_view();  break;
        case 6: menu_save();  break;
        case 7: menu_index_io(); break;
        case 0:
            running = 0;
            break;
        default:
            printf("  [提示] 无效选项：%s（请输入 0-7）。\n", line);
            break;
        }
    }

    clear_results();
    clear_index();
    clear_collection();

    printf("\nBye.\n");

    return 0;
}