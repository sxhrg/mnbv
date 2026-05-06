#include "../data_augmentation.hpp"
#include <iostream>

using namespace hala::data_augmentation;

int main() {
    std::cout << "=== HaLa Data Augmentation Library - Text Example ===" << std::endl;
    std::cout << std::endl;

    // Create sample text
    TextData text("The quick brown fox jumps over the lazy dog");
    std::cout << "Original text: " << text.raw_text << std::endl;
    std::cout << std::endl;

    // Create synonym dictionary
    std::map<std::string, std::vector<std::string>> synonym_dict = {
        {"quick", {"fast", "rapid", "swift"}},
        {"brown", {"tan", "chocolate"}},
        {"lazy", {"idle", "sluggish", "inactive"}},
        {"jumps", {"leaps", "hops", "bounds"}}
    };

    // Word pool for insertion
    std::vector<std::string> word_pool = {
        "very", "really", "quite", "extremely", "incredibly"
    };

    // Example 1: Synonym replacement
    std::cout << "--- Example 1: Synonym Replacement ---" << std::endl;

    SynonymReplacement syn_replace(2, synonym_dict);
    syn_replace.set_seed(42);

    for (int i = 0; i < 3; ++i) {
        auto result = syn_replace.apply(text);
        std::cout << "  Result " << (i + 1) << ": " << result.raw_text << std::endl;
    }

    std::cout << std::endl;

    // Example 2: Random insertion
    std::cout << "--- Example 2: Random Insertion ---" << std::endl;

    RandomInsertion insertion(2, word_pool);
    insertion.set_seed(42);

    for (int i = 0; i < 3; ++i) {
        auto result = insertion.apply(text);
        std::cout << "  Result " << (i + 1) << ": " << result.raw_text << std::endl;
    }

    std::cout << std::endl;

    // Example 3: Random deletion
    std::cout << "--- Example 3: Random Deletion ---" << std::endl;

    RandomDeletion deletion(0.2f);
    deletion.set_seed(42);

    for (int i = 0; i < 3; ++i) {
        auto result = deletion.apply(text);
        std::cout << "  Result " << (i + 1) << ": " << result.raw_text << std::endl;
    }

    std::cout << std::endl;

    // Example 4: Random swap
    std::cout << "--- Example 4: Random Swap ---" << std::endl;

    RandomSwap swap(2);
    swap.set_seed(42);

    for (int i = 0; i < 3; ++i) {
        auto result = swap.apply(text);
        std::cout << "  Result " << (i + 1) << ": " << result.raw_text << std::endl;
    }

    std::cout << std::endl;

    // Example 5: EDA (Easy Data Augmentation)
    std::cout << "--- Example 5: EDA (Easy Data Augmentation) ---" << std::endl;

    EDA eda(0.1f, synonym_dict, word_pool);
    eda.set_seed(42);

    for (int i = 0; i < 5; ++i) {
        auto result = eda.apply(text);
        std::cout << "  Result " << (i + 1) << ": " << result.raw_text << std::endl;
    }

    std::cout << std::endl;

    // Example 6: Context augmentation
    std::cout << "--- Example 6: Context Augmentation (Masking) ---" << std::endl;

    ContextAugmentation context(0.15f);
    context.set_seed(42);

    for (int i = 0; i < 3; ++i) {
        auto result = context.apply(text);
        std::cout << "  Result " << (i + 1) << ": " << result.raw_text << std::endl;
    }

    std::cout << std::endl;

    // Example 7: Text augmentation pipeline
    std::cout << "--- Example 7: Text Augmentation Pipeline ---" << std::endl;

    auto pipeline = create_basic_text_training_pipeline(synonym_dict, word_pool);
    std::cout << "Pipeline size: " << pipeline->size() << " augmentations" << std::endl;

    for (int i = 0; i < 5; ++i) {
        auto result = pipeline->apply(text);
        std::cout << "  Result " << (i + 1) << ": " << result.raw_text << std::endl;
    }

    std::cout << std::endl;

    // Example 8: Multiple sentences
    std::cout << "--- Example 8: Multiple Sentences ---" << std::endl;

    TextData long_text("Machine learning is amazing. It can solve complex problems. "
                       "Deep learning models are very powerful.");
    std::cout << "Original: " << long_text.raw_text << std::endl;

    auto eda_pipeline = create_eda_pipeline(synonym_dict, word_pool, 0.1f);

    for (int i = 0; i < 3; ++i) {
        auto result = eda_pipeline->apply(long_text);
        std::cout << "  Result " << (i + 1) << ": " << result.raw_text << std::endl;
    }

    std::cout << std::endl;
    std::cout << "=== Text Augmentation Examples Complete ===" << std::endl;

    return 0;
}
