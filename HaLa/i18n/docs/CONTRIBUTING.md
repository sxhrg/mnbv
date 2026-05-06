# HaLa 翻译贡献流程

感谢您对HaLa项目翻译工作的关注！本文档将指导您如何为HaLa项目贡献翻译。

## 目录

1. [开始之前](#开始之前)
2. [贡献流程](#贡献流程)
3. [翻译任务](#翻译任务)
4. [审核流程](#审核流程)
5. [常见问题](#常见问题)

## 开始之前

### 准备工作

1. **了解项目**
   - 阅读[README.md](../../README.md)了解HaLa项目
   - 浏览项目文档和示例
   - 理解项目的目标用户和使用场景

2. **学习翻译规范**
   - 阅读[翻译指南](TRANSLATION_GUIDE.md)
   - 查看[术语表](GLOSSARY.md)
   - 了解[风格指南](STYLE_GUIDE.md)

3. **设置开发环境**
   ```bash
   # 克隆项目
   git clone https://github.com/your-org/HaLa.git
   cd HaLa
   
   # 安装依赖
   pip install -e ".[dev]"
   
   # 验证安装
   python -m hala.i18n.tools list
   ```

### 技能要求

- 精通目标语言（母语水平）
- 良好的英语阅读能力
- 基本的Git使用知识
- 了解JSON格式
- （可选）科学计算或技术背景

## 贡献流程

### 1. 选择翻译任务

#### 查看现有任务
访问[GitHub Issues](https://github.com/your-org/HaLa/issues)，查找标签为`i18n`或`translation`的任务。

#### 创建新任务
如果您想翻译新的语言或更新现有翻译：

1. 在GitHub上创建新Issue
2. 使用标题格式：`[i18n] 语言名称 - 任务描述`
3. 说明您计划翻译的内容和预计完成时间

**示例：**
```
标题: [i18n] Japanese - Update UI translations
描述: 
I would like to update the Japanese translations for the UI components.
Estimated completion: 2 weeks
```

#### 认领任务
在Issue中评论表示您想要认领该任务：
```
I would like to work on this translation task.
```

等待维护者确认后开始工作。

### 2. 创建工作分支

```bash
# 确保主分支是最新的
git checkout main
git pull origin main

# 创建新分支
git checkout -b i18n/update-japanese

# 分支命名规范：
# i18n/add-{language}      - 添加新语言
# i18n/update-{language}   - 更新现有翻译
# i18n/fix-{language}      - 修复翻译问题
```

### 3. 进行翻译

#### 检查当前状态
```bash
# 查看翻译覆盖率
python -m hala.i18n.tools coverage

# 查看特定语言的问题
python -m hala.i18n.tools validate -l ja
```

#### 编辑翻译文件
翻译文件位于 `i18n/locales/` 目录：

```bash
# 编辑翻译文件
vim i18n/locales/ja.json

# 或使用您喜欢的编辑器
code i18n/locales/ja.json
```

#### 翻译技巧

1. **使用参考翻译**
   - 查看英文原文（en.json）
   - 参考其他语言的翻译
   - 查阅术语表

2. **保持结构一致**
   ```json
   {
     "ui": {
       "button": {
         "submit": "送信",
         "cancel": "キャンセル"
       }
     }
   }
   ```

3. **处理占位符**
   ```json
   {
     "validation": {
       "min_length": "最小長は {min} 文字です"
     }
   }
   ```

4. **注意文本长度**
   - UI按钮文本要简短
   - 错误消息要清晰完整
   - 考虑不同语言的长度差异

#### 同步结构
如果英文版本添加了新的键：

```bash
# 同步结构（添加缺失的键）
python -m hala.i18n.tools sync -r en --dry-run

# 确认无误后执行
python -m hala.i18n.tools sync -r en
```

### 4. 验证翻译

#### 运行验证工具
```bash
# 验证翻译
python -m hala.i18n.tools validate -l ja

# 检查覆盖率
python -m hala.i18n.tools coverage
```

#### 手动检查
- [ ] 所有键都已翻译
- [ ] 占位符保持不变
- [ ] 标点符号正确
- [ ] 无拼写错误
- [ ] 术语使用一致
- [ ] 风格统一

#### 测试翻译
```python
# 在Python中测试
from hala.i18n import set_locale, get_translator

set_locale('ja')
t = get_translator()

print(t.translate('ui.button.submit'))
# 应输出: 送信
```

### 5. 提交更改

#### 提交代码
```bash
# 查看更改
git status
git diff i18n/locales/ja.json

# 添加文件
git add i18n/locales/ja.json

# 提交（使用规范的提交消息）
git commit -m "i18n(ja): Update UI button translations

- Update all button labels
- Fix placeholder formatting
- Improve consistency with terminology"

# 推送到远程
git push origin i18n/update-japanese
```

#### 提交消息规范
```
i18n(语言代码): 简短描述

详细说明：
- 更改内容1
- 更改内容2
- 更改内容3

Closes #issue_number
```

**示例：**
```
i18n(zh_CN): Add missing error messages

- Add network error messages
- Add validation error messages
- Update terminology for consistency

Closes #123
```

### 6. 创建Pull Request

#### 在GitHub上创建PR

1. 访问项目的GitHub页面
2. 点击"Pull requests" → "New pull request"
3. 选择您的分支
4. 填写PR信息

#### PR标题格式
```
[i18n] 语言名称: 简短描述
```

**示例：**
```
[i18n] Japanese: Update UI translations
[i18n] Chinese (Simplified): Add missing error messages
[i18n] German: Fix terminology consistency
```

#### PR描述模板
```markdown
## 翻译语言
Japanese (ja)

## 更改类型
- [ ] 新增翻译
- [x] 更新现有翻译
- [ ] 修复翻译错误
- [ ] 改进翻译质量

## 更改内容
- 更新了所有UI按钮的翻译
- 修正了占位符格式问题
- 改进了术语一致性

## 翻译覆盖率
- 之前: 85%
- 之后: 100%

## 验证结果
```bash
$ python -m hala.i18n.tools validate -l ja
✓ ja is valid

$ python -m hala.i18n.tools coverage
ja: 100.00% (0 missing)
```

## 检查清单
- [x] 阅读了翻译指南
- [x] 遵循了术语表
- [x] 通过了验证工具
- [x] 测试了翻译效果
- [x] 提交消息符合规范

## 相关Issue
Closes #123

## 额外说明
无
```

### 7. 代码审核

#### 审核流程
1. 维护者会审核您的PR
2. 可能会提出修改建议
3. 根据反馈进行修改
4. 再次提交审核

#### 响应反馈
```bash
# 根据反馈修改
vim i18n/locales/ja.json

# 提交修改
git add i18n/locales/ja.json
git commit -m "i18n(ja): Address review feedback

- Fix terminology as suggested
- Improve button text length"

# 推送更新
git push origin i18n/update-japanese
```

#### 审核标准
- 翻译准确性
- 术语一致性
- 风格统一性
- 技术正确性
- 文化适配性

### 8. 合并和发布

PR被批准后：
1. 维护者会合并您的PR
2. 翻译会包含在下一个版本中
3. 您的贡献会被记录在CONTRIBUTORS.md中

## 翻译任务

### 优先级

#### 高优先级
- UI界面文本
- 错误消息
- 验证消息
- 核心功能文档

#### 中优先级
- 教程和示例
- API文档
- 帮助文本

#### 低优先级
- 高级功能文档
- 开发者文档
- 注释

### 任务类型

#### 1. 新增语言
为HaLa添加新的语言支持。

**步骤：**
1. 复制en.json作为模板
2. 翻译所有内容
3. 运行验证工具
4. 提交PR

#### 2. 更新翻译
更新现有语言的翻译。

**步骤：**
1. 检查覆盖率
2. 翻译缺失的内容
3. 改进现有翻译
4. 提交PR

#### 3. 修复问题
修复翻译中的错误。

**步骤：**
1. 确认问题
2. 修正错误
3. 验证修复
4. 提交PR

#### 4. 改进质量
提高翻译质量和一致性。

**步骤：**
1. 审查现有翻译
2. 改进表达
3. 统一术语
4. 提交PR

## 审核流程

### 审核者职责

#### 翻译审核者
- 检查翻译准确性
- 验证术语一致性
- 确保风格统一
- 测试翻译效果

#### 技术审核者
- 验证技术准确性
- 检查占位符和格式
- 运行自动化测试
- 确保代码质量

### 审核清单

#### 内容审核
- [ ] 翻译准确，无遗漏
- [ ] 术语使用正确
- [ ] 风格符合指南
- [ ] 文化适配恰当

#### 技术审核
- [ ] JSON格式正确
- [ ] 占位符保持不变
- [ ] 通过验证工具
- [ ] 无语法错误

#### 质量审核
- [ ] 表达自然流畅
- [ ] 长度适当
- [ ] 标点符号正确
- [ ] 无拼写错误

## 常见问题

### Q: 我不熟悉Git，可以贡献翻译吗？
A: 可以！您可以：
1. 在Issue中直接提供翻译文本
2. 通过邮件发送翻译文件
3. 学习基本的Git操作（推荐）

### Q: 翻译需要多长时间？
A: 取决于内容量：
- 小更新：几小时
- 完整UI翻译：1-2周
- 新增语言：2-4周

### Q: 我可以使用机器翻译吗？
A: 机器翻译可以作为参考，但必须：
- 人工审核和修正
- 确保准确性和自然性
- 遵循术语表和风格指南

### Q: 如何处理不确定的翻译？
A: 
1. 查阅术语表和参考资源
2. 在PR中标注不确定的部分
3. 向审核者或社区寻求帮助
4. 参考其他项目的翻译

### Q: 翻译被拒绝了怎么办？
A: 
1. 仔细阅读审核意见
2. 根据反馈进行修改
3. 如有疑问，与审核者沟通
4. 重新提交审核

### Q: 我可以同时翻译多个语言吗？
A: 可以，但建议：
1. 一次专注于一个语言
2. 确保质量而非数量
3. 分别创建PR

### Q: 如何成为翻译审核者？
A: 
1. 持续贡献高质量翻译
2. 熟悉项目和翻译规范
3. 向维护者申请
4. 通过审核者培训

## 获取帮助

### 资源
- [翻译指南](TRANSLATION_GUIDE.md)
- [术语表](GLOSSARY.md)
- [风格指南](STYLE_GUIDE.md)
- [GitHub Issues](https://github.com/your-org/HaLa/issues)

### 联系方式
- GitHub Issues: 提问和讨论
- 邮件列表: translations@hala-project.org
- 社区论坛: https://community.hala-project.org

### 社区
加入我们的翻译社区：
- Discord: #translations频道
- Slack: #i18n频道
- 定期翻译会议（每月第一个周五）

## 致谢

感谢所有翻译贡献者的辛勤工作！您的贡献让HaLa能够服务全球用户。

查看完整的贡献者列表：[CONTRIBUTORS.md](../../CONTRIBUTORS.md)

## 许可证

翻译内容遵循与项目相同的许可证：[LICENSE](../../LICENSE)
