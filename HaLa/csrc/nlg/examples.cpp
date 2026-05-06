#include "nlg_core.h"
#include "text_generation.h"
#include "dialogue_generation.h"
#include "summarization.h"
#include "machine_translation.h"
#include "creative_writing.h"
#include <iostream>
#include <memory>

using namespace hala::nlg;

void demo_text_generation() {
    std::cout << "=== Text Generation Demo ===" << std::endl;

    // GPT生成
    auto gpt = std::make_shared<GPTGenerator>();
    gpt->load_model("models/gpt");

    std::string prompt = "Once upon a time";
    std::string completion = gpt->complete_text(prompt, 50);
    std::cout << "GPT Completion: " << completion << std::endl;

    // 生成多个变体
    auto variants = gpt->generate_variants(prompt, 3);
    std::cout << "\nVariants:" << std::endl;
    for (size_t i = 0; i < variants.size(); ++i) {
        std::cout << i + 1 << ". " << variants[i] << std::endl;
    }

    // T5生成
    auto t5 = std::make_shared<T5Generator>();
    std::string summary = t5->summarize("This is a long text that needs to be summarized.");
    std::cout << "\nT5 Summary: " << summary << std::endl;

    // 条件生成
    ConditionalGenerator cond_gen(gpt);
    std::vector<std::string> keywords = {"AI", "future", "technology"};
    std::string keyword_text = cond_gen.generate_with_keywords(keywords);
    std::cout << "\nKeyword-based: " << keyword_text << std::endl;

    // 可控生成
    ControllableGenerator ctrl_gen(gpt);
    std::string positive_text = ctrl_gen.generate_with_sentiment(
        "The product is", "positive"
    );
    std::cout << "\nPositive sentiment: " << positive_text << std::endl;
}

void demo_dialogue_generation() {
    std::cout << "\n=== Dialogue Generation Demo ===" << std::endl;

    auto gpt = std::make_shared<GPTGenerator>();

    // 闲聊对话
    ChitChatGenerator chitchat(gpt);
    std::string response1 = chitchat.generate_response("Hello! How are you?");
    std::cout << "Bot: " << response1 << std::endl;

    std::string response2 = chitchat.generate_response("What's the weather like?");
    std::cout << "Bot: " << response2 << std::endl;

    // 任务导向对话
    TaskDialogueConfig task_config;
    task_config.domain = "restaurant_booking";
    task_config.intents = {"book_table", "cancel_booking"};
    task_config.slots = {"date", "time", "num_people"};

    TaskOrientedGenerator task_gen(gpt, task_config);
    std::string task_response = task_gen.generate_response(
        "I want to book a table for 4 people"
    );
    std::cout << "\nTask Bot: " << task_response << std::endl;

    // 多轮对话
    MultiTurnDialogueManager multi_turn(gpt);
    std::string mt_response1 = multi_turn.generate_response("Tell me about AI");
    std::cout << "\nMulti-turn Bot: " << mt_response1 << std::endl;

    std::string mt_response2 = multi_turn.generate_response("What about its applications?");
    std::cout << "Multi-turn Bot: " << mt_response2 << std::endl;

    // 情感对话
    EmotionalDialogueGenerator emotional(gpt);
    std::string emotional_response = emotional.generate_response(
        "I'm feeling sad today", "empathetic"
    );
    std::cout << "\nEmotional Bot: " << emotional_response << std::endl;
}

void demo_summarization() {
    std::cout << "\n=== Summarization Demo ===" << std::endl;

    std::string long_text =
        "Artificial intelligence (AI) is intelligence demonstrated by machines, "
        "in contrast to the natural intelligence displayed by humans and animals. "
        "Leading AI textbooks define the field as the study of intelligent agents. "
        "AI research has been defined as the field of study of intelligent agents, "
        "which refers to any system that perceives its environment and takes actions "
        "that maximize its chance of achieving its goals.";

    // 抽取式摘要
    ExtractiveSummarizer extractive;
    std::string extractive_summary = extractive.summarize(long_text);
    std::cout << "Extractive Summary: " << extractive_summary << std::endl;

    std::string textrank_summary = extractive.textrank_summarize(long_text, 2);
    std::cout << "\nTextRank Summary: " << textrank_summary << std::endl;

    // 生成式摘要
    auto gpt = std::make_shared<GPTGenerator>();
    AbstractiveSummarizer abstractive(gpt);
    std::string abstractive_summary = abstractive.summarize(long_text);
    std::cout << "\nAbstractive Summary: " << abstractive_summary << std::endl;

    // 查询导向摘要
    QueryFocusedSummarizer query_focused(gpt);
    std::string query_summary = query_focused.summarize(
        long_text, "What is AI?"
    );
    std::cout << "\nQuery-focused Summary: " << query_summary << std::endl;

    // 多文档摘要
    std::vector<std::string> documents = {
        "Document 1 about AI...",
        "Document 2 about machine learning...",
        "Document 3 about deep learning..."
    };

    MultiDocumentSummarizer multi_doc(gpt);
    std::string multi_summary = multi_doc.summarize(documents);
    std::cout << "\nMulti-document Summary: " << multi_summary << std::endl;
}

