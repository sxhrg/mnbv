# HaLa i18n 快速入门指南

5分钟快速上手HaLa国际化系统。

## 安装

```bash
# 安装HaLa（包含i18n模块）
pip install -e ".[dev]"
```

## 基础使用

### 1. 简单翻译

```python
from hala.i18n import set_locale, get_translator

# 设置语言为中文
set_locale('zh_CN')

# 获取翻译器
t = get_translator()

# 加载翻译文件
t.load_from_directory('i18n/locales/')

# 翻译文本
print(t.translate('ui.button.submit'))  # 输出: 提交
print(t.translate('ui.button.cancel'))  # 输出: 取消
```

### 2. 带参数的翻译

```python
# 使用占位符
message = t.translate('validation.min_length', min=8)
print(message)  # 输出: 最小长度为 8 个字符
```

### 3. 切换语言

```python
# 切换到日语
set_locale('ja')
print(t.translate('ui.button.submit'))  # 输出: 送信

# 切换到英语
set_locale('en')
print(t.translate('ui.button.submit'))  # 输出: Submit
```

## 格式化

### 数字格式化

```python
from hala.i18n import LocaleFormatter

# 中文格式
formatter = LocaleFormatter('zh_CN')
print(formatter.format_number(1234567.89))  # 1,234,567.89

# 德语格式
formatter = LocaleFormatter('de')
print(formatter.format_number(1234567.89))  # 1.234.567,89
```

### 货币格式化

```python
formatter = LocaleFormatter('zh_CN')
print(formatter.format_currency(1234.56))  # ¥1,234.56

formatter = LocaleFormatter('en')
print(formatter.format_currency(1234.56))  # $1,234.56
```

### 日期格式化

```python
from datetime import datetime

formatter = LocaleFormatter('zh_CN')
now = datetime.now()
print(formatter.format_date(now))  # 2024年04月20日
```

## 命令行工具

### 查看可用语言

```bash
python -m hala.i18n.tools list
```

### 检查翻译覆盖率

```bash
python -m hala.i18n.tools coverage
```

输出：
```
Translation Coverage Report
======================================================================
Reference Locale: en
Total Locales: 9
Average Coverage: 100.00%

Complete Locales (9): zh_CN, zh_TW, ja, ko, de, fr, es, ru, pt
```

### 验证翻译

```bash
# 验证特定语言
python -m hala.i18n.tools validate -l zh_CN

# 验证所有语言
python -m hala.i18n.tools validate
```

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

## 常用翻译键

### UI按钮
```python
t.translate('ui.button.submit')    # 提交
t.translate('ui.button.cancel')    # 取消
t.translate('ui.button.save')      # 保存
t.translate('ui.button.delete')    # 删除
```

### 错误消息
```python
t.translate('error.network')       # 网络错误
t.translate('error.server')        # 服务器错误
t.translate('error.validation')    # 验证错误
```

### 验证消息
```python
t.translate('validation.required')              # 必填项
t.translate('validation.email')                 # 邮箱格式
t.translate('validation.min_length', min=8)     # 最小长度
```

## 下一步

- 📖 阅读[完整文档](README.md)
- 📝 查看[翻译指南](docs/TRANSLATION_GUIDE.md)
- 🔧 了解[命令行工具](README.md#命令行工具)
- 💡 查看[示例代码](examples/basic_usage.py)
- 🤝 参与[翻译贡献](docs/CONTRIBUTING.md)

## 获取帮助

- GitHub Issues: https://github.com/your-org/HaLa/issues
- 文档: [README.md](README.md)
- 示例: [examples/basic_usage.py](examples/basic_usage.py)

## 快速参考

### Python API
```python
from hala.i18n import (
    set_locale,           # 设置语言
    get_locale,           # 获取当前语言
    get_translator,       # 获取翻译器
    LocaleFormatter,      # 格式化器
    TranslationValidator  # 验证器
)
```

### CLI命令
```bash
python -m hala.i18n.tools list      # 列出语言
python -m hala.i18n.tools coverage  # 检查覆盖率
python -m hala.i18n.tools validate  # 验证翻译
python -m hala.i18n.tools sync      # 同步结构
python -m hala.i18n.tools extract   # 提取字符串
```

---

**提示**: 运行 `python i18n/examples/basic_usage.py` 查看完整示例！
