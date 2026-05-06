# HaLa Natural Language Generation (NLG) Module

完整的自然语言生成系统，支持文本生成、对话生成、摘要生成、机器翻译和创意写作。

## 模块结构

```
nlg/
├── nlg_core.h/cpp              # 核心生成框架
├── text_generation.h/cpp       # 文本生成
├── dialogue_generation.h/cpp   # 对话生成
├── summarization.h             # 摘要生成
├── machine_translation.h       # 机器翻译
├── creative_writing.h          # 创意写作
├── examples.cpp                # 示例代码
└── CMakeLists.txt             # 构建配置
```

## 核心功能

### 1. 文本生成 (text_generation.h)

#### GPT系列模型
- GPTGenerator: GPT模型生成器
- 文本补全
- 多样化生成
- 可配置解码策略

#### T5生成
- T5Generator: T5模型生成器
- 文本到文本转换
- 多任务生成
- 问答生成

#### BART生成
- BARTGenerator: BART模型生成器
- 去噪文本生成
- 改写生成
- 填空生成

#### 条件生成
- ConditionalGenerator: 条件生成器
- 基于关键词生成
- 基于主题生成
- 基于风格生成
- 模板生成

#### 可控生成
- ControllableGenerator: 可控生成器
- 长度控制
- 情感控制
- 主题控制
- 词汇控制
- 格式控制

### 2. 对话生成 (dialogue_generation.h)

#### 闲聊对话
- ChitChatGenerator: 闲聊生成器
- 多样化回复
- 情感感知回复
- 个性化回复

#### 任务导向对话
- TaskOrientedGenerator: 任务对话生成器
- 意图识别
- 槽位填充
- 确认生成
- 错误处理

#### 多轮对话
- MultiTurnDialogueManager: 多轮对话管理器
- 上下文感知
- 指代消解
- 话题跟踪
- 对话流控制

#### 个性化对话
- PersonalizedDialogueGenerator: 个性化生成器
- 个性特征设置
- 用户偏好学习
- 风格适应
- 记忆管理

#### 情感对话
- EmotionalDialogueGenerator: 情感对话生成器
- 情感识别
- 情感调节
- 共情回复
- 情感转换

### 3. 摘要生成 (summarization.h)

#### 抽取式摘要
- ExtractiveSummarizer: 抽取式摘要器
- TextRank算法
- TF-IDF方法
- 位置方法
- 句子评分

#### 生成式摘要
- AbstractiveSummarizer: 生成式摘要器
- Seq2Seq摘要
- Transformer摘要
- 关键词引导
- 分层摘要

#### 多文档摘要
- MultiDocumentSummarizer: 多文档摘要器
- 聚类摘要
- 图方法
- 去重摘要
- 时间线摘要
- 主题摘要

#### 查询导向摘要
- QueryFocusedSummarizer: 查询导向摘要器
- 相关性评分
- 查询扩展
- 答案导向
- 多查询摘要

#### 跨语言摘要
- CrossLingualSummarizer: 跨语言摘要器
- 翻译后摘要
- 摘要后翻译
- 联合摘要翻译
- 多语言摘要

### 4. 机器翻译 (machine_translation.h)

#### 神经机器翻译
- NeuralMachineTranslation: NMT系统
- Transformer翻译
- 注意力机制
- 对齐信息
- Beam搜索

#### 多语言翻译
- MultilingualTranslator: 多语言翻译器
- 多目标翻译
- 语言检测
- 自动翻译
- 语言支持查询

#### 零样本翻译
- ZeroShotTranslator: 零样本翻译器
- 枢轴语言翻译
- 多枢轴翻译
- 低资源语言

#### 文档翻译
- DocumentTranslator: 文档翻译器
- 段落级翻译
- 格式保持
- 上下文感知
- 术语一致性

#### 同声传译
- SimultaneousTranslator: 同声传译模拟器
- 增量翻译
- 流式翻译
- Wait-k策略
- 实时处理

### 5. 创意写作 (creative_writing.h)

#### 故事生成
- StoryGenerator: 故事生成器
- 提示生成
- 关键词生成
- 续写故事
- 交互式生成
- 多结局生成

#### 诗歌生成
- PoetryGenerator: 诗歌生成器
- 俳句生成
- 十四行诗
- 自由诗
- 押韵诗
- 藏头诗

#### 代码生成
- CodeGenerator: 代码生成器
- 函数生成
- 类生成
- 代码补全
- 代码翻译
- 注释生成
- 单元测试生成

#### 数据到文本
- DataToTextGenerator: 数据转文本生成器
- 表格描述
- 图表描述
- 统计描述
- 时间序列描述
- 结构化数据转换

