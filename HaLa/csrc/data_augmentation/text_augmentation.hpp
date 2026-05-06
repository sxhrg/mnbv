#pragma once

#include "augmentation_base.hpp"
#include <algorithm>
#include <set>
#include <map>

namespace hala {
namespace data_augmentation {

// ============================================================================
// Text Augmentation
// ============================================================================

// Synonym replacement
class SynonymReplacement : public Augmentation<TextData> {
public:
    SynonymReplacement(int n_replacements, const std::map<std::string, std::vector<std::string>>& synonym_dict)
        : n_replacements_(n_replacements), synonym_dict_(synonym_dict) {}

    TextData apply(const TextData& text) override {
        TextData result = text;
        if (result.tokens.empty()) {
            tokenize(result);
        }

        std::vector<int> replaceable_indices;
        for (size_t i = 0; i < result.tokens.size(); ++i) {
            if (synonym_dict_.find(result.tokens[i]) != synonym_dict_.end()) {
                replaceable_indices.push_back(i);
            }
        }

        if (replaceable_indices.empty()) {
            return result;
        }

        std::shuffle(replaceable_indices.begin(), replaceable_indices.end(), rng_);
        int n = std::min(n_replacements_, static_cast<int>(replaceable_indices.size()));

        for (int i = 0; i < n; ++i) {
            int idx = replaceable_indices[i];
            const auto& synonyms = synonym_dict_.at(result.tokens[idx]);
            if (!synonyms.empty()) {
                int syn_idx = RandomUtils::randint(0, synonyms.size() - 1, rng_);
                result.tokens[idx] = synonyms[syn_idx];
            }
        }

        rebuild_text(result);
        return result;
    }

private:
    int n_replacements_;
    std::map<std::string, std::vector<std::string>> synonym_dict_;

    void tokenize(TextData& text) {
        // Simple whitespace tokenization
        std::string word;
        for (char c : text.raw_text) {
            if (std::isspace(c)) {
                if (!word.empty()) {
                    text.tokens.push_back(word);
                    word.clear();
                }
            } else {
                word += c;
            }
        }
        if (!word.empty()) {
            text.tokens.push_back(word);
        }
    }

    void rebuild_text(TextData& text) {
        text.raw_text.clear();
        for (size_t i = 0; i < text.tokens.size(); ++i) {
            text.raw_text += text.tokens[i];
            if (i < text.tokens.size() - 1) {
                text.raw_text += " ";
            }
        }
    }
};

// Random insertion
class RandomInsertion : public Augmentation<TextData> {
public:
    RandomInsertion(int n_insertions, const std::vector<std::string>& word_pool)
        : n_insertions_(n_insertions), word_pool_(word_pool) {}

    TextData apply(const TextData& text) override {
        TextData result = text;
        if (result.tokens.empty()) {
            tokenize(result);
        }

        if (word_pool_.empty() || result.tokens.empty()) {
            return result;
        }

        for (int i = 0; i < n_insertions_; ++i) {
            int pos = RandomUtils::randint(0, result.tokens.size(), rng_);
            int word_idx = RandomUtils::randint(0, word_pool_.size() - 1, rng_);
            result.tokens.insert(result.tokens.begin() + pos, word_pool_[word_idx]);
        }

        rebuild_text(result);
        return result;
    }

private:
    int n_insertions_;
    std::vector<std::string> word_pool_;

    void tokenize(TextData& text) {
        std::string word;
        for (char c : text.raw_text) {
            if (std::isspace(c)) {
                if (!word.empty()) {
                    text.tokens.push_back(word);
                    word.clear();
                }
            } else {
                word += c;
            }
        }
        if (!word.empty()) {
            text.tokens.push_back(word);
        }
    }

    void rebuild_text(TextData& text) {
        text.raw_text.clear();
        for (size_t i = 0; i < text.tokens.size(); ++i) {
            text.raw_text += text.tokens[i];
            if (i < text.tokens.size() - 1) {
                text.raw_text += " ";
            }
        }
    }
};

// Random deletion
class RandomDeletion : public Augmentation<TextData> {
public:
    RandomDeletion(float prob)
        : prob_(prob) {}

    TextData apply(const TextData& text) override {
        TextData result = text;
        if (result.tokens.empty()) {
            tokenize(result);
        }

        if (result.tokens.size() <= 1) {
            return result;
        }

        std::vector<std::string> new_tokens;
        for (const auto& token : result.tokens) {
            if (random_(rng_) > prob_) {
                new_tokens.push_back(token);
            }
        }

        if (new_tokens.empty()) {
            int idx = RandomUtils::randint(0, result.tokens.size() - 1, rng_);
            new_tokens.push_back(result.tokens[idx]);
        }

        result.tokens = new_tokens;
        rebuild_text(result);
        return result;
    }

private:
    float prob_;

    void tokenize(TextData& text) {
        std::string word;
        for (char c : text.raw_text) {
            if (std::isspace(c)) {
                if (!word.empty()) {
                    text.tokens.push_back(word);
                    word.clear();
                }
            } else {
                word += c;
            }
        }
        if (!word.empty()) {
            text.tokens.push_back(word);
        }
    }

