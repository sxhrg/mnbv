# HaLa 国际化 (i18n) 系统

HaLa的完整国际化和本地化支持系统，提供多语言翻译、区域格式化和文化适配功能。

## 支持的语言

- 🇬🇧 English (en)
- 🇨🇳 中文简体 (zh_CN)
- 🇹🇼 中文繁体 (zh_TW)
- 🇯🇵 日本語 (ja)
- 🇰🇷 한국어 (ko)
- 🇩🇪 Deutsch (de)
- 🇫🇷 Français (fr)
- 🇪🇸 Español (es)
- 🇷🇺 Русский (ru)
- 🇧🇷 Português (pt)

## 功能特性

### 翻译管理
- JSON格式的翻译文件
- 嵌套键值结构
- 占位符支持
- 复数形式处理
- 回退机制

### 本地化格式
- 日期和时间格式化
- 数字格式化
- 货币格式化
- 百分比格式化
- 文件大小格式化
- 距离单位转换

### 翻译工具
- 字符串提取工具
- 翻译验证工具
- 覆盖率检查工具
- 结构同步工具
- 命令行界面

### 质量保证
- 完整性验证
- 占位符一致性检查
- 格式验证
- 长度检查
- 自动化测试

## 快速开始

### 安装

```bash
pip install -e ".[dev]"
```

### 基本使用

```python
from hala.i18n import set_locale, get_translator

# 设置语言
set_locale('zh_CN')

# 获取翻译器
t = get_translator()

# 翻译文本
print(t.translate('ui.button.submit'))
# 输出: 提交

# 带参数的翻译
print(t.translate('validation.min_length', min=8))
# 输出: 最小长度为 8 个字符

# 复数形式
print(t.pluralize('time.minutes_ago', count=5))
# 输出: 5 分钟前
```

### 格式化

```python
from hala.i18n import LocaleFormatter
from datetime import datetime

# 创建格式化器
formatter = LocaleFormatter('zh_CN')

# 格式化数字
print(formatter.format_number(1234567.89, decimals=2))
# 输出: 1,234,567.89

# 格式化货币
print(formatter.format_currency(1234.56))
# 输出: ¥1,234.56

# 格式化日期
now = datetime.now()
print(formatter.format_date(now))
# 输出: 2024年04月20日

# 格式化文件大小
print(formatter.format_file_size(1024 * 1024 * 100))
# 输出: 100.00 MB
```

## 命令行工具

### 列出可用语言

```bash
python -m hala.i18n.tools list
```

### 提取可翻译字符串

```bash
python -m hala.i18n.tools extract src/ -o template.json
```

### 验证翻译

```bash
# 验证特定语言
python -m hala.i18n.tools validate -l zh_CN

# 验证所有语言
python -m hala.i18n.tools validate
```

### 检查覆盖率

```bash
python -m hala.i18n.tools coverage
```

输出示例：
```
Translation Coverage Report
======================================================================

Reference Locale: en
Total Locales: 9
Average Coverage: 98.50%

Complete Locales (7): zh_CN, zh_TW, ja, ko, de, fr, es

Incomplete Locales (2): ru, pt

Detailed Coverage:
----------------------------------------------------------------------
✓ zh_CN    100.00% (0 missing)
✓ zh_TW    100.00% (0 missing)
✓ ja       100.00% (0 missing)
✓ ko       100.00% (0 missing)
✓ de       100.00% (0 missing)
✓ fr       100.00% (0 missing)
✓ es       100.00% (0 missing)
✗ ru        95.00% (5 missing)
✗ pt        92.00% (8 missing)
```

### 同步翻译结构

```bash
# 预览更改
python -m hala.i18n.tools sync --dry-run

# 执行同步
python -m hala.i18n.tools sync
```

## 项目结构

```
i18n/
├── __init__.py              # 模块入口
├── core.py                  # 核心翻译引擎
├── loader.py                # 翻译文件加载器
├── formatter.py             # 本地化格式化器
├── validator.py             # 翻译验证器
├── tools.py                 # 命令行工具
├── locales/                 # 翻译文件目录
│   ├── en.json             # 英语（参考）
│   ├── zh_CN.json          # 简体中文
│   ├── zh_TW.json          # 繁体中文
│   ├── ja.json             # 日语
│   ├── ko.json             # 韩语
│   ├── de.json             # 德语
│   ├── fr.json             # 法语
│   ├── es.json             # 西班牙语
│   ├── ru.json             # 俄语
│   └── pt.json             # 葡萄牙语
└── docs/                    # 文档目录
    ├── TRANSLATION_GUIDE.md # 翻译指南
    ├── GLOSSARY.md          # 术语表
    ├── STYLE_GUIDE.md       # 风格指南
    └── CONTRIBUTING.md      # 贡献流程
```

## 翻译文件格式

翻译文件采用JSON格式，使用嵌套结构组织：

```json
{
  "ui": {
    "button": {
      "submit": "提交",
      "cancel": "取消"
    },
    "message": {
      "success": "操作成功",
      "error": "发生错误"
    }
  },
  "validation": {
    "required": "此字段为必填项",
    "min_length": "最小长度为 {min} 个字符"
  }
}
```

### 占位符

使用 `{variable}` 格式的占位符：

```json
{
  "greeting": "你好，{username}！",
  "range": "值必须在 {min} 到 {max} 之间"
}
```

### 复数形式

不同语言有不同的复数规则：

