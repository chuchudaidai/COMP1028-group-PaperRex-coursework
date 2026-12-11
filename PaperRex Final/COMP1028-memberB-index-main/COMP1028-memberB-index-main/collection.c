/*
 * collection.c - 目录扫描与批量加载（Member B）
 *
 * 依赖 <dirent.h>：MinGW-w64 与 Linux 都有，OnlineGDB（Linux）可直接编译。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "collection.h"
#include "document.h"

#ifdef _WIN32
#include <dirent.h>
#else
#include <dirent.h>
#endif

#define PATH_MAX_LEN 1024

static int has_txt_suffix(const char *name)
{
    size_t len = strlen(name);

    if (len < 5)
        return 0;

    return (strcmp(name + len - 4, ".txt") == 0);
}

static int cmp_name(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

int b_load_single(const char *path, Document *docs, int max_docs, int *n)
{
    Document temp;

    if (path == NULL || docs == NULL || n == NULL || max_docs <= 0)
        return -1;

    memset(&temp, 0, sizeof temp);

    if (!load_document(path, 0, &temp))
        return 0;

    temp.doc_id = 0;
    docs[0]     = temp;
    *n          = 1;

    return 1;
}

int b_load_collection(const char *dir, Document *docs, int max_docs, int *n)
{
    DIR           *dp;
    struct dirent *entry;
    char         **names;
    int            name_count = 0;
    int            loaded     = 0;
    int            i;

    if (dir == NULL || docs == NULL || n == NULL || max_docs <= 0)
        return -1;

    *n = 0;

    dp = opendir(dir);

    if (dp == NULL)
        return -1;

    names = calloc((size_t)max_docs, sizeof(char *));

    if (names == NULL)
    {
        closedir(dp);
        return -1;
    }

    while ((entry = readdir(dp)) != NULL && name_count < max_docs)
    {
        if (entry->d_name[0] == '.')
            continue;

        if (!has_txt_suffix(entry->d_name))
            continue;

        names[name_count] = malloc(strlen(entry->d_name) + 1);

        if (names[name_count] == NULL)
            continue;

        strcpy(names[name_count], entry->d_name);
        name_count++;
    }

    closedir(dp);

    /* 按文件名排序，保证 doc_id 稳定可复现 */
    qsort(names, (size_t)name_count, sizeof(char *), cmp_name);

    for (i = 0; i < name_count && loaded < max_docs; i++)
    {
        char     path[PATH_MAX_LEN];
        Document temp;

        snprintf(path, sizeof path, "%s/%s", dir, names[i]);

        memset(&temp, 0, sizeof temp);

        if (!load_document(path, loaded, &temp))
        {
            printf("  [跳过] 无法读取：%s\n", path);
            continue;
        }

        docs[loaded] = temp;
        loaded++;
    }

    for (i = 0; i < name_count; i++)
        free(names[i]);

    free(names);

    *n = loaded;

    return loaded;
}