void demo_machine_translation() {
    std::cout << "\n=== Machine Translation Demo ===" << std::endl;

    auto gpt = std::make_shared<GPTGenerator>();

    // 神经机器翻译
    TranslationConfig config;
    config.source_lang = "en";
    config.target_lang = "zh";

    NeuralMachineTranslation nmt(gpt, config);
    auto result = nmt.translate("Hello, how are you?");
    std::cout << "Translation: " << result.translation << std::endl;
    std::cout << "Score: " << result.score << std::endl;

    // 多语言翻译
    MultilingualTranslator multilingual(gpt);
    auto multi_result = multilingual.translate(
        "Good morning", "en", "fr"
    );
    std::cout << "\nMultilingual: " << multi_result.translation << std::endl;

    // 多目标翻译
    std::vector<std::string> target_langs = {"zh", "fr", "es", "de"};
    auto translations = multilingual.translate_to_multiple(
        "Hello world", "en", target_langs
    );

    std::cout << "\nMultiple targets:" << std::endl;
    for (const auto& [lang, trans] : translations) {
        std::cout << lang << ": " << trans << std::endl;
    }

    // 文档翻译
    DocumentTranslator doc_translator(std::make_shared<NeuralMachineTranslation>(gpt, config));
    std::string doc = "This is a document.\nIt has multiple paragraphs.\nTranslate it.";
    std::string translated_doc = doc_translator.translate_document(doc, config);
    std::cout << "\nDocument translation: " << translated_doc << std::endl;

    // 翻译质量评估
    float bleu = TranslationQualityEstimator::calculate_bleu(
        result.translation, {"你好，你好吗？"}
    );
    std::cout << "\nBLEU score: " << bleu << std::endl;
}

void demo_creative_writing() {
    std::cout << "\n=== Creative Writing Demo ===" << std::endl;

    auto gpt = std::make_shared<GPTGenerator>();

    // 故事生成
    StoryGenerator story_gen(gpt);
    StoryElement elements;
    elements.character = "a brave knight";
    elements.setting = "medieval castle";
    elements.plot = "rescue the princess";

    std::string story = story_gen.generate_story(elements);
    std::cout << "Story: " << story << std::endl;

    // 诗歌生成
    PoetryGenerator poetry_gen(gpt);
    std::string haiku = poetry_gen.generate_haiku("spring");
    std::cout << "\nHaiku:\n" << haiku << std::endl;

    std::string sonnet = poetry_gen.generate_sonnet("love");
    std::cout << "\nSonnet:\n" << sonnet << std::endl;

    // 代码生成
    CodeGenerator code_gen(gpt);
    CodeGenerationConfig code_config;
    code_config.language = "python";
    code_config.add_comments = true;

    std::string code = code_gen.generate_function(
        "Calculate fibonacci number", "python"
    );
    std::cout << "\nGenerated code:\n" << code << std::endl;

    // 数据到文本
    DataToTextGenerator data2text(gpt);
    std::unordered_map<std::string, std::string> data = {
        {"name", "John"},
        {"age", "30"},
        {"city", "New York"}
    };
    std::string description = data2text.generate_from_data(data);
    std::cout << "\nData description: " << description << std::endl;

    // 风格迁移
    StyleTransferGenerator style_transfer(gpt);
    std::string informal = "Hey, what's up?";
    std::string formal = style_transfer.formalize(informal);
    std::cout << "\nFormalized: " << formal << std::endl;

    // 创意写作助手
    CreativeWritingAssistant assistant(gpt);
    auto ideas = assistant.brainstorm_ideas("future of AI", 5);
    std::cout << "\nBrainstormed ideas:" << std::endl;
    for (size_t i = 0; i < ideas.size(); ++i) {
        std::cout << i + 1 << ". " << ideas[i] << std::endl;
    }

    auto titles = assistant.generate_titles("An article about climate change", 3);
    std::cout << "\nGenerated titles:" << std::endl;
    for (size_t i = 0; i < titles.size(); ++i) {
        std::cout << i + 1 << ". " << titles[i] << std::endl;
    }
}

void demo_evaluation() {
    std::cout << "\n=== Evaluation Demo ===" << std::endl;

    // 生成评估
    std::vector<std::string> sequences = {
        "This is the first generated text.",
        "This is another generated text.",
        "Here is a third variation."
    };

    float diversity = GenerationMetrics::calculate_diversity(sequences);
    std::cout << "Diversity score: " << diversity << std::endl;

    // 摘要评估
    std::string summary = "AI is machine intelligence.";
    std::string source = "Artificial intelligence is intelligence by machines.";

    auto summary_metrics = SummarizationEvaluator::comprehensive_evaluation(
        summary, source
    );

    std::cout << "\nSummarization metrics:" << std::endl;
    for (const auto& [metric, score] : summary_metrics) {
        std::cout << metric << ": " << score << std::endl;
    }

    // 对话评估
    auto gpt = std::make_shared<GPTGenerator>();
    ChitChatGenerator chitchat(gpt);
    DialogueContext context;

    float relevance = DialogueEvaluator::evaluate_relevance(
        "I'm doing well, thanks!", "How are you?"
    );
    std::cout << "\nRelevance score: " << relevance << std::endl;

    // 创意评估
    std::string creative_text = "The stars danced in the velvet sky.";
    float creativity = CreativityEvaluator::evaluate_creativity(creative_text);
    std::cout << "\nCreativity score: " << creativity << std::endl;
}

int main() {
    std::cout << "HaLa Natural Language Generation (NLG) Module Demo" << std::endl;
    std::cout << "==================================================\n" << std::endl;

    try {
        demo_text_generation();
        demo_dialogue_generation();
        demo_summarization();
        demo_machine_translation();
        demo_creative_writing();
        demo_evaluation();

        std::cout << "\n=== All demos completed successfully ===" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
