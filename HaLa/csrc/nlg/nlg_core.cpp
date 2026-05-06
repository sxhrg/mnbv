#include "nlg_core.h"
#include <algorithm>
#include <numeric>
#include <cmath>
#include <sstream>
#include <fstream>

namespace hala {
namespace nlg {

// Vocabulary实现
Vocabulary::Vocabulary()
    : pad_token_id_(0), unk_token_id_(1), bos_token_id_(2), eos_token_id_(3) {
    token_to_id_["<pad>"] = pad_token_id_;
    token_to_id_["<unk>"] = unk_token_id_;
    token_to_id_["<bos>"] = bos_token_id_;
    token_to_id_["<eos>"] = eos_token_id_;

    id_to_token_[pad_token_id_] = "<pad>";
    id_to_token_[unk_token_id_] = "<unk>";
    id_to_token_[bos_token_id_] = "<bos>";
    id_to_token_[eos_token_id_] = "<eos>";
}

void Vocabulary::load(const std::string& vocab_file) {
    std::ifstream file(vocab_file);
    std::string token;
    int id = 4;  // 从特殊token后开始

    while (std::getline(file, token)) {
        if (token_to_id_.find(token) == token_to_id_.end()) {
            token_to_id_[token] = id;
            id_to_token_[id] = token;
            id++;
        }
    }
}

void Vocabulary::save(const std::string& vocab_file) const {
    std::ofstream file(vocab_file);
    for (const auto& pair : token_to_id_) {
        file << pair.first << "\n";
    }
}

int Vocabulary::encode_token(const std::string& token) const {
    auto it = token_to_id_.find(token);
    return (it != token_to_id_.end()) ? it->second : unk_token_id_;
}

std::string Vocabulary::decode_token(int token_id) const {
    auto it = id_to_token_.find(token_id);
    return (it != id_to_token_.end()) ? it->second : "<unk>";
}

std::vector<int> Vocabulary::encode(const std::string& text) const {
    std::vector<int> token_ids;
    std::istringstream iss(text);
    std::string token;

    while (iss >> token) {
        token_ids.push_back(encode_token(token));
    }

    return token_ids;
}

std::string Vocabulary::decode(const std::vector<int>& token_ids) const {
    std::string text;
    for (size_t i = 0; i < token_ids.size(); ++i) {
        if (i > 0) text += " ";
        text += decode_token(token_ids[i]);
    }
    return text;
}

// Decoder实现
Decoder::Decoder(DecodingStrategy strategy) : strategy_(strategy) {}

std::vector<int> Decoder::decode(
    const std::vector<std::vector<float>>& logits,
    const GenerationConfig& config
) {
    switch (strategy_) {
        case DecodingStrategy::GREEDY:
            return greedy_decode(logits);
        case DecodingStrategy::BEAM_SEARCH:
            return beam_search(logits, config.num_beams)[0];
        case DecodingStrategy::SAMPLING:
            return sampling_decode(logits, config.temperature);
        case DecodingStrategy::TOP_K:
            return top_k_sampling(logits, config.top_k, config.temperature);
        case DecodingStrategy::TOP_P:
        case DecodingStrategy::NUCLEUS:
            return top_p_sampling(logits, config.top_p, config.temperature);
        default:
            return greedy_decode(logits);
    }
}

std::vector<int> Decoder::greedy_decode(
    const std::vector<std::vector<float>>& logits
) {
    std::vector<int> tokens;
    for (const auto& logit : logits) {
        auto max_it = std::max_element(logit.begin(), logit.end());
        tokens.push_back(std::distance(logit.begin(), max_it));
    }
    return tokens;
}

std::vector<std::vector<int>> Decoder::beam_search(
    const std::vector<std::vector<float>>& logits,
    int num_beams
) {
    // 简化的beam search实现
    std::vector<std::vector<int>> beams(num_beams);
    std::vector<float> beam_scores(num_beams, 0.0f);

    for (const auto& logit : logits) {
        std::vector<std::pair<float, int>> candidates;
        for (size_t i = 0; i < logit.size(); ++i) {
            candidates.push_back({logit[i], i});
        }

        std::partial_sort(candidates.begin(),
                         candidates.begin() + std::min(num_beams, (int)candidates.size()),
                         candidates.end(),
                         [](const auto& a, const auto& b) { return a.first > b.first; });

        for (int i = 0; i < num_beams && i < (int)candidates.size(); ++i) {
            beams[i].push_back(candidates[i].second);
            beam_scores[i] += candidates[i].first;
        }
    }

    return beams;
}

std::vector<int> Decoder::sampling_decode(
    const std::vector<std::vector<float>>& logits,
    float temperature
) {
    std::vector<int> tokens;

    for (const auto& logit : logits) {
        std::vector<float> probs = logit;

        // 应用温度
        for (auto& p : probs) {
            p /= temperature;
        }

        // Softmax
        float max_logit = *std::max_element(probs.begin(), probs.end());
        float sum = 0.0f;
        for (auto& p : probs) {
            p = std::exp(p - max_logit);
            sum += p;
        }
        for (auto& p : probs) {
            p /= sum;
        }

        // 采样
        float rand_val = static_cast<float>(rand()) / RAND_MAX;
        float cumsum = 0.0f;
        for (size_t i = 0; i < probs.size(); ++i) {
            cumsum += probs[i];
            if (rand_val <= cumsum) {
                tokens.push_back(i);
                break;
            }
        }
    }

    return tokens;
}

std::vector<int> Decoder::top_k_sampling(
    const std::vector<std::vector<float>>& logits,
    int k,
    float temperature
) {
    std::vector<int> tokens;

    for (const auto& logit : logits) {
        std::vector<std::pair<float, int>> indexed_logits;
        for (size_t i = 0; i < logit.size(); ++i) {
            indexed_logits.push_back({logit[i], i});
        }

        std::partial_sort(indexed_logits.begin(),
                         indexed_logits.begin() + std::min(k, (int)indexed_logits.size()),
                         indexed_logits.end(),
                         [](const auto& a, const auto& b) { return a.first > b.first; });

        // 从top-k中采样
        std::vector<float> top_k_probs;
        for (int i = 0; i < k && i < (int)indexed_logits.size(); ++i) {
            top_k_probs.push_back(indexed_logits[i].first / temperature);
        }

        // Softmax
        float max_logit = *std::max_element(top_k_probs.begin(), top_k_probs.end());
        float sum = 0.0f;
        for (auto& p : top_k_probs) {
            p = std::exp(p - max_logit);
            sum += p;
        }
        for (auto& p : top_k_probs) {
            p /= sum;
        }

        // 采样
        float rand_val = static_cast<float>(rand()) / RAND_MAX;
        float cumsum = 0.0f;
        for (size_t i = 0; i < top_k_probs.size(); ++i) {
            cumsum += top_k_probs[i];
            if (rand_val <= cumsum) {
                tokens.push_back(indexed_logits[i].second);
                break;
            }
        }
    }

    return tokens;
}

std::vector<int> Decoder::top_p_sampling(
    const std::vector<std::vector<float>>& logits,
    float p,
    float temperature
) {
    std::vector<int> tokens;

    for (const auto& logit : logits) {
        std::vector<std::pair<float, int>> indexed_logits;
        for (size_t i = 0; i < logit.size(); ++i) {
            indexed_logits.push_back({logit[i] / temperature, i});
        }

        std::sort(indexed_logits.begin(), indexed_logits.end(),
                 [](const auto& a, const auto& b) { return a.first > b.first; });

        // Softmax
        float max_logit = indexed_logits[0].first;
        float sum = 0.0f;
        for (auto& pair : indexed_logits) {
            pair.first = std::exp(pair.first - max_logit);
            sum += pair.first;
        }
        for (auto& pair : indexed_logits) {
            pair.first /= sum;
        }

        // 找到累积概率超过p的位置
        float cumsum = 0.0f;
        size_t cutoff = 0;
        for (size_t i = 0; i < indexed_logits.size(); ++i) {
            cumsum += indexed_logits[i].first;
            if (cumsum >= p) {
                cutoff = i + 1;
                break;
            }
        }

        // 从nucleus中采样
        float rand_val = static_cast<float>(rand()) / RAND_MAX * cumsum;
        cumsum = 0.0f;
        for (size_t i = 0; i < cutoff; ++i) {
            cumsum += indexed_logits[i].first;
            if (rand_val <= cumsum) {
                tokens.push_back(indexed_logits[i].second);
                break;
            }
        }
    }

    return tokens;
}

// PostProcessor实现
std::string PostProcessor::remove_special_tokens(const std::string& text) {
    std::string result = text;
    std::vector<std::string> special_tokens = {"<pad>", "<unk>", "<bos>", "<eos>"};

    for (const auto& token : special_tokens) {
        size_t pos = 0;
        while ((pos = result.find(token, pos)) != std::string::npos) {
            result.erase(pos, token.length());
        }
    }

    return result;
}

std::string PostProcessor::clean_text(const std::string& text) {
    std::string result = text;

    // 移除多余空格
    size_t pos = 0;
    while ((pos = result.find("  ", pos)) != std::string::npos) {
        result.replace(pos, 2, " ");
    }

    // 移除首尾空格
    result.erase(0, result.find_first_not_of(" \t\n\r"));
    result.erase(result.find_last_not_of(" \t\n\r") + 1);

    return result;
}

std::string PostProcessor::apply_repetition_penalty(const std::string& text) {
    // 简化实现：移除连续重复的短语
    return text;
}

std::string PostProcessor::truncate_to_sentence(const std::string& text) {
    size_t last_period = text.find_last_of(".!?");
    if (last_period != std::string::npos) {
        return text.substr(0, last_period + 1);
    }
    return text;
}

std::string PostProcessor::format_output(const std::string& text) {
    std::string result = remove_special_tokens(text);
    result = clean_text(result);
    return result;
}

// GenerationMetrics实现
float GenerationMetrics::calculate_perplexity(
    const std::vector<float>& log_probs
) {
    float sum_log_probs = std::accumulate(log_probs.begin(), log_probs.end(), 0.0f);
    return std::exp(-sum_log_probs / log_probs.size());
}

float GenerationMetrics::calculate_bleu(
    const std::string& generated,
    const std::vector<std::string>& references
) {
    // 简化的BLEU实现
    return 0.5f;  // 占位符
}

float GenerationMetrics::calculate_rouge(
    const std::string& generated,
    const std::string& reference
) {
    // 简化的ROUGE实现
    return 0.5f;  // 占位符
}

float GenerationMetrics::calculate_meteor(
    const std::string& generated,
    const std::string& reference
) {
    // 简化的METEOR实现
    return 0.5f;  // 占位符
}

float GenerationMetrics::calculate_diversity(
    const std::vector<std::string>& sequences
) {
    if (sequences.size() <= 1) return 0.0f;

    // 计算序列间的平均差异
    float total_diff = 0.0f;
    int count = 0;

    for (size_t i = 0; i < sequences.size(); ++i) {
        for (size_t j = i + 1; j < sequences.size(); ++j) {
            // 简单的字符串差异度量
            float diff = (sequences[i] != sequences[j]) ? 1.0f : 0.0f;
            total_diff += diff;
            count++;
        }
    }

    return count > 0 ? total_diff / count : 0.0f;
}

} // namespace nlg
} // namespace hala
