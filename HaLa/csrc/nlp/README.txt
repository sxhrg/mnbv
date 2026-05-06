/**
 * HaLa NLP Module - README
 *
 * 模块概述
 * ========
 * HaLa NLP模块提供文本处理、自然语言处理、知识工程和文献计算能力。
 *
 * 目录结构
 * ========
 * nlp/
 * ├── text/              文本基础处理
 * │   ├── encoding.c     编码检测与转换
 * │   └── tokenizer.c    分词器
 * ├── semantic/          语义处理
 * │   └── similarity.c   文本相似度
 * ├── retrieval/         信息检索
 * │   └── bm25.c        BM25排序算法
 * └── knowledge/         知识处理
 *     └── knowledge_graph.c  知识图谱
 *
 * 核心功能
 * ========
 *
 * 1. 文本基础 (text/)
 *    - 编码检测: UTF-8/UTF-16/GBK/GB2312/Big5等
 *    - 编码转换: 多种编码格式互转
 *    - 分词: 空格分词、词分词、句子分词
 *    - 中文分词: 简单字符级分词（待扩展为Jieba/HMM）
 *
 * 2. 语义处理 (semantic/)
 *    - 余弦相似度: 向量相似度计算
 *    - Jaccard相似度: 集合相似度
 *    - 编辑距离: Levenshtein距离
 *    - Jaro-Winkler: 字符串相似度
 *
 * 3. 信息检索 (retrieval/)
 *    - BM25: 文档排序算法
 *    - 文档索引: 添加和管理文档
 *    - 查询处理: 关键词搜索和排序
 *
 * 4. 知识处理 (knowledge/)
 *    - 实体管理: 添加和查询实体
 *    - 三元组存储: subject-relation-object
 *    - 图查询: 基于实体和关系的查询
 *
 * 使用示例
 * ========
 *
 * 编码检测:
 *   hala_text_encoding_t encoding;
 *   float confidence;
 *   hala_encoding_detect(data, len, &encoding, &confidence);
 *
 * 分词:
 *   hala_tokenizer_t* tokenizer;
 *   hala_tokenizer_create(HALA_TOKENIZER_WORD, NULL, &tokenizer, ctx);
 *   hala_token_t* tokens;
 *   size_t count;
 *   hala_tokenize(tokenizer, text, len, &tokens, &count, ctx);
 *
 * 文本相似度:
 *   float score;
 *   hala_text_similarity(text1, len1, text2, len2,
 *                        HALA_SIM_LEVENSHTEIN, &score, ctx);
 *
 * BM25搜索:
 *   hala_bm25_index_t* index;
 *   hala_bm25_index_create(NULL, &index, ctx);
 *   hala_bm25_add_document(index, doc_id, text, len, ctx);
 *   hala_search_result_t* results;
 *   size_t count;
 *   hala_bm25_search(index, query, query_len, 10, &results, &count, ctx);
 *
 * 知识图谱:
 *   hala_knowledge_graph_t* kg;
 *   hala_knowledge_graph_create(&kg, ctx);
 *   hala_kg_add_entity(kg, &entity, ctx);
 *   hala_kg_add_triple(kg, &triple, ctx);
 *   hala_kg_query(kg, entity_id, "relation", &results, &count, ctx);
 *
 * 待实现功能
 * ==========
 * - 词性标注 (POS tagging)
 * - 命名实体识别 (NER)
 * - 依存句法分析
 * - 词向量加载 (Word2Vec/GloVe)
 * - 关键词提取 (TF-IDF/TextRank)
 * - 文本摘要
 * - 情感分析
 * - 倒排索引
 * - TF-IDF模型
 * - 向量检索 (HNSW/IVF)
 * - 关系抽取
 * - 引文解析
 *
 * 依赖
 * ====
 * - hala_runtime.h: 统一运行时和错误模型
 * - hala_container.h: 容器数据结构
 * - hala_memory.h: 内存管理
 * - hala_text.h: 文本基础设施
 *
 * 编译
 * ====
 * 使用CMake构建:
 *   cd csrc/nlp
 *   mkdir build && cd build
 *   cmake ..
 *   make
 *
 * 或集成到主项目:
 *   在主CMakeLists.txt中添加:
 *   add_subdirectory(nlp)
 *
 * 设计原则
 * ========
 * 1. 使用C11实现核心算法，保证性能
 * 2. 支持多语言文本处理（中文、英文等）
 * 3. 统一错误处理和上下文管理
 * 4. 模块化设计，便于扩展
 * 5. 与ML模块集成，支持深度学习模型
 *
 * 性能优化
 * ========
 * - 使用内存池减少分配开销
 * - SIMD加速向量计算
 * - 多线程并行处理
 * - 缓存友好的数据结构
 *
 * 文档参考
 * ========
 * - HaLa-PLAN-24: 文本、NLP、知识工程与科学文献计算开发文档
 * - HaLa-PLAN-02: 共享算法库文档
 * - HaLa-PLAN-01: 总开发文档
 */
