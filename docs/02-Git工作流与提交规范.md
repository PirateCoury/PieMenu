# 02 · Git 工作流与提交规范

## 1. 仓库当前配置

- `main` 为默认分支（个人项目：单主干 + 短命特性分支）。
- `commit.template` 已指向 `.gitmessage`：执行 `git commit`（不带 -m）时模板自动加载，
  井号开头的行会被 git 自动丢弃。
- `core.quotepath=false`：中文文件名在 `git status` / `git log` 中正常显示。
- **换机器或重新克隆后**只需补一条：`git config commit.template .gitmessage`

## 2. 提交消息规范

格式：`<type>(<scope>): <subject>`，subject 与 body 之间空一行。

### 2.1 type 对照表

| type | 用途 | 本项目示例 |
|---|---|---|
| feat | 新功能（用户可感知） | `feat(menu): Add sector highlight on hover` |
| fix | 修复缺陷 | `fix(platform): Record foreground window first` |
| docs | 仅文档 | `docs: Add SMTC session matching notes` |
| build | 构建/脚本/依赖 | `build: Add windeployqt runtime collection` |
| refactor | 重构（不改行为） | `refactor(util): Extract sector hit testing` |
| perf | 性能优化 | `perf(menu): Remove sector gaps at high DPI` |
| test | 测试 | `test(util): Add polar angle mapping cases` |
| chore | 杂项维护 | `chore: Update .gitignore for dist` |

scope 建议值：`menu` `platform` `config` `app` `build` `docs`。

### 2.2 subject 硬规则（与全局个人规范一致）

1. ≤ 50 字符；首词大写；祈使句（Add / Fix，不是 Added / Fixes）；结尾无标点。
2. 说"做了什么"，不罗列改了哪些文件（文件清单 diff 里有，不必重复）。
3. body 只在解释**为什么**有价值时才写；每行 ≤ 72 字符；与 subject 空行分隔。
4. body 里不要复述 subject 已表达的信息。

### 2.3 正反例

```text
# ✗ 坏
update                    # 说了等于没说
fix bug                   # 哪个 bug？修成了什么样？
feat: 增加了一个新功能    # 什么功能？
Refactored the ui code    # 过去式 + 含糊

# ✓ 好
feat(menu): Add sector highlight on hover
fix(platform): Record foreground window before menu focus
docs: Add Qt memory model tutorial
build: Add one-click package script with windeployqt
```

判断标准：三个月后只看 `git log --oneline`，能否还原出项目演进史。

## 3. 提交粒度与时机

- 一次提交 = 一个**能编译**的完整小步（一个功能点 / 一个修复 / 一份文档）。
- 每完成一个阶段切片就提交，绝不攒出"周级巨型提交"。
- 提交前自查：`git --no-pager diff --staged`（看暂存了什么）、
  `git status`（防误提交临时文件）。
- 阶段完成（agents.md §5 对应验收标准可验证）→ 打 tag：`git tag v0.2.0`。

## 4. 分支策略（个人项目轻量流）

```text
main          ──●──────●──────●──→   始终保持可编译可运行
                 \      \
feature/phase0-hotkey-dpi   ●─●─→      验证切片，完成后合回 main 并删分支
feature/phase1-piemenu         ●─●─●─→
```

- 每个阶段一个分支：`feature/phase<N>-<主题>`，验收通过后合回 main。
- 实验性想法：`experiment/xxx`，确认无用直接删，不合入。
- main 上禁止直接做大改动（文档/配置小修除外）。

## 5. 危险命令警示

| 命令 | 风险 |
|---|---|
| `git reset --hard` | 丢弃未提交改动且不可恢复；个人项目也建议先 `git stash` |
| `git push --force` | 覆盖远端历史；单人仓库也用 `--force-with-lease` 更安全 |
| `git checkout -- .` | 丢弃工作区所有修改；先 `git stash` 保命 |

## 6. 速查

```bash
git --no-pager log --oneline -n 10   # 看最近提交
git --no-pager diff --staged         # 提交前自查
git stash / git stash pop            # 临时藏起半成品
git commit                           # 弹模板写消息（推荐，可写 body）
git commit -m "feat(menu): Add ..."  # 快速提交（无 body）
git tag v0.1.0                       # 阶段验收后打 tag
```
