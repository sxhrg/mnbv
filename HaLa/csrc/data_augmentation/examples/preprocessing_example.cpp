#include "../data_augmentation.hpp"
#include <iostream>
#include <iomanip>

using namespace hala::data_augmentation;

int main() {
    std::cout << "=== HaLa Data Augmentation Library - Preprocessing Example ===" << std::endl;
    std::cout << std::endl;

    // Example 1: Z-score normalization
    std::cout << "--- Example 1: Z-Score Normalization ---" << std::endl;

    std::vector<float> data1 = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f};
    std::cout << "Original data: ";
    for (float val : data1) std::cout << val << " ";
    std::cout << std::endl;

    ZScoreNormalization<float> zscore;
    zscore.fit(data1);
    auto normalized = zscore.transform(data1);

    std::cout << "Normalized: ";
    for (float val : normalized) std::cout << std::fixed << std::setprecision(3) << val << " ";
    std::cout << std::endl;
    std::cout << "Mean: " << zscore.mean() << ", Std: " << zscore.std() << std::endl;

    auto denormalized = zscore.inverse_transform(normalized);
    std::cout << "Denormalized: ";
    for (float val : denormalized) std::cout << std::fixed << std::setprecision(1) << val << " ";
    std::cout << std::endl << std::endl;

    // Example 2: Min-Max normalization
    std::cout << "--- Example 2: Min-Max Normalization ---" << std::endl;

    std::vector<float> data2 = {10.0f, 20.0f, 30.0f, 40.0f, 50.0f};
    std::cout << "Original data: ";
    for (float val : data2) std::cout << val << " ";
    std::cout << std::endl;

    MinMaxNormalization<float> minmax(0.0f, 1.0f);
    minmax.fit(data2);
    auto minmax_normalized = minmax.transform(data2);

    std::cout << "Normalized [0, 1]: ";
    for (float val : minmax_normalized) std::cout << std::fixed << std::setprecision(3) << val << " ";
    std::cout << std::endl << std::endl;

    // Example 3: Robust scaler
    std::cout << "--- Example 3: Robust Scaler ---" << std::endl;

    std::vector<float> data3 = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 100.0f}; // With outlier
    std::cout << "Original data (with outlier): ";
    for (float val : data3) std::cout << val << " ";
    std::cout << std::endl;

    RobustScaler<float> robust;
    robust.fit(data3);
    auto robust_scaled = robust.transform(data3);

    std::cout << "Robust scaled: ";
    for (float val : robust_scaled) std::cout << std::fixed << std::setprecision(3) << val << " ";
    std::cout << std::endl << std::endl;

    // Example 4: Outlier removal
    std::cout << "--- Example 4: Outlier Removal ---" << std::endl;

    std::vector<float> data4 = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 100.0f, 200.0f};
    std::cout << "Original data: ";
    for (float val : data4) std::cout << val << " ";
    std::cout << std::endl;

    OutlierRemoval<float> outlier_remover(1.5f);
    auto cleaned = outlier_remover.remove_outliers(data4);

    std::cout << "After outlier removal: ";
    for (float val : cleaned) std::cout << val << " ";
    std::cout << std::endl;

    auto mask = outlier_remover.get_outlier_mask(data4);
    std::cout << "Outlier mask: ";
    for (bool m : mask) std::cout << (m ? "1" : "0") << " ";
    std::cout << std::endl << std::endl;

    // Example 5: Missing value imputation
    std::cout << "--- Example 5: Missing Value Imputation ---" << std::endl;

    std::vector<float> data5 = {1.0f, 2.0f, -999.0f, 4.0f, 5.0f, -999.0f, 7.0f};
    float missing_val = -999.0f;

    std::cout << "Original data (missing = -999): ";
    for (float val : data5) std::cout << val << " ";
    std::cout << std::endl;

    // Mean imputation
    MissingValueImputer<float> mean_imputer(MissingValueImputer<float>::Strategy::MEAN);
    auto mean_imputed = mean_imputer.impute(data5, missing_val);
    std::cout << "Mean imputed: ";
    for (float val : mean_imputed) std::cout << std::fixed << std::setprecision(2) << val << " ";
    std::cout << std::endl;

    // Median imputation
    MissingValueImputer<float> median_imputer(MissingValueImputer<float>::Strategy::MEDIAN);
    auto median_imputed = median_imputer.impute(data5, missing_val);
    std::cout << "Median imputed: ";
    for (float val : median_imputed) std::cout << std::fixed << std::setprecision(2) << val << " ";
    std::cout << std::endl;

    // Constant imputation
    MissingValueImputer<float> const_imputer(MissingValueImputer<float>::Strategy::CONSTANT, 0.0f);
    auto const_imputed = const_imputer.impute(data5, missing_val);
    std::cout << "Constant imputed (0): ";
    for (float val : const_imputed) std::cout << std::fixed << std::setprecision(2) << val << " ";
    std::cout << std::endl << std::endl;

    // Example 6: Polynomial features
    std::cout << "--- Example 6: Polynomial Features ---" << std::endl;

    std::vector<float> features = {2.0f, 3.0f};
    std::cout << "Original features: ";
    for (float val : features) std::cout << val << " ";
    std::cout << std::endl;

    PolynomialFeatures poly(2);
    auto poly_features = poly.transform(features);
    std::cout << "Polynomial features (degree 2): ";
    for (float val : poly_features) std::cout << std::fixed << std::setprecision(1) << val << " ";
    std::cout << std::endl;
    std::cout << "Feature count: " << features.size() << " -> " << poly_features.size() << std::endl;
    std::cout << std::endl;

    // Example 7: Binning
    std::cout << "--- Example 7: Binning/Discretization ---" << std::endl;

    std::vector<float> data7 = {1.0f, 2.5f, 3.0f, 4.5f, 5.0f, 6.5f, 7.0f, 8.5f, 9.0f, 10.0f};
    std::cout << "Original data: ";
    for (float val : data7) std::cout << val << " ";
    std::cout << std::endl;

    // Uniform binning
    Binning uniform_binning(3, Binning::Strategy::UNIFORM);
    uniform_binning.fit(data7);
    auto uniform_bins = uniform_binning.transform(data7);
    std::cout << "Uniform bins (3): ";
    for (int bin : uniform_bins) std::cout << bin << " ";
    std::cout << std::endl;

    // Quantile binning
    Binning quantile_binning(3, Binning::Strategy::QUANTILE);
    quantile_binning.fit(data7);
    auto quantile_bins = quantile_binning.transform(data7);
    std::cout << "Quantile bins (3): ";
    for (int bin : quantile_bins) std::cout << bin << " ";
    std::cout << std::endl << std::endl;

    // Example 8: Combined preprocessing pipeline
    std::cout << "--- Example 8: Combined Preprocessing Pipeline ---" << std::endl;

    std::vector<float> raw_data = {1.0f, 2.0f, -999.0f, 4.0f, 100.0f, 6.0f, 7.0f};
    std::cout << "Raw data: ";
    for (float val : raw_data) std::cout << val << " ";
    std::cout << std::endl;

    // Step 1: Impute missing values
    MissingValueImputer<float> imputer(MissingValueImputer<float>::Strategy::MEDIAN);
    auto imputed = imputer.impute(raw_data, -999.0f);
    std::cout << "After imputation: ";
    for (float val : imputed) std::cout << std::fixed << std::setprecision(2) << val << " ";
    std::cout << std::endl;

    // Step 2: Remove outliers
    OutlierRemoval<float> remover(1.5f);
    auto no_outliers = remover.remove_outliers(imputed);
    std::cout << "After outlier removal: ";
    for (float val : no_outliers) std::cout << std::fixed << std::setprecision(2) << val << " ";
    std::cout << std::endl;

    // Step 3: Normalize
    ZScoreNormalization<float> normalizer;
    normalizer.fit(no_outliers);
    auto final_data = normalizer.transform(no_outliers);
    std::cout << "After normalization: ";
    for (float val : final_data) std::cout << std::fixed << std::setprecision(3) << val << " ";
    std::cout << std::endl;

    std::cout << std::endl;
    std::cout << "=== Preprocessing Examples Complete ===" << std::endl;

    return 0;
}
