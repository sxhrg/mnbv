# HaLa 国际化翻译指南

本指南为HaLa项目的翻译贡献者提供详细的翻译规范和最佳实践。

## 目录

1. [翻译原则](#翻译原则)
2. [翻译流程](#翻译流程)
3. [翻译规范](#翻译规范)
4. [质量保证](#质量保证)
5. [工具使用](#工具使用)

## 翻译原则

### 准确性
- 确保翻译准确传达原文含义
- 保持技术术语的一致性
- 不要添加或删除原文中没有的信息

### 自然性
- 使用目标语言的自然表达方式
- 避免直译导致的生硬表达
- 考虑目标文化的语言习惯

### 一致性
- 在整个项目中保持术语翻译的一致性
- 遵循已建立的术语表
- 保持风格和语气的统一

### 简洁性
- 尽可能保持翻译简洁明了
- 避免冗长的表达
- 注意UI文本的长度限制

## 翻译流程

### 1. 准备工作

```bash
# 克隆项目
git clone <repository-url>
cd HaLa

# 安装依赖
pip install -e ".[dev]"

# 检查当前翻译覆盖率
python -m hala.i18n.tools coverage
```

### 2. 创建翻译分支

```bash
# 创建新分支
git checkout -b i18n/update-zh-cn

# 或者针对特定语言
git checkout -b i18n/add-japanese
```

### 3. 翻译文件

翻译文件位于 `i18n/locales/` 目录：

```
i18n/locales/
├── en.json      # 英语（参考）
├── zh_CN.json   # 简体中文
├── zh_TW.json   # 繁体中文
├── ja.json      # 日语
├── ko.json      # 韩语
├── de.json      # 德语
├── fr.json      # 法语
├── es.json      # 西班牙语
├── ru.json      # 俄语
└── pt.json      # 葡萄牙语
```

### 4. 翻译格式

JSON文件采用嵌套结构：

```json
{
  "ui": {
    "button": {
      "submit": "提交",
      "cancel": "取消"
    }
  },
  "error": {
    "network": "网络错误，请检查您的连接。"
  }
}
```

### 5. 占位符处理

保持占位符不变：

```json
{
  "validation": {
    "min_length": "最小长度为 {min} 个字符",
    "max_length": "最大长度为 {max} 个字符"
  }
}
```

### 6. 验证翻译

```bash
# 验证特定语言
python -m hala.i18n.tools validate -l zh_CN

# 验证所有语言
python -m hala.i18n.tools validate

# 检查覆盖率
python -m hala.i18n.tools coverage
```

### 7. 提交翻译

```bash
# 添加更改
git add i18n/locales/zh_CN.json

# 提交
git commit -m "i18n: Update Chinese (Simplified) translations"

# 推送
git push origin i18n/update-zh-cn
```

### 8. 创建Pull Request

在GitHub上创建Pull Request，描述：
- 翻译的语言
- 翻译的内容范围
- 任何需要注意的特殊情况

## 翻译规范

### 术语翻译

参考[术语表](GLOSSARY.md)获取标准术语翻译。

常见术语示例：

| 英文 | 中文 | 日语 | 韩语 |
|------|------|------|------|
| Dashboard | 仪表板 | ダッシュボード | 대시보드 |
| Settings | 设置 | 設定 | 설정 |
| Project | 项目 | プロジェクト | 프로젝트 |
| Task | 任务 | タスク | 작업 |

### 标点符号

#### 中文
- 使用中文标点符号：，。！？
- 英文和数字前后不加空格
- 省略号使用：...

#### 日语
- 使用日语标点符号：、。！？
- 句末使用句号：。
- 问句使用问号：？

#### 韩语
- 使用韩语标点符号
- 句末使用句号：。
- 保持适当的敬语形式

### 数字和单位

#### 数字格式
- 英语：1,000.50
- 中文：1,000.50
- 德语：1.000,50
- 法语：1 000,50

#### 单位翻译
- 保持国际单位制（SI）
- 根据地区习惯调整（如英制单位）

### 日期和时间

#### 日期格式
- 英语：MM/DD/YYYY (12/31/2023)
- 中文：YYYY年MM月DD日 (2023年12月31日)
- 日语：YYYY年MM月DD日 (2023年12月31日)
- 德语：DD.MM.YYYY (31.12.2023)

#### 时间格式
- 英语：12-hour (3:30 PM)
- 中文：24-hour (15:30)
- 日语：24-hour (15:30)

### 货币符号

根据地区使用适当的货币符号：
- 美元：$100.00
- 人民币：¥100.00
- 欧元：100,00 € (德语/法语)
- 日元：¥100

## 质量保证

### 自检清单

翻译完成后，请检查：

- [ ] 所有键值都已翻译
- [ ] 占位符保持不变
- [ ] 没有拼写错误
- [ ] 标点符号正确
- [ ] 术语使用一致
- [ ] 语气和风格统一
- [ ] 文本长度适当（特别是UI文本）
- [ ] 通过验证工具检查

### 验证工具

```bash
# 完整性检查
python -m hala.i18n.tools validate -l zh_CN

# 覆盖率检查
python -m hala.i18n.tools coverage

# 同步结构（添加缺失的键）
python -m hala.i18n.tools sync --dry-run
```

### 常见问题

#### 1. 占位符不匹配

错误示例：
```json
// 英文
"min_length": "Minimum length is {min} characters"

// 错误的中文翻译
"min_length": "最小长度为 {minimum} 个字符"
```

正确示例：
```json
"min_length": "最小长度为 {min} 个字符"
```

#### 2. 前后空格

错误示例：
```json
"submit": " 提交 "  // 有多余空格
```

正确示例：
```json
"submit": "提交"
```

#### 3. 未翻译的字符串

错误示例：
```json
"new_feature": "new_feature"  // 与键名相同
```

正确示例：
```json
"new_feature": "新功能"
```

## 工具使用

### 命令行工具

HaLa提供了完整的翻译管理工具：

```bash
# 列出所有可用语言
python -m hala.i18n.tools list

# 提取可翻译字符串
python -m hala.i18n.tools extract src/ -o template.json

# 验证翻译
python -m hala.i18n.tools validate -l zh_CN -r en

# 检查覆盖率
python -m hala.i18n.tools coverage -r en

# 同步结构
python -m hala.i18n.tools sync -r en
```

### Python API

在代码中使用翻译：

```python
from hala.i18n import get_translator, set_locale

# 设置语言
set_locale('zh_CN')

# 获取翻译器
t = get_translator()

# 翻译文本
text = t.translate('ui.button.submit')
# 输出: "提交"

# 带参数的翻译
text = t.translate('validation.min_length', min=8)
# 输出: "最小长度为 8 个字符"

# 复数形式
text = t.pluralize('time.minutes_ago', count=5)
# 输出: "5 分钟前"
```

## 文化适配

### 考虑因素

1. **文化敏感性**
   - 避免文化冲突的表达
   - 尊重当地习俗和禁忌
   - 使用适当的敬语和称谓

2. **本地化偏好**
   - 日期和时间格式
   - 数字和货币格式
   - 度量单位（公制/英制）
   - 颜色和图标含义

3. **法律要求**
   - 隐私政策翻译
   - 使用条款翻译
   - 合规性声明

### 地区特定指南

#### 中文（简体）
- 使用简体字
- 避免港台用语
- 使用大陆习惯表达

#### 中文（繁体）
- 使用繁体字
- 可使用台湾或香港用语
- 注意地区差异

#### 日语
- 使用适当的敬语
- 平假名、片假名、汉字混用
- 注意长音符号

#### 韩语
- 使用适当的敬语（합니다体）
- 汉字词和固有词平衡
- 注意空格规则

## 获取帮助

如有疑问，请：

1. 查看[术语表](GLOSSARY.md)
2. 查看[风格指南](STYLE_GUIDE.md)
3. 在GitHub Issues中提问
4. 联系翻译团队

## 贡献者

感谢所有翻译贡献者！

查看完整的贡献者列表：[CONTRIBUTORS.md](../CONTRIBUTORS.md)

## 许可证

翻译内容遵循与项目相同的许可证。
