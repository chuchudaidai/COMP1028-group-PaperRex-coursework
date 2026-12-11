# COMP1028 Coursework — Member B 交付说明

> 文档检索与信息检索系统（C 语言）中 **Member B** 的部分：停止词后处理 → 倒排索引 → 查询匹配 → TF-IDF 打分排序 → 结果导出。
> 本包 **只依赖 Member A 的 `document.h`**（`Document` 结构 + `load_document()` / `free_document()`），可以独立编译运行，也可以直接被 Member C 的菜单调用。

---

## 1. 文件清单

| 文件 | 作用 |
| --- | --- |
| `index.h` / `index.c` | 倒排索引：哈希表（链地址法）+ posting 链表、df/cf 统计、索引存取 |
| `search.h` / `search.c` | 查询归一化、倒排表匹配、TF-IDF 打分、降序排序、Top-N、报告导出 |
| `collection.h` / `collection.c` | 目录扫描批量加载（A 暂无 `load_collection`，这里兜底） |
| `main.c` | B 的独立菜单程序（加载 / 建索引 / 统计 / 检索 / 查看 / 导出 / 索引存取） |
| `third_party/document.h` / `.c` | Member A 的原文件，**只把双扩展名改回单扩展名，内容一字未改** |
| `tests/test_b.c` | 41 项 assert 自测（建索引、打分、排序、持久化、边界情况） |
| `tests/bench.c` | 计时对比：倒排索引检索 vs 线性扫描整个集合 |
| `documents/doc01..06.txt` | 6 篇样例语料（能源 / 交通 / 索引 / C 语言主题） |
| `Makefile` | `make` / `make test` / `make bench` / `make run` / `make clean` |

`third_party/` 下的两个文件是 A 的代码，**不要在这个目录里改**，方便最后合并时直接覆盖回 A 的最新版本。

---

## 2. 编译与运行

Windows（MinGW-w64 的 gcc）：

```bat
gcc -std=c11 -Wall -Wextra -O2 -I. -Ithird_party main.c index.c search.c collection.c third_party\document.c -o search_b.exe -lm
search_b.exe
```

Linux / macOS / 机房机器：

```sh
make          # 生成 search_b
make test     # 编译并跑 41 项自测
make bench    # 编译并跑计时对比
./search_b
```

**本机验证情况**：gcc 用 clang 22（`-std=c11 -Wall -Wextra -O2`）编译，**零警告零错误**；41 项自测全 PASS；菜单程序端到端跑通（加载 6 篇 → 建索引 → 统计 → 检索 → 导出 → 索引存取）。

> 如果你的机器上 `gcc` 不在 PATH 里，把命令里的 `gcc` 换成 `clang`，或直接用 VS Code 的 C/C++ 插件按上面的命令行参数编译，源码里没有依赖任何编译器扩展。

---

## 3. 菜单用法

```
1. Load Collection   输入目录（默认 documents），加载该目录下所有 .txt，按文件名升序分配 doc_id（0 开始）
2. Build Index       由已加载的文档建倒排索引，打印词表大小 / posting 条数 / 读取词元数
3. Show Statistics   集合统计 + 索引统计（df、装载因子、最高频词 Top 10、每篇文档词数）
4. Search            输入查询串和 Top-N，打印 rank / doc_id / score / 命中词数 / 总频次 / 文件名
5. View Document     按 doc_id 打印原始词元
6. Save Results      把"上一次"查询结果写成 report.txt 和 report.csv
7. Save / Load Index 把索引存成文本文件 index.txt，或从文件读回来（不用重新建索引）
0. Exit
```

检索结果会保留在内存里，所以「6. Save Results」导出的是最近一次查询；没查过就导出会提示先检索。输入流结束（EOF / 管道喂数据）时菜单会正常退出，不会死循环。

样例（`documents/` 已附 6 篇）：

```
Choice: 4
Query: renewable energy
Top-N [10]: 5
  rank doc_id score      matched  hits   filename
  ------------------------------------------------------------
  1    1      7.9672     2        4      documents/doc02.txt
  2    0      6.6672     2        3      documents/doc01.txt
```

