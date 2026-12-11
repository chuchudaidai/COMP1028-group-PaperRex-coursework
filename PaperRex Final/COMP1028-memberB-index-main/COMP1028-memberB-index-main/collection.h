/*
 * collection.h - 目录扫描 + 批量加载（Member B 的临时方案）
 *
 * 说明：约定清单 1.5 要求 Member A 提供 "Document docs[] + 文档总数 n"，
 * 但 A 目前只交付了单文件 load_document()，没有批量加载函数。
 * 为了让 B 能独立跑起来，这里用 A 的 load_document() 包一层目录扫描：
 *   - 只取 .txt，按文件名升序加载（doc_id = 0,1,2,... 与 A 的约定一致）
 *   - 读取失败的文件跳过，不占 doc_id（符合约定 1.4）
 * 等 A 补上 load_collection() 之后，直接替换本文件即可，B 其余代码不用动。
 */

#ifndef COLLECTION_H
#define COLLECTION_H

#include "document.h"

#define MAX_DOCS 512

/*
 * 扫描 dir 下所有 .txt，加载进 docs（容量 max_docs）。
 * 成功返回加载到的文档数，*n 同值；目录打不开返回 -1。
 */
int b_load_collection(const char *dir, Document *docs, int max_docs, int *n);

/* 只加载单个文件（方便测试） */
int b_load_single(const char *path, Document *docs, int max_docs, int *n);

#endif /* COLLECTION_H */