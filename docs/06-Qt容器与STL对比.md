# 06 · Qt 容器与 STL：数据到底怎么存、怎么复制

> 你在 Python 里随手用的 list / dict / set，在 C++ 里分裂成两个家族：
> Qt 容器（与 Qt API 咬合紧密）和 STL 容器（语言标准件）。
> 本篇讲清它们怎么存数据、复制成本多少、什么时候用谁。

---

## 1. 先分清两族

| 需求 | Qt 家族 | STL 家族 |
|---|---|---|
| 动态数组 | `QList<T>`（Qt6 = 原 QVector） | `std::vector<T>` |
| 键值映射（有序） | `QMap<K,V>`（按 key 排序） | `std::map<K,V>` |
| 键值映射（快查） | `QHash<K,V>` | `std::unordered_map<K,V>` |
| 去重集合 | `QSet<T>` / `QMultiHash` | `std::set<T>` / `std::unordered_set` |
| 字符串 | `QString` / `QStringList` | `std::string` |
| 字节流 | `QByteArray` | `std::vector<char>` / `std::span` |

类比：Qt 容器 = 品牌全家桶（和 Qt API 咬合紧密、自带 COW 优化）；
STL = 通用标准件（到处能用、语义朴素、零魔法）。

## 2. 内存布局：连续存储 vs 节点存储

| 容器 | 内存布局 | 随机访问 | 中间插入 | 查找 |
|---|---|---|---|---|
| QList / vector | **连续内存** | O(1)（下标） | O(n)（后面全挪） | 线性 / 二分（需先排序） |
| QMap / map | 红黑树（节点+指针） | O(log n) | O(log n) | O(log n)，**遍历天然有序** |
| QHash / unordered_map | 哈希桶（数组+链） | — | O(1) 均摊 | **O(1) 均摊**，遍历无序 |

**选型口诀：**

- 顺序遍历为主、末尾增删 → QList/vector（缓存友好：连续内存让 CPU 缓存命中率极高）
- 要按键有序遍历（如按名字排好的列表）→ QMap
- 只求快查快判（如 SourceAppId → 扇区配置的映射，阶段 3 用）→ QHash
- 存数值对（坐标、角度）→ 直接 `struct { qreal x; qreal y; };` 或 QPair

## 3. 复制成本：值语义 + COW（对应 docs/03 第 5 节）

```cpp
QList<int> a = {1, 2, 3};
QList<int> b = a;        // O(1)：共享数据，引用计数 +1（COW）
b[0] = 99;               // 写时才真正复制（detach），b 独享新数据
                         // a 仍是 {1,2,3}
```

```cpp
std::vector<int> a = {1, 2, 3};
std::vector<int> b = a;  // 立刻深拷贝，3 个 int 真的复制了一份
b[0] = 99;               // a 不受影响（本来就没共享过）
```

| | Qt 容器 | std 容器（C++11 后） |
|---|---|---|
| 拷贝 | O(1) 浅拷贝，写时深拷贝 | 立刻深拷贝 |
| 传参 | `const QList<T>&` / 按值都便宜 | 按值有拷贝成本 → 用 `const&` |
| 线程安全 | 引用计数是原子的，共享读安全 | 无共享概念 |

**为什么 std::string 不做 COW？** C++11 起标准禁止（多线程下引用计数的
同步开销和语义坑太大）。所以 std::string 拷贝永远真拷贝——这是两族
最本质的差异之一。

### 3.1 COW 的两个坑

```cpp
// 坑1：range-for 遍历中改容器 → detach + 迭代器失效 → 未定义行为
for (int x : v) {
    if (x == 2) v.append(4);            // ✗
}

// ✓ 正确姿势：下标循环，或倒着删
for (int i = v.size() - 1; i >= 0; --i)
    if (v[i] == 2) v.removeAt(i);

// 坑2：非 const 的 begin() 会触发 detach（哪怕你只是想读）
for (auto &x : v) { /* 即使只读也复制了一份！ */ }
// ✓ 只读遍历用 const 引用：
for (const int &x : std::as_const(v)) { ... }
```

## 4. 遍历方式进化史

```cpp
QList<QString> names = ...;

// ① 下标循环：最直白，需要修改元素时用它
for (int i = 0; i < names.size(); ++i) qDebug() << names[i];

// ② range-for：默认首选（只读时配 std::as_const 或 const 容器）
for (const QString &n : names) qDebug() << n;

// ③ STL 风格迭代器：配合 <algorithm> 算法时用
auto it = std::find(names.begin(), names.end(), "VS Code");
if (it != names.end()) qDebug() << "found at" << (it - names.begin());

// ④ 关联容器的结构化绑定（Qt 6.4+）
for (const auto &[key, value] : configMap.asKeyValueRange())
    qDebug() << key << "=" << value;

// ⑤ Java 风格迭代器（QListIterator）：遗留 API，见之不用
```