---

## 4. 算法与实现要点

**索引结构**：哈希表（初始 1024 桶，装载因子超过 2 就翻倍重散列）+ 每个桶一条链；每个词条挂一条 posting 单链表，`(doc_id, tf)` 按 doc_id 升序**尾插**，建索引 O(总词元数)，不需要事后排序。

**打分公式**（写在 `search.c` 文件头，程序输出的报告里也会打印一遍）：

$$\text{idf}(t) = \log_2\frac{N+1}{df(t)+1} + 1,\qquad w(t,d) = 1 + \log_2 tf(t,d)$$

$$\text{score}(d) = \sum_{t \in Q \cap d} w(t,d)\cdot \text{idf}(t)$$

- `N` 为文档数，`df` 为包含该词的文档数，`tf` 为该词在文档中的出现次数；
- `idf` 用 `+1` 平滑，避免 `df = N` 时权重变 0，也避免单文档集合时分母为 0；
- 只对**命中的查询词**累加，查询词在文档里没出现就不贡献分数；
- 排序：score 降序；**分数完全相同时按 doc_id 升序**兜底，保证同一查询每次都输出同样的顺序（可复现，演示录屏时不会"两次结果不一样"）。

**复杂度**：建索引 O(T)（T 为全集合词元数，期望）；单次查询 O(Q + Σ df(t) + M log M)，Q 为查询词数、M 为命中文档数。对比"每次查询都线性扫描整个集合"的 O(Q·T)，索引把 T 换成了 df。

**查询归一化**：逐字符扫描，`isalpha` 的字符转小写累积，其余字符（标点、数字、空白、撇号）一律当分隔符——**与 A 的 `document.c` 逐字符一致**，停用词表也是照抄 A 的 43 个词。所以 B 这边查 `Renewable, energy!` 与 `renewable energy` 结果相同。

**持久化**：文本格式，第一行 `HACKINDEX 1` 做版本号，之后是 `doc_count / total_tokens / term_count`，再接每个词条的 `term df cf doc:tf doc:tf ...`。读回来用同样的哈希表重建，posting 顺序不变，所以打分结果与建索引时完全一致（自测里有一条专门验证这个）。

---

## 5. 实测数据（`make bench`）

语料在内存里按固定随机种子生成：200 篇文档 × 500 词元，词表 2000 词；2000 个查询，两种方法各跑一遍，全部命中结果数一致（都是 20000 条 top-10 结果）：

| 方法 | 总耗时 | 平均每次查询 | 加速比 |
| --- | --- | --- | --- |
| 倒排索引 | 6 ms | 0.003 ms | — |
| 线性扫描整个集合 | 856 ms | 0.428 ms | **约 143×** |

建索引本身只要 5 ms（200 篇、10 万词元）。`clock()` 分辨率约 1 ms，单次查询的绝对值仅供参考，量级和加速比是稳定的；把语料放大到 2000 篇这个差距还会继续拉大，因为线性扫描随文档数线性增长，索引只随 df 增长。

---

## 6. 与 Member A / C 的接口

**B 用到 A 的部分**（`document.h`）：

```c
#define MAX_FILENAME 256
typedef struct {
    int   doc_id;
    char  filename[MAX_FILENAME];
    char **terms;
    int   term_count;
    int   unique_term_count;
} Document;

int  load_document(const char *path, int doc_id, Document *out);
void free_document(Document *doc);
```

B **只读** `Document`，不修改、不释放它的内存；`terms` 里的字符串由 A 负责释放。

**B 提供给 C 的接口**：

```c
/* index.h */
InvertedIndex *index_build(const Document *docs, int n);          /* 建索引，失败返回 NULL */
IndexEntry    *index_find(const InvertedIndex *index, const char *term);
void           index_free(InvertedIndex *index);
void           index_print_stats(const InvertedIndex *index, const Document *docs);
int            index_save(const InvertedIndex *index, const char *path);   /* 成功返回 1 */
InvertedIndex *index_load(const char *path);

/* search.h */
Result *index_search(const InvertedIndex *idx, int n, const char *query, int top_n);
void    results_free(Result *results);
int     results_save_text(const Document *docs, int n, const Result *r, const char *query, int top_n, const char *path);
int     results_save_csv (const Document *docs, int n, const Result *r, const char *query, const char *path);

/* collection.h（A 补上 load_collection 后可整体替换） */
int b_load_collection(const char *dir, Document *docs, int max_docs, int *n);
```