```json
{
  "time": {
    "minutes_ago": "{count} 分钟前",
    "hours_ago": "{count} 小时前"
  }
}
```

## API 文档

### I18n 类

主要的国际化类，管理翻译和语言设置。

```python
from hala.i18n import I18n

# 创建实例
i18n = I18n(default_locale='en', fallback_locale='en')

# 加载翻译
i18n.load_from_directory('locales/')

# 设置语言
i18n.set_locale('zh_CN')

# 翻译
text = i18n.translate('ui.button.submit')
```

### LocaleFormatter 类

本地化格式化器，处理日期、数字、货币等格式。

```python
from hala.i18n import LocaleFormatter

formatter = LocaleFormatter('zh_CN')

# 格式化数字
formatter.format_number(1234.56)

# 格式化货币
formatter.format_currency(100.00)

# 格式化日期
formatter.format_date(datetime.now())
```

### TranslationValidator 类

翻译验证器，检查翻译质量和完整性。

```python
from hala.i18n import TranslationValidator

validator = TranslationValidator()

# 验证完整性
issues = validator.validate_completeness(
    'en', 'zh_CN', 
    en_translations, 
    zh_translations
)

# 验证占位符
issues = validator.validate_placeholders(translations, 'zh_CN')

# 计算覆盖率
coverage = validator.calculate_coverage(
    reference_translations, 
    target_translations
)
```

## 贡献翻译

我们欢迎翻译贡献！请查看以下文档：

1. [翻译指南](docs/TRANSLATION_GUIDE.md) - 详细的翻译规范和流程
2. [术语表](docs/GLOSSARY.md) - 标准术语翻译
3. [风格指南](docs/STYLE_GUIDE.md) - 翻译风格规范
4. [贡献流程](docs/CONTRIBUTING.md) - 如何贡献翻译

### 快速贡献步骤

1. Fork项目
2. 创建翻译分支：`git checkout -b i18n/update-chinese`
3. 编辑翻译文件：`i18n/locales/zh_CN.json`
4. 验证翻译：`python -m hala.i18n.tools validate -l zh_CN`
5. 提交更改：`git commit -m "i18n(zh_CN): Update translations"`
6. 推送分支：`git push origin i18n/update-chinese`
7. 创建Pull Request

## 最佳实践

### 翻译原则
- 准确性：确保翻译准确传达原文含义
- 自然性：使用目标语言的自然表达
- 一致性：保持术语和风格的统一
- 简洁性：避免冗长的表达

### 代码中使用
```python
# 推荐：使用翻译键
t.translate('ui.button.submit')

# 避免：硬编码文本
print("提交")  # 不要这样做

# 推荐：提供默认值
t.translate('new.key', default='Default Text')

# 推荐：使用占位符
t.translate('greeting', username='Alice')
```

### 性能优化
```python
# 在应用启动时加载翻译
i18n = get_translator()
i18n.load_from_directory('locales/')

# 缓存翻译器实例
translator = get_translator()

# 批量翻译
keys = ['ui.button.submit', 'ui.button.cancel']
translations = {key: translator.translate(key) for key in keys}
```

## 测试

### 运行测试

```bash
# 运行所有i18n测试
pytest tests/test_i18n.py

# 运行特定测试
pytest tests/test_i18n.py::test_translation

# 运行覆盖率测试
pytest --cov=hala.i18n tests/test_i18n.py
```

### 测试示例

```python
import pytest
from hala.i18n import I18n, set_locale, get_translator

def test_translation():
    i18n = I18n()
    i18n.load_from_directory('i18n/locales/')
    i18n.set_locale('zh_CN')
    
    assert i18n.translate('ui.button.submit') == '提交'
    assert i18n.translate('ui.button.cancel') == '取消'

def test_placeholder():
    i18n = I18n()
    i18n.load_from_directory('i18n/locales/')
    i18n.set_locale('zh_CN')
    
    result = i18n.translate('validation.min_length', min=8)
    assert result == '最小长度为 8 个字符'

def test_fallback():
    i18n = I18n(fallback_locale='en')
    i18n.load_from_directory('i18n/locales/')
    i18n.set_locale('zh_CN')
    
    # 如果中文翻译不存在，应该回退到英文
    result = i18n.translate('nonexistent.key')
    assert result is not None
```

## 常见问题

### Q: 如何添加新语言？
A: 
1. 复制 `en.json` 作为模板
2. 重命名为新语言代码（如 `it.json`）
3. 翻译所有内容
4. 在 `core.py` 的 `supported_locales` 中添加语言代码
5. 运行验证工具

### Q: 如何处理缺失的翻译？
A: 系统会自动回退到默认语言（通常是英语）。

### Q: 占位符可以使用中文吗？
A: 不可以，占位符必须保持英文，以确保跨语言一致性。

### Q: 如何处理复数形式？
A: 使用 `pluralize()` 方法，系统会根据语言规则自动选择正确的形式。

### Q: 翻译文件可以使用其他格式吗？
A: 支持JSON、PO（gettext）和YAML格式。推荐使用JSON。

## 许可证

本项目遵循与HaLa主项目相同的许可证。详见 [LICENSE](../LICENSE)。

## 联系方式

- GitHub Issues: https://github.com/your-org/HaLa/issues
- 邮件列表: translations@hala-project.org
- 文档: https://docs.hala-project.org/i18n

## 致谢

感谢所有翻译贡献者的辛勤工作！

查看完整的贡献者列表：[CONTRIBUTORS.md](../CONTRIBUTORS.md)
