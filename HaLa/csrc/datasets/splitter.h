#ifndef HALA_DATASET_SPLITTER_H
#define HALA_DATASET_SPLITTER_H

#include <vector>
#include <random>
#include <algorithm>
#include <unordered_set>
#include <cmath>

namespace hala {
namespace datasets {

// 数据集分割器
class DatasetSplitter {
public:
    // 简单随机分割
    static std::pair<std::vector<size_t>, std::vector<size_t>>
    train_test_split(size_t dataset_size,
                     double train_ratio = 0.8,
                     bool shuffle = true,
                     int seed = 42) {

        std::vector<size_t> indices(dataset_size);
        for (size_t i = 0; i < dataset_size; ++i) {
            indices[i] = i;
        }

        if (shuffle) {
            std::mt19937 rng(seed);
            std::shuffle(indices.begin(), indices.end(), rng);
        }

        size_t train_size = static_cast<size_t>(dataset_size * train_ratio);

        std::vector<size_t> train_indices(indices.begin(), indices.begin() + train_size);
        std::vector<size_t> test_indices(indices.begin() + train_size, indices.end());

        return {train_indices, test_indices};
    }

    // 三路分割（训练/验证/测试）
    static std::tuple<std::vector<size_t>, std::vector<size_t>, std::vector<size_t>>
    train_val_test_split(size_t dataset_size,
                         double train_ratio = 0.7,
                         double val_ratio = 0.15,
                         bool shuffle = true,
                         int seed = 42) {

        std::vector<size_t> indices(dataset_size);
        for (size_t i = 0; i < dataset_size; ++i) {
            indices[i] = i;
        }

        if (shuffle) {
            std::mt19937 rng(seed);
            std::shuffle(indices.begin(), indices.end(), rng);
        }

        size_t train_size = static_cast<size_t>(dataset_size * train_ratio);
        size_t val_size = static_cast<size_t>(dataset_size * val_ratio);

        std::vector<size_t> train_indices(indices.begin(), indices.begin() + train_size);
        std::vector<size_t> val_indices(indices.begin() + train_size,
                                       indices.begin() + train_size + val_size);
        std::vector<size_t> test_indices(indices.begin() + train_size + val_size, indices.end());

        return {train_indices, val_indices, test_indices};
    }

    // 分层抽样分割（保持类别比例）
    static std::pair<std::vector<size_t>, std::vector<size_t>>
    stratified_split(const std::vector<int>& labels,
                     double train_ratio = 0.8,
                     int seed = 42) {

        // 按类别分组
        std::unordered_map<int, std::vector<size_t>> class_indices;
        for (size_t i = 0; i < labels.size(); ++i) {
            class_indices[labels[i]].push_back(i);
        }

        std::vector<size_t> train_indices;
        std::vector<size_t> test_indices;

        std::mt19937 rng(seed);

        // 对每个类别进行分割
        for (auto& [label, indices] : class_indices) {
            std::shuffle(indices.begin(), indices.end(), rng);

            size_t train_size = static_cast<size_t>(indices.size() * train_ratio);

            train_indices.insert(train_indices.end(),
                               indices.begin(),
                               indices.begin() + train_size);
            test_indices.insert(test_indices.end(),
                              indices.begin() + train_size,
                              indices.end());
        }

        // 打乱最终的索引
        std::shuffle(train_indices.begin(), train_indices.end(), rng);
        std::shuffle(test_indices.begin(), test_indices.end(), rng);

        return {train_indices, test_indices};
    }

    // K折交叉验证
    static std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>>
    k_fold_split(size_t dataset_size, int k = 5, bool shuffle = true, int seed = 42) {

        std::vector<size_t> indices(dataset_size);
        for (size_t i = 0; i < dataset_size; ++i) {
            indices[i] = i;
        }

        if (shuffle) {
            std::mt19937 rng(seed);
            std::shuffle(indices.begin(), indices.end(), rng);
        }

        std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>> folds;
        size_t fold_size = dataset_size / k;

        for (int i = 0; i < k; ++i) {
            size_t start = i * fold_size;
            size_t end = (i == k - 1) ? dataset_size : (i + 1) * fold_size;

            std::vector<size_t> val_indices(indices.begin() + start, indices.begin() + end);
            std::vector<size_t> train_indices;

            train_indices.insert(train_indices.end(), indices.begin(), indices.begin() + start);
            train_indices.insert(train_indices.end(), indices.begin() + end, indices.end());

            folds.push_back({train_indices, val_indices});
        }

        return folds;
    }

