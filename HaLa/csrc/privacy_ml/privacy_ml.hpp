#pragma once

#include "differential_privacy.hpp"
#include "secure_multiparty.hpp"
#include "homomorphic_encryption.hpp"
#include "federated_privacy.hpp"
#include "attack_defense.hpp"

namespace hala {
namespace privacy_ml {

// 隐私保护机器学习主接口
class PrivacyML {
public:
    // 差分隐私
    using LaplaceMechanism = LaplaceMechanism;
    using GaussianMechanism = GaussianMechanism;
    using ExponentialMechanism = ExponentialMechanism;
    using DPSGD = DPSGD;
    using PrivacyBudgetManager = PrivacyBudgetManager;
    using LocalDifferentialPrivacy = LocalDifferentialPrivacy;

    // 安全多方计算
    using SecretSharing = SecretSharing;
    using GarbledCircuit = GarbledCircuit;
    using ObliviousTransfer = ObliviousTransfer;
    using SecureAggregation = SecureAggregation;
    using PrivateSetIntersection = PrivateSetIntersection;
    using SecureComparison = SecureComparison;

    // 同态加密
    using KeyManager = KeyManager;
    using PaillierEncryption = PaillierEncryption;
    using ElGamalEncryption = ElGamalEncryption;
    using FullyHomomorphicEncryption = FullyHomomorphicEncryption;
    using EncryptedInference = EncryptedInference;
    using EncryptedTraining = EncryptedTraining;

    // 联邦学习隐私
    using SecureFederatedAggregation = federated::SecureFederatedAggregation;
    using DPFederatedLearning = federated::DPFederatedLearning;
    using HEFederatedLearning = federated::HEFederatedLearning;
    using SMPCFederatedLearning = federated::SMPCFederatedLearning;
    using HybridPrivacyFL = federated::HybridPrivacyFL;

    // 攻击防御
    using MembershipInferenceDefense = attacks::MembershipInferenceDefense;
    using ModelInversionDefense = attacks::ModelInversionDefense;
    using AttributeInferenceDefense = attacks::AttributeInferenceDefense;
    using BackdoorDefense = attacks::BackdoorDefense;
    using ComprehensivePrivacyDefense = attacks::ComprehensivePrivacyDefense;
};

} // namespace privacy_ml
} // namespace hala