#### 风格迁移
- StyleTransferGenerator: 风格迁移生成器
- 正式/非正式转换
- 简化/复杂化
- 情感转换
- 作者风格模仿
- 时代风格转换
- 领域风格转换

## 核心组件

### 生成配置
```cpp
struct GenerationConfig {
    int max_length;              // 最大长度
    int min_length;              // 最小长度
    float temperature;           // 温度参数
    float top_p;                 // Nucleus采样
    int top_k;                   // Top-K采样
    int num_beams;              // Beam搜索
    float repetition_penalty;    // 重复惩罚
    float length_penalty;        // 长度惩罚
    bool do_sample;             // 是否采样
};
```

### 解码策略
- Greedy解码
- Beam搜索
- 采样解码
- Top-K采样
- Top-P (Nucleus)采样

### 词汇表管理
- Vocabulary类
- Token编码/解码
- 特殊token处理
- 词汇表加载/保存

### 后处理
- 特殊token移除
- 文本清理
- 重复惩罚
- 句子截断
- 格式化输出

### 评估指标
- 困惑度 (Perplexity)
- BLEU评分
- ROUGE评分
- METEOR评分
- 多样性评分

## 使用示例

### 文本生成
```cpp
// GPT生成
auto gpt = std::make_shared<GPTGenerator>();
gpt->load_model("models/gpt");

std::string prompt = "Once upon a time";
std::string completion = gpt->complete_text(prompt, 50);

// 条件生成
ConditionalGenerator cond_gen(gpt);
std::vector<std::string> keywords = {"AI", "future"};
std::string text = cond_gen.generate_with_keywords(keywords);

// 可控生成
ControllableGenerator ctrl_gen(gpt);
std::string positive = ctrl_gen.generate_with_sentiment(
    "The product is", "positive"
);
```

### 对话生成
```cpp
// 闲聊对话
ChitChatGenerator chitchat(gpt);
std::string response = chitchat.generate_response("Hello!");

// 任务对话
TaskDialogueConfig config;
config.domain = "restaurant_booking";
TaskOrientedGenerator task_gen(gpt, config);
std::string task_response = task_gen.generate_response(
    "Book a table for 4"
);

// 情感对话
EmotionalDialogueGenerator emotional(gpt);
std::string empathetic = emotional.generate_response(
    "I'm sad", "empathetic"
);
```

### 摘要生成
```cpp
// 抽取式摘要
ExtractiveSummarizer extractive;
std::string summary = extractive.textrank_summarize(text, 3);

// 生成式摘要
AbstractiveSummarizer abstractive(gpt);
std::string abs_summary = abstractive.summarize(text);

// 查询导向摘要
QueryFocusedSummarizer query_focused(gpt);
std::string query_summary = query_focused.summarize(
    text, "What is AI?"
);
```

### 机器翻译
```cpp
// 神经机器翻译
TranslationConfig config;
config.source_lang = "en";
config.target_lang = "zh";

NeuralMachineTranslation nmt(gpt, config);
auto result = nmt.translate("Hello world");

// 多语言翻译
MultilingualTranslator multilingual(gpt);
auto translations = multilingual.translate_to_multiple(
    "Hello", "en", {"zh", "fr", "es"}
);
```

### 创意写作
```cpp
// 故事生成
StoryGenerator story_gen(gpt);
StoryElement elements;
elements.character = "a knight";
elements.setting = "castle";
std::string story = story_gen.generate_story(elements);

// 诗歌生成
PoetryGenerator poetry_gen(gpt);
std::string haiku = poetry_gen.generate_haiku("spring");

// 代码生成
CodeGenerator code_gen(gpt);
std::string code = code_gen.generate_function(
    "Calculate fibonacci", "python"
);

// 风格迁移
StyleTransferGenerator style_transfer(gpt);
std::string formal = style_transfer.formalize("Hey, what's up?");
```

## 技术特点

1. **多模型支持**: GPT、T5、BART等主流生成模型
2. **灵活解码**: 多种解码策略可选
3. **条件控制**: 支持多种条件约束
4. **质量评估**: 完整的评估指标体系
5. **实用功能**: 涵盖多种实际应用场景

## 编译和使用

```bash
# 编译
cd HaLa/csrc/nlg
mkdir build && cd build
cmake ..
make

# 运行示例
./nlg_examples
```

## 依赖项

- C++17或更高版本
- HaLa核心库
- 标准模板库 (STL)

## 注意事项

1. 模型文件需要单独下载和配置
2. 生成质量依赖于模型质量
3. 某些功能需要GPU加速
4. 注意内存使用和生成速度
5. 建议使用适当的温度和采样参数

## 未来扩展

- [ ] 更多预训练模型支持
- [ ] GPU加速实现
- [ ] 分布式生成
- [ ] 在线学习和微调
- [ ] 更多评估指标
- [ ] 多模态生成支持