    // 分层K折交叉验证
    static std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>>
    stratified_k_fold_split(const std::vector<int>& labels, int k = 5, int seed = 42) {

        // 按类别分组
        std::unordered_map<int, std::vector<size_t>> class_indices;
        for (size_t i = 0; i < labels.size(); ++i) {
            class_indices[labels[i]].push_back(i);
        }

        std::mt19937 rng(seed);

        // 打乱每个类别的索引
        for (auto& [label, indices] : class_indices) {
            std::shuffle(indices.begin(), indices.end(), rng);
        }

        // 初始化折
        std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>> folds(k);

        // 为每个类别分配样本到各折
        for (const auto& [label, indices] : class_indices) {
            size_t fold_size = indices.size() / k;

            for (int i = 0; i < k; ++i) {
                size_t start = i * fold_size;
                size_t end = (i == k - 1) ? indices.size() : (i + 1) * fold_size;

                for (size_t j = start; j < end; ++j) {
                    folds[i].second.push_back(indices[j]);
                }
            }
        }

        // 构建训练集
        for (int i = 0; i < k; ++i) {
            for (int j = 0; j < k; ++j) {
                if (i != j) {
                    folds[i].first.insert(folds[i].first.end(),
                                        folds[j].second.begin(),
                                        folds[j].second.end());
                }
            }
        }

        return folds;
    }

    // 时间序列分割（保持时间顺序）
    static std::pair<std::vector<size_t>, std::vector<size_t>>
    time_series_split(size_t dataset_size, double train_ratio = 0.8) {

        size_t train_size = static_cast<size_t>(dataset_size * train_ratio);

        std::vector<size_t> train_indices(train_size);
        std::vector<size_t> test_indices(dataset_size - train_size);

        for (size_t i = 0; i < train_size; ++i) {
            train_indices[i] = i;
        }

        for (size_t i = 0; i < dataset_size - train_size; ++i) {
            test_indices[i] = train_size + i;
        }

        return {train_indices, test_indices};
    }

    // 时间序列滑动窗口分割
    static std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>>
    time_series_cv_split(size_t dataset_size,
                        int n_splits = 5,
                        size_t test_size = 0,
                        size_t gap = 0) {

        if (test_size == 0) {
            test_size = dataset_size / (n_splits + 1);
        }

        std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>> splits;

        for (int i = 0; i < n_splits; ++i) {
            size_t test_start = (i + 1) * test_size + i * gap;
            size_t test_end = test_start + test_size;

            if (test_end > dataset_size) {
                break;
            }

            std::vector<size_t> train_indices;
            std::vector<size_t> test_indices;

            for (size_t j = 0; j < test_start; ++j) {
                train_indices.push_back(j);
            }

            for (size_t j = test_start; j < test_end; ++j) {
                test_indices.push_back(j);
            }

            splits.push_back({train_indices, test_indices});
        }

        return splits;
    }

    // 留一法交叉验证
    static std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>>
    leave_one_out_split(size_t dataset_size) {

        std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>> splits;

        for (size_t i = 0; i < dataset_size; ++i) {
            std::vector<size_t> train_indices;
            std::vector<size_t> test_indices = {i};

            for (size_t j = 0; j < dataset_size; ++j) {
                if (j != i) {
                    train_indices.push_back(j);
                }
            }

            splits.push_back({train_indices, test_indices});
        }

        return splits;
    }

    // 留P法交叉验证
    static std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>>
    leave_p_out_split(size_t dataset_size, size_t p, size_t max_combinations = 1000) {

        std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>> splits;

        // 生成所有可能的p个元素的组合
        std::vector<size_t> indices(dataset_size);
        for (size_t i = 0; i < dataset_size; ++i) {
            indices[i] = i;
        }

        std::vector<bool> selector(dataset_size, false);
        std::fill(selector.begin(), selector.begin() + p, true);

        size_t count = 0;
        do {
            std::vector<size_t> test_indices;
            std::vector<size_t> train_indices;

            for (size_t i = 0; i < dataset_size; ++i) {
                if (selector[i]) {
                    test_indices.push_back(indices[i]);
                } else {
                    train_indices.push_back(indices[i]);
                }
            }

            splits.push_back({train_indices, test_indices});

            if (++count >= max_combinations) {
                break;
            }
        } while (std::prev_permutation(selector.begin(), selector.end()));

        return splits;
    }

    // 分组K折（确保同一组的样本在同一折中）
    static std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>>
    group_k_fold_split(const std::vector<int>& groups, int k = 5, int seed = 42) {

        // 获取唯一的组
        std::unordered_set<int> unique_groups(groups.begin(), groups.end());
        std::vector<int> group_list(unique_groups.begin(), unique_groups.end());

        // 打乱组
        std::mt19937 rng(seed);
        std::shuffle(group_list.begin(), group_list.end(), rng);

        // 将组分配到折
        std::vector<std::vector<int>> fold_groups(k);
        for (size_t i = 0; i < group_list.size(); ++i) {
            fold_groups[i % k].push_back(group_list[i]);
        }

        // 构建折
        std::vector<std::pair<std::vector<size_t>, std::vector<size_t>>> folds;

        for (int i = 0; i < k; ++i) {
            std::unordered_set<int> val_groups(fold_groups[i].begin(), fold_groups[i].end());

            std::vector<size_t> train_indices;
            std::vector<size_t> val_indices;

            for (size_t j = 0; j < groups.size(); ++j) {
                if (val_groups.count(groups[j])) {
                    val_indices.push_back(j);
                } else {
                    train_indices.push_back(j);
                }
            }

            folds.push_back({train_indices, val_indices});
        }

        return folds;
    }
};

} // namespace datasets
} // namespace hala

#endif // HALA_DATASET_SPLITTER_H
