# 13 — URL 启动缺口修复（微规格）

## 1. 背景

agents.md §3.1 Must 列表要求"MUST 支持启动配置好的应用 / 文件夹 / 文档 / URL"。
阶段 2 规格落地时 targetType 只实现了 `exe/folder/file/lnk`，URL 被遗漏；
阶段 2 验收也未覆盖。本规格补全该缺口（属 §3.1 范围内补漏，非扩 scope）。

## 2. 行为规格

| 项 | 规格 |
|---|---|
| targetType 白名单 | 新增 `url`（AppConfig.cpp `isLaunchTargetType`） |
| 加载校验 | target 非空（trim 后）；**跳过** `QFileInfo::exists` 文件存在检查（URL 非文件系统路径） |
| 执行 | `QDesktopServices::openUrl(QUrl(target))`，scheme 为空（如 `github.com`）时自动补 `https://` 前缀 |
| 默认配置 | `writeDefault` 追加 URL 示例扇区（GitHub 主页），新装用户可见用法示范 |

补 scheme 放在**执行期**而非加载期：`load()` 保持纯校验不改写用户数据。

## 3. 验收测试

| 编号 | 场景 | 预期 |
|---|---|---|
| T-U1 | 配置 `targetType: "url", target: "https://github.com"`，点击扇区 | 默认浏览器打开 GitHub |
| T-U2 | `target: "github.com"`（无 scheme） | 打开 `https://github.com` |
| T-U3 | 未知 targetType（如 `"gopher"`） | 仍 exit 2（白名单回归） |
| T-U4 | 原有 exe/folder/file/lnk 扇区 | 行为不变（回归） |

T-U1/T-U2 需人工确认浏览器行为；T-U3/T-U4 可自动化自测。

## 4. 影响范围

- `src/config/AppConfig.cpp`：白名单 + 存在性检查分支 + 默认配置
- `src/app/SectorAction.cpp`：url 执行分支
- 用户已有 config.json 不受影响（手动追加 url 扇区即可使用）

## 5. 已知限制

- `file://` 形式的本地文件 URL 不做特殊处理（本地文件请用 `file` targetType）
- 非常规 scheme（`mailto:` 等）依赖系统协议处理器，openUrl 失败返回 false
  并记日志，不崩溃不静默