`Result` 是链表节点：`doc_id / score / matched_terms / total_hits / next`，已经按顺序排好，C 直接从头遍历打印即可，不需要再排序。

C 做菜单时最典型的调用顺序：

```c
b_load_collection("documents", docs, MAX_DOCS, &n);
InvertedIndex *idx = index_build(docs, n);
Result *r = index_search(idx, n, "solar panel", 10);
results_save_text(docs, n, r, "solar panel", 10, "report.txt");
results_free(r);
index_free(idx);
```

---

## 7. 与《三方接口约定清单》的差异（需要 C 知道的两点）

1. **`index_build` 返回 `InvertedIndex *`，不是 `IndexEntry *`**。清单 2.2 里写的是"返回倒排表头指针"，但完整索引还需要桶数组、词表大小、文档数等状态，塞进 `IndexEntry` 不方便。C 只需要把返回的指针存起来、用完 `index_free`，不关心内部结构；如果 C 已经按 `IndexEntry *` 写了变量声明，改成 `InvertedIndex *` 即可。
2. **`results_save_text` / `results_save_csv` 的签名**多了 `doc_count` 和 `top_n` 两个参数——导出报告要写文件名和 "Top-N" 标题，需要文档数组。C 的菜单里若已有一份"保存报告"的实现，可以直接用 B 的，也可以保留自己的，两套不冲突（B 的这两个函数只读数据，不碰全局状态）。

另外 A 目前没有批量加载函数，所以 B 自带 `collection.c`；A 补上 `load_collection()` 之后，把 `main.c` 里的 `b_load_collection(...)` 换成 A 的即可，`index` / `search` 一行都不用改。

---

## 8. 已知限制（说实话，不藏）

- **词元必须已经是"小写纯字母"**。B 信任 A 的 `load_document()` 已经做完归一化和停用词过滤，`index_build` 拿到什么就存什么、不再二次清洗。如果哪篇文档的词元里带数字（`2024`）或符号，查询侧归一化会把它们当分隔符丢掉，这类词永远匹配不到。样例语料里已经避开这种情况。
- **停用词表是"镜像"的**。A 的 `STOP_WORDS` 是 `static`，B 拿不到，只能在 `search.c` 里照抄一份。两边任何一方改词表，必须同步改另一边，否则查询和建索引的规则会不一致。
- **单篇文档的词元数、文档数都有上限**：`MAX_DOCS 512`、查询词最多 32 个、单词最长 255 字符（与 A 的 `MAX_FILENAME` 无关，是 `MAX_TERM_LEN`）。超出部分会被静默丢弃，不会崩，但也不会有结果。要支持更大的集合，改 `collection.h` 的 `MAX_DOCS` 并在 `main.c` 里改成动态分配即可。
- **索引是整份重建的**，不支持增量插入单篇文档（作业要求里没有这一项，但报告里可以作为 "future work" 提一句）。
- 同分时按 doc_id 升序——这是**确定性**要求，不是"更好的结果"，别在报告里说成相关度优化。

---

## 9. 测试覆盖（`tests/test_b.c`，41 项）

建索引（空输入、单文档、重复词 tf 累加、df/cf 正确、posting 升序）→ 查询（大小写、标点、多词、停用词、空查询、不存在的词、超长词）→ 打分（公式手算对照、同分 tie-break、Top-N 截断）→ 持久化（存-读-再查结果一致、坏文件返回 NULL）→ 内存（重复建索引、重复 free 不崩）。

跑法：

```sh
make test        # 或者 gcc -std=c11 -Wall -Wextra -O2 -I. -Ithird_party tests\test_b.c index.c search.c collection.c third_party\document.c -o test_b.exe -lm && test_b.exe
```