    void rebuild_text(TextData& text) {
        text.raw_text.clear();
        for (size_t i = 0; i < text.tokens.size(); ++i) {
            text.raw_text += text.tokens[i];
            if (i < text.tokens.size() - 1) {
                text.raw_text += " ";
            }
        }
    }
};

// Random swap
class RandomSwap : public Augmentation<TextData> {
public:
    RandomSwap(int n_swaps)
        : n_swaps_(n_swaps) {}

    TextData apply(const TextData& text) override {
        TextData result = text;
        if (result.tokens.empty()) {
            tokenize(result);
        }

        if (result.tokens.size() < 2) {
            return result;
        }

        for (int i = 0; i < n_swaps_; ++i) {
            int idx1 = RandomUtils::randint(0, result.tokens.size() - 1, rng_);
            int idx2 = RandomUtils::randint(0, result.tokens.size() - 1, rng_);
            std::swap(result.tokens[idx1], result.tokens[idx2]);
        }

        rebuild_text(result);
        return result;
    }

private:
    int n_swaps_;

    void tokenize(TextData& text) {
        std::string word;
        for (char c : text.raw_text) {
            if (std::isspace(c)) {
                if (!word.empty()) {
                    text.tokens.push_back(word);
                    word.clear();
                }
            } else {
                word += c;
            }
        }
        if (!word.empty()) {
            text.tokens.push_back(word);
        }
    }

    void rebuild_text(TextData& text) {
        text.raw_text.clear();
        for (size_t i = 0; i < text.tokens.size(); ++i) {
            text.raw_text += text.tokens[i];
            if (i < text.tokens.size() - 1) {
                text.raw_text += " ";
            }
        }
    }
};

// EDA (Easy Data Augmentation) - combines all operations
class EDA : public Augmentation<TextData> {
public:
    EDA(float alpha, const std::map<std::string, std::vector<std::string>>& synonym_dict,
        const std::vector<std::string>& word_pool)
        : alpha_(alpha), synonym_dict_(synonym_dict), word_pool_(word_pool) {}

    TextData apply(const TextData& text) override {
        TextData result = text;
        if (result.tokens.empty()) {
            tokenize(result);
        }

        int n = result.tokens.size();
        int n_ops = std::max(1, static_cast<int>(alpha_ * n));

        // Random order of operations
        std::vector<int> ops = {0, 1, 2, 3};
        std::shuffle(ops.begin(), ops.end(), rng_);

        for (int op : ops) {
            switch (op) {
                case 0: {
                    // Synonym replacement
                    SynonymReplacement aug(n_ops, synonym_dict_);
                    aug.set_seed(rng_());
                    result = aug.apply(result);
                    break;
                }
                case 1: {
                    // Random insertion
                    RandomInsertion aug(n_ops, word_pool_);
                    aug.set_seed(rng_());
                    result = aug.apply(result);
                    break;
                }
                case 2: {
                    // Random swap
                    RandomSwap aug(n_ops);
                    aug.set_seed(rng_());
                    result = aug.apply(result);
                    break;
                }
                case 3: {
                    // Random deletion
                    RandomDeletion aug(alpha_);
                    aug.set_seed(rng_());
                    result = aug.apply(result);
                    break;
                }
            }
        }

        return result;
    }

private:
    float alpha_;
    std::map<std::string, std::vector<std::string>> synonym_dict_;
    std::vector<std::string> word_pool_;

    void tokenize(TextData& text) {
        std::string word;
        for (char c : text.raw_text) {
            if (std::isspace(c)) {
                if (!word.empty()) {
                    text.tokens.push_back(word);
                    word.clear();
                }
            } else {
                word += c;
            }
        }
        if (!word.empty()) {
            text.tokens.push_back(word);
        }
    }
};

// Context-aware augmentation (placeholder for more advanced methods)
class ContextAugmentation : public Augmentation<TextData> {
public:
    ContextAugmentation(float mask_prob)
        : mask_prob_(mask_prob) {}

    TextData apply(const TextData& text) override {
        TextData result = text;
        if (result.tokens.empty()) {
            tokenize(result);
        }

        // Mask random tokens (can be replaced with model predictions)
        for (auto& token : result.tokens) {
            if (random_(rng_) < mask_prob_) {
                token = "[MASK]";
            }
        }

        rebuild_text(result);
        return result;
    }

private:
    float mask_prob_;

    void tokenize(TextData& text) {
        std::string word;
        for (char c : text.raw_text) {
            if (std::isspace(c)) {
                if (!word.empty()) {
                    text.tokens.push_back(word);
                    word.clear();
                }
            } else {
                word += c;
            }
        }
        if (!word.empty()) {
            text.tokens.push_back(word);
        }
    }

    void rebuild_text(TextData& text) {
        text.raw_text.clear();
        for (size_t i = 0; i < text.tokens.size(); ++i) {
            text.raw_text += text.tokens[i];
            if (i < text.tokens.size() - 1) {
                text.raw_text += " ";
            }
        }
    }
};

} // namespace data_augmentation
} // namespace hala
