/**
 * HaLa NLP - Example Usage
 *
 * 演示如何使用扩展的NLP功能
 */

#include "pretrained/bert.h"
#include "pretrained/gpt.h"
#include "pretrained/t5_electra.h"
#include "advanced/ner.h"
#include "advanced/extraction.h"
#include "generation/text_generation.h"
#include "dialogue/dialogue_system.h"
#include "classification/text_classification.h"
#include "retrieval/information_retrieval.h"

#include <iostream>
#include <vector>
#include <string>

using namespace hala::nlp;

// 示例1: BERT文本分类
void example_bert_classification() {
    std::cout << "=== BERT Text Classification ===" << std::endl;

    // 创建BERT配置
    BertConfig config;
    config.hidden_size = 768;
    config.num_hidden_layers = 12;
    config.num_attention_heads = 12;

    // 创建分类模型
    int num_labels = 3;  // 例如：正面、中性、负面
    BertForSequenceClassification model(config, num_labels);

    // 加载预训练模型
    model.load_pretrained("models/bert-base-uncased");

    // 准备输入
    std::vector<int> input_ids = {101, 2023, 2003, 2307, 102};  // [CLS] this is good [SEP]

    // 预测
    int predicted_label = model.predict(input_ids);
    std::cout << "Predicted label: " << predicted_label << std::endl;
}

// 示例2: GPT文本生成
void example_gpt_generation() {
    std::cout << "\n=== GPT Text Generation ===" << std::endl;

    // 创建GPT配置
    GPTConfig config;
    config.hidden_size = 768;
    config.num_hidden_layers = 12;

    // 创建GPT模型
    GPTModel model(config);
    model.load_pretrained("models/gpt2");

    // 生成文本
    std::vector<int> prompt = {464, 2068, 318};  // "The cat is"
    auto generated = model.generate(
        prompt,
        50,      // max_length
        1.0f,    // temperature
        50,      // top_k
        0.9f     // top_p
    );

    std::cout << "Generated " << generated.size() << " tokens" << std::endl;
}

// 示例3: 命名实体识别
void example_ner() {
    std::cout << "\n=== Named Entity Recognition ===" << std::endl;

    // 创建NER模型
    BERTNERModel ner("models/bert-base-uncased", 9);  // 9个实体标签
    ner.load_model("models/ner_model.bin");

    // 识别实体
    std::string text = "Apple Inc. is located in Cupertino, California.";
    auto entities = ner.recognize(text);

    std::cout << "Found " << entities.size() << " entities:" << std::endl;
    for (const auto& entity : entities) {
        std::cout << "  - " << entity.text << " (" << entity.type_string()
                  << ", confidence: " << entity.confidence << ")" << std::endl;
    }
}

// 示例4: 关系抽取
void example_relation_extraction() {
    std::cout << "\n=== Relation Extraction ===" << std::endl;

    // 创建关系抽取模型
    NeuralRelationExtraction extractor(10);  // 10种关系类型
    extractor.load_model("models/relation_extraction.bin");

    // 准备实体
    std::vector<Entity> entities = {
        {"Apple Inc.", EntityType::ORGANIZATION, 0, 10, 0.95f},
        {"Cupertino", EntityType::LOCATION, 25, 35, 0.90f}
    };

    // 抽取关系
    std::string text = "Apple Inc. is located in Cupertino, California.";
    auto relations = extractor.extract(text, entities);

    std::cout << "Found " << relations.size() << " relations:" << std::endl;
    for (const auto& rel : relations) {
        std::cout << "  - " << rel.to_string() << std::endl;
    }
}

// 示例5: 文本摘要
void example_summarization() {
    std::cout << "\n=== Text Summarization ===" << std::endl;

    // 创建摘要模型
    TextSummarization summarizer(SummarizationType::ABSTRACTIVE);
    summarizer.load_model("models/summarization_model.bin");

    // 长文本
    std::string long_text =
        "Natural language processing (NLP) is a subfield of linguistics, "
        "computer science, and artificial intelligence concerned with the "
        "interactions between computers and human language. It involves "
        "programming computers to process and analyze large amounts of "
        "natural language data.";

    // 生成摘要
    std::string summary = summarizer.summarize(long_text, 50);
    std::cout << "Summary: " << summary << std::endl;
}

