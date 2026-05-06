#include "../applications.h"
#include <iostream>
#include <vector>

using namespace hala::transfer_learning;

int main() {
    std::cout << "=== Transfer Learning Applications ===" << std::endl;

    // 1. 跨域图像分类
    std::cout << "\n1. Cross-Domain Image Classification" << std::endl;
    std::cout << "======================================" << std::endl;

    CrossDomainImageClassifier::Config img_config;
    img_config.num_classes = 10;
    img_config.image_size = 224;
    img_config.pretrained_model = "resnet50";
    img_config.adaptation_method = "DANN";
    img_config.learning_rate = 0.001;
    img_config.num_epochs = 100;

    std::cout << "Configuration:" << std::endl;
    std::cout << "  Source domain: Synthetic images" << std::endl;
    std::cout << "  Target domain: Real-world images" << std::endl;
    std::cout << "  Adaptation method: " << img_config.adaptation_method << std::endl;
    std::cout << "  Pretrained model: " << img_config.pretrained_model << std::endl;

    CrossDomainImageClassifier classifier(img_config);

    std::cout << "\nTraining cross-domain classifier..." << std::endl;
    // classifier.train(source_images, source_labels, target_images);

    std::cout << "Classification completed!" << std::endl;

    // 2. 医疗影像迁移
    std::cout << "\n2. Medical Image Transfer" << std::endl;
    std::cout << "==========================" << std::endl;

    MedicalImageTransfer::Config med_config;
    med_config.source_modality = MedicalImageTransfer::Modality::CT;
    med_config.target_modality = MedicalImageTransfer::Modality::MRI;
    med_config.num_classes = 2;
    med_config.image_size = 256;
    med_config.use_domain_adaptation = true;

    std::cout << "Configuration:" << std::endl;
    std::cout << "  Source: CT scans" << std::endl;
    std::cout << "  Target: MRI scans" << std::endl;
    std::cout << "  Task: Tumor detection" << std::endl;

    MedicalImageTransfer medical_transfer(med_config);

    std::cout << "\nTraining medical image transfer model..." << std::endl;
    // medical_transfer.train(ct_images, ct_labels, mri_images, mri_labels);

    // 诊断示例
    std::cout << "\nPerforming diagnosis..." << std::endl;
    // auto diagnosis = medical_transfer.diagnose(test_image);
    // std::cout << "  Diagnosis: " << (diagnosis.class_id == 1 ? "Abnormal" : "Normal") << std::endl;
    // std::cout << "  Confidence: " << diagnosis.confidence << std::endl;

    // 3. 工业缺陷检测
    std::cout << "\n3. Industrial Defect Detection" << std::endl;
    std::cout << "===============================" << std::endl;

    IndustrialDefectDetection::Config defect_config;
    defect_config.source_product = IndustrialDefectDetection::ProductType::PCB;
    defect_config.target_product = IndustrialDefectDetection::ProductType::FABRIC;
    defect_config.image_size = 512;
    defect_config.detection_threshold = 0.5;
    defect_config.use_few_shot = true;
    defect_config.few_shot_samples = 5;

    std::cout << "Configuration:" << std::endl;
    std::cout << "  Source: PCB inspection" << std::endl;
    std::cout << "  Target: Fabric inspection" << std::endl;
    std::cout << "  Few-shot samples: " << defect_config.few_shot_samples << std::endl;

    IndustrialDefectDetection defect_detector(defect_config);

    std::cout << "\nTraining defect detection model..." << std::endl;
    // defect_detector.train(pcb_images, pcb_labels, fabric_images, fabric_labels);

    // 检测示例
    std::cout << "\nDetecting defects..." << std::endl;
    // auto result = defect_detector.detect(test_fabric_image);
    // std::cout << "  Has defect: " << (result.has_defect ? "Yes" : "No") << std::endl;
    // if (result.has_defect) {
    //     std::cout << "  Number of defects: " << result.defect_locations.size() << std::endl;
    // }

    // 4. 跨语言NLP
    std::cout << "\n4. Cross-Lingual NLP" << std::endl;
    std::cout << "=====================" << std::endl;

    CrossLingualNLP::Config nlp_config;
    nlp_config.task = CrossLingualNLP::TaskType::CLASSIFICATION;
    nlp_config.source_language = "en";
    nlp_config.target_language = "zh";
    nlp_config.num_classes = 2;
    nlp_config.pretrained_model = "mbert";

    std::cout << "Configuration:" << std::endl;
    std::cout << "  Task: Sentiment classification" << std::endl;
    std::cout << "  Source language: English" << std::endl;
    std::cout << "  Target language: Chinese" << std::endl;
    std::cout << "  Model: " << nlp_config.pretrained_model << std::endl;

    CrossLingualNLP nlp_transfer(nlp_config);

    std::cout << "\nTraining cross-lingual model..." << std::endl;
    // nlp_transfer.train(en_texts, en_labels, zh_texts);

    // 预测示例
    std::cout << "\nPredicting sentiment..." << std::endl;
    // std::string test_text = "这个产品很好用";
    // auto prediction = nlp_transfer.predict(test_text);

    // 5. 跨域情感分析
    std::cout << "\n5. Cross-Domain Sentiment Analysis" << std::endl;
    std::cout << "===================================" << std::endl;

    CrossDomainSentimentAnalysis::Config sentiment_config;
    sentiment_config.source_domain = "movie_reviews";
    sentiment_config.target_domain = "product_reviews";
    sentiment_config.num_classes = 3;
    sentiment_config.pretrained_model = "bert";

    std::cout << "Configuration:" << std::endl;
    std::cout << "  Source: Movie reviews" << std::endl;
    std::cout << "  Target: Product reviews" << std::endl;
    std::cout << "  Classes: Negative, Neutral, Positive" << std::endl;

    CrossDomainSentimentAnalysis sentiment_analyzer(sentiment_config);

    std::cout << "\nTraining sentiment analyzer..." << std::endl;
    // sentiment_analyzer.train(movie_texts, movie_labels, product_texts);

    // 分析示例
    std::cout << "\nAnalyzing sentiment..." << std::endl;
    // std::string review = "This product exceeded my expectations!";
    // auto analysis = sentiment_analyzer.analyze(review);
    // std::cout << "  Sentiment: " << analysis.sentiment << std::endl;
    // std::cout << "  Confidence: " << analysis.confidence << std::endl;

    // 6. 视频动作识别迁移
    std::cout << "\n6. Video Action Transfer" << std::endl;
    std::cout << "=========================" << std::endl;

    VideoActionTransfer::Config video_config;
    video_config.source_dataset = "kinetics";
    video_config.target_dataset = "ucf101";
    video_config.num_classes = 101;
    video_config.num_frames = 16;
    video_config.backbone = "i3d";

    std::cout << "Configuration:" << std::endl;
    std::cout << "  Source: Kinetics dataset" << std::endl;
    std::cout << "  Target: UCF101 dataset" << std::endl;
    std::cout << "  Backbone: " << video_config.backbone << std::endl;

    VideoActionTransfer video_transfer(video_config);

    std::cout << "\nTraining video action recognition..." << std::endl;
    // video_transfer.train(kinetics_videos, kinetics_labels, ucf_videos, ucf_labels);

    // 识别示例
    std::cout << "\nRecognizing action..." << std::endl;
    // auto action = video_transfer.recognize_action(test_video);
    // std::cout << "  Action: " << action.action_name << std::endl;
    // std::cout << "  Confidence: " << action.confidence << std::endl;

    // 7. 跨域语音识别
    std::cout << "\n7. Cross-Domain Speech Recognition" << std::endl;
    std::cout << "===================================" << std::endl;

    CrossDomainSpeechRecognition::Config speech_config;
    speech_config.source_domain = "clean";
    speech_config.target_domain = "noisy";
    speech_config.sample_rate = 16000;
    speech_config.pretrained_model = "wav2vec2";

    std::cout << "Configuration:" << std::endl;
    std::cout << "  Source: Clean speech" << std::endl;
    std::cout << "  Target: Noisy speech" << std::endl;
    std::cout << "  Model: " << speech_config.pretrained_model << std::endl;

    CrossDomainSpeechRecognition speech_recognizer(speech_config);

    std::cout << "\nTraining speech recognizer..." << std::endl;
    // speech_recognizer.train(clean_audio, clean_transcripts, noisy_audio, noisy_transcripts);

    std::cout << "\nRecognizing speech..." << std::endl;
    // std::string transcript = speech_recognizer.recognize(test_audio);
    // std::cout << "  Transcript: " << transcript << std::endl;

    std::cout << "\n=== All Applications Completed ===" << std::endl;

    return 0;
}