`foreach` 宏（Qt 特有）：**已废弃**，不要在新代码里写。

## 5. 必会的 STL 算法（本项目会真实用到）

```cpp
#include <algorithm>
#include <numeric>

std::vector<QPoint> pts = ...;

// 排序 + 自定义比较
std::sort(pts.begin(), pts.end(), [](const QPoint &a, const QPoint &b) {
    return std::atan2(a.y(), a.x()) < std::atan2(b.y(), b.x());   // 按极角排扇区
});

// 查找第一个满足条件的
auto it = std::find_if(windows.begin(), windows.end(),
                       [](const WindowInfo &w) { return w.title.contains("Spotify"); });

// 条件删除（erase-remove 惯用法）
windows.erase(std::remove_if(windows.begin(), windows.end(),
                             [](const WindowInfo &w) { return w.title.isEmpty(); }),
              windows.end());

// 求和
int total = std::accumulate(sizes.begin(), sizes.end(), 0);
```

**好消息：Qt 容器直接兼容 STL 算法**——因为它们都提供 `begin()/end()`。

### 5.1 C++17 顺手实用的三件套

```cpp
// std::optional：明确表达"可能没有结果"（比返回 -1/null 优雅）
std::optional<int> sectorAt(QPointF pos);   // 阶段1命中判定就用它
if (auto idx = sectorAt(pos))
    highlight(*idx);                        // *idx 取出值

// 结构化绑定：一次拆出成对数据
auto [w, h] = geometrySize();

// std::string_view：只读字符串的"窗口"，不复制数据（传参省拷贝）
void setTitle(std::string_view s);
```

## 6. QString 与 std::string

| | QString | std::string |
|---|---|---|
| 编码 | **UTF-16**（和 Windows 原生 API 一致） | 字节串（编码由你保证，通常 UTF-8） |
| 拷贝 | COW，便宜 | 深拷贝 |
| API | contains/startsWith/split/arg 全家桶 | find/substr（克制朴素） |
| 界面显示 | ✓ 必须 | ✗ 直接给 QLabel 会乱码 |

转换有真实成本（每次都真实转换编码 + 复制）：

```cpp
std::string s = qstr.toStdString();     // QString → UTF-8 字节串
QString q = QString::fromStdString(s);  // 反向
```

**项目规则：Qt 世界里一律 QString；只在系统调用边界转换。**

## 7. 决策表：什么时候用谁

| 场景 | 用什么 | 原因 |
|---|---|---|
| 函数签名在 Qt API 边界（信号参数、UI 赋值） | Qt 容器 / QString | 类型咬合，隐式转换零成本 |
| 纯算法内部、容器生命周期短 | std::vector 等 | 语义清晰、无 detach 心智负担 |
| 需要大量"快照式"拷贝传参 | Qt 容器 | COW 让拷贝免费 |
| 要用 STL 算法 | 两族都行 | Qt 容器提供 begin/end |
| 和 WinRT/Win32 交互 | std::vector + QString 边界转换 | 系统 API 认字节/UTF-16 |

## 8. PyQt5 对照表

| Python | Qt C++ | STL | 备注 |
|---|---|---|---|
| `list` | QList | std::vector | Python 的 list 本是引用数组；C++ 数组存的是**值的拷贝** |
| `dict` | QHash/QMap | unordered_map/map | Python 3.7+ dict 保序，对应…没有完美对应，有序快查需自己组合 |
| `set` | QSet | unordered_set | |
| `str` | QString | std::string | Python str 是不可变 Unicode；QString 可变 |
| `tuple` | QPair/结构体 | std::pair/tuple | |
| 切片 `l[1:3]` | `mid(1, 2)` | 无（手写循环） | mid 返回新容器（COW 便宜） |
| `len(l)` | `l.size()` | `l.size()` | |
| `in` | `contains` | `std::find != end` | |
| `sorted(l)` | `std::sort` 就地 | 同左 | Qt 容器兼容 std::sort |

最需要转变的观念：**Python 容器存的是引用（贴标签），C++ 容器存的是值（复印件）**。
放一个 4KB 的 QString 进容器，移除它就是真的析构它。

## 9. 自检题

1. `QList<int> b = a;` 之后改 `b[0]`，`a` 会变吗？（不会：写时 detach）
2. 为什么快查用 QHash 而遍历有序用 QMap？（哈希桶 O(1) 无序 vs 红黑树 O(log n) 有序）
3. range-for 里往容器 append 会怎样？（detach + 迭代器失效 = 未定义行为）
4. 函数该返回 `QList<T>` 还是 `const QList<T>&`？（小容器按值返回 + COW/RVO 都便宜；成员集合只读访问用 const 引用）