// 示例6: 机器翻译
void example_translation() {
    std::cout << "\n=== Machine Translation ===" << std::endl;

    // 创建翻译模型
    TranslationDirection direction{"en", "zh"};
    MachineTranslation translator(direction);
    translator.load_model("models/translation_en_zh.bin");
    translator.set_beam_size(5);

    // 翻译
    std::string english_text = "Hello, how are you?";
    std::string chinese_text = translator.translate(english_text);
    std::cout << "Translation: " << chinese_text << std::endl;
}

// 示例7: 对话系统
void example_dialogue_system() {
    std::cout << "\n=== Dialogue System ===" << std::endl;

    // 创建对话系统
    DialogueSystem dialogue;
    dialogue.load_models("models/dialogue/");
    dialogue.set_domain("flight_booking");

    // 模拟对话
    std::vector<std::string> user_inputs = {
        "I want to book a flight",
        "From New York to London",
        "Next Monday"
    };

    for (const auto& input : user_inputs) {
        std::cout << "User: " << input << std::endl;
        std::string response = dialogue.process(input);
        std::cout << "System: " << response << std::endl;
    }
}

// 示例8: 情感分析
void example_sentiment_analysis() {
    std::cout << "\n=== Sentiment Analysis ===" << std::endl;

    // 创建情感分析器
    SentimentAnalyzer analyzer;
    analyzer.load_model("models/sentiment_model.bin");
    analyzer.load_lexicon("data/sentiment_lexicon.txt");

    // 分析情感
    std::vector<std::string> texts = {
        "This product is amazing!",
        "I'm very disappointed with the service.",
        "It's okay, nothing special."
    };

    for (const auto& text : texts) {
        auto result = analyzer.analyze(text);
        std::cout << "Text: " << text << std::endl;
        std::cout << "Sentiment: " << result.to_string()
                  << " (confidence: " << result.confidence << ")" << std::endl;
    }
}

// 示例9: 语义搜索
void example_semantic_search() {
    std::cout << "\n=== Semantic Search ===" << std::endl;

    // 创建语义搜索
    SemanticSearch search(768, VectorIndexType::HNSW);

    // 添加文档（实际应用中需要计算embedding）
    std::vector<float> dummy_embedding(768, 0.1f);
    search.add_document("doc1", "Machine learning is a subset of AI", dummy_embedding);
    search.add_document("doc2", "Deep learning uses neural networks", dummy_embedding);
    search.add_document("doc3", "Natural language processing handles text", dummy_embedding);

    // 构建索引
    search.build_index();

    // 搜索
    std::string query = "What is AI?";
    auto results = search.search(query, dummy_embedding, 3);

    std::cout << "Search results for: " << query << std::endl;
    for (const auto& [doc_id, score] : results) {
        std::cout << "  - " << doc_id << " (score: " << score << ")" << std::endl;
    }
}

// 示例10: 文本聚类
void example_text_clustering() {
    std::cout << "\n=== Text Clustering ===" << std::endl;

    // 创建聚类器
    TextClusterer clusterer(ClusteringAlgorithm::KMEANS, 3);

    // 准备文本
    std::vector<std::string> texts = {
        "Machine learning is great",
        "I love deep learning",
        "The weather is nice today",
        "It's sunny outside",
        "Neural networks are powerful",
        "Beautiful day for a walk"
    };

    // 聚类
    auto clusters = clusterer.cluster(texts);

    std::cout << "Found " << clusters.size() << " clusters:" << std::endl;
    for (const auto& cluster : clusters) {
        std::cout << "Cluster " << cluster.id << ": "
                  << cluster.document_ids.size() << " documents" << std::endl;
        std::cout << "  Keywords: ";
        for (const auto& keyword : cluster.top_keywords) {
            std::cout << keyword << " ";
        }
        std::cout << std::endl;
    }
}

// 主函数
int main() {
    std::cout << "HaLa NLP Extended Module - Examples\n" << std::endl;

    try {
        // 运行示例
        example_bert_classification();
        example_gpt_generation();
        example_ner();
        example_relation_extraction();
        example_summarization();
        example_translation();
        example_dialogue_system();
        example_sentiment_analysis();
        example_semantic_search();
        example_text_clustering();

        std::cout << "\nAll examples completed successfully!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
