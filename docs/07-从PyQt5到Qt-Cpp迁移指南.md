# 07 · 从 PyQt5 到 Qt C++：经验迁移地图

> 你的 PyQt5 经验是巨大资产：信号槽、事件循环、布局、绘制模型你已经会了。
> 要补的只有三件事：C++ 语法皮、内存所有权心智（docs/03）、线程真并行（本篇 §4）。

---

## 1. 语法映射大表

| PyQt5 写法 | Qt C++ 写法 | 差异要点 |
|---|---|---|
| `from PyQt5.QtWidgets import QApplication` | `#include <QApplication>` | include = 头文件导入声明 |
| `class W(QWidget):` | `class W : public QWidget { Q_OBJECT };` | **Q_OBJECT 宏不可忘**（docs/04 §2） |
| `sig = pyqtSignal(int)` | `signals: void sig(int);` | 信号就是函数声明，moc 生成实现 |
| `.connect(slot)` | `connect(sender, &A::sig, receiver, &B::slot);` | C++ 显式写双方 + 类型安全 |
| `emit sig(3)` | `emit sig(3);` | 一致（emit 可省） |
| `def paintEvent(self, e):` | `void paintEvent(QPaintEvent *e) override;` | **override 关键字**帮编译器帮你查错 |
| `super().__init__(parent)` | 构造初始化列表（见 §2） | C++ 靠它初始化基类/成员 |
| `app.exec_()` | `app.exec();` | Qt6 去掉了下划线 |
| `self.label.setText("hi")` | `ui->label->setText("hi");` | `->` = 通过指针访问成员 |
| `del obj` | delete / deleteLater / 出作用域 | 时机由你或作用域决定（docs/03） |
| `str` | `QString` | UTF-16，contains/split 全家桶 |
| `list` / `dict` | QList / QHash（或 std） | 见 docs/06 |
| `threading.Thread` | QThread + moveToThread | 见 §4 |
| `@pyqtSlot()` 装饰器 | 不需要 | 槽就是普通成员函数 |
| `lambda: do(x)` | `[=]() { do(x); }` | 捕获列表 + **必须带 context object** |
| `f"{n} items"` | `tr("%1 items").arg(n)` | %1 占位符 |
| `QTimer.singleShot(50, fn)` | `QTimer::singleShot(50, this, fn);` | 建议带 context 对象防悬垂 |

## 2. 语法速成（只为看懂/写出 Qt 风格 C++）

### 2.1 类型声明与指针/引用

```cpp
int count = 3;                 // 值类型：变量本身就是数据
QString name = "PieMenu";      // 值类型：拷贝是深拷贝（Qt 容器 COW 例外）

QWidget *w = new QWidget;      // 指针：存"地址"的变量，可为空（nullptr）
w->show();                     // 指针用 -> 访问成员

QWidget &ref = someWidget;     // 引用：对象的"别名"，不可空、不可换绑
ref.show();                    // 引用用 . 访问
```

直觉记忆：**引用 = 给对象起小名；指针 = 一张写着地址的纸条**（可以是白纸）。
Qt API 里 `parent` 参数清一色是指针，因为"没有 parent"是合法状态（nullptr）。

### 2.2 头文件/源文件分工

```cpp
// pie.h —— 声明（长什么样）
#pragma once
#include <QWidget>
class PieMenu : public QWidget {
    Q_OBJECT
public:
    explicit PieMenu(QWidget *parent = nullptr);
signals:
    void sectorActivated(int index);
protected:
    void paintEvent(QPaintEvent *e) override;
private:
    int sectorCount_ = 8;
};

// pie.cpp —— 实现（怎么干活）
#include "pie.h"
PieMenu::PieMenu(QWidget *parent) : QWidget(parent) { ... }
void PieMenu::paintEvent(QPaintEvent *e) { ... }
```

分工的价值：别的文件 include 你的 .h 只拿到"声明"，编译快、改实现不触发全局重编。
**前向声明**还能斩断 include 循环：

```cpp
class QLabel;                 // 只告诉编译器"这是个类"，不 include
class MainWindow { QLabel *label_; };   // 指针/引用成员只需前向声明
```

### 2.3 构造初始化列表

```cpp
PieMenu::PieMenu(QWidget *parent)
    : QWidget(parent)        // ← 基类初始化（等价于 super().__init__(parent)）
    , sectorCount_(8)        // ← 成员按声明顺序初始化
{}
```

成员初始化放初始化列表而不是函数体里，是 C++ 的正确姿势（效率 + const 成员只能这样初始化）。

## 3. 内存所有权：PyQt5 透明化的部分

docs/03 整篇都在讲，这里只给一条实践准则：

> **写 UI 时默认 `new Xxx(this)`；写"无主对象"时想清楚谁删它**
> （unique_ptr / deleteLater / 栈）。
> 挂了 parent 的对象再交给智能指针 = 双重删除 = 崩溃。

PyQt5 的 sip 层其实一直在背后做"所有权协商"（Python 对象包着 C++ 对象，
parent 关系决定谁先死）；C++ 只是把这层遮羞布拿掉了。

## 4. 线程：GIL 没了，真并行来了

PyQt5 里 Python 的 GIL 让"多线程"其实是轮流执行。C++ Qt 没有这层限制：

**不变的规则**：UI（所有 QWidget、QPainter）只能主线程碰——这条跨语言一致。

**变的能力**：worker 线程真的并行跑。阶段 3 的 SMTC 异步回调就用 worker 模式：

```cpp
auto *thread = new QThread(this);              // 线程对象挂树
auto *worker = new SmtcWorker;                 // ✗ 不能挂 parent！moveToThread 要求无主
worker->moveToThread(thread);                  // 把对象"搬"进新线程

connect(thread, &QThread::finished, worker, &QObject::deleteLater);  // 线程结束回收 worker
connect(this, &MainWindow::mediaAction, worker, &SmtcWorker::onAction);  // 跨线程自动 Queued
connect(worker, &SmtcWorker::mediaInfoChanged, this, &MainWindow::onMediaInfo);

thread->start();   // 事件循环在新线程里跑
```

要点：

- worker **必须无 parent** 才能搬家（对象树的 parent/child 可能在不同线程，违反亲和性）；
  它的生命周期由 `finished → deleteLater` 接管（docs/03 §6 表格里"worker 对象"那一行）。
- `connect` 跨线程自动变 Queued（docs/04 §4 的"快递柜"）：槽在 worker 线程执行，
  结果信号回 UI 线程——两端各自安心。

## 5. 字符串与编码

```cpp
QString s = tr("切换窗口");          // 源码 UTF-8 + MSVC /utf-8（CMake 已配）= 正确
qDebug() << QCoreApplication::applicationDirPath();   // 路径类 API 全返回 QString
```

- Python 的 str 不可变；QString **可变**（append/replace 就地修改），但 COW 让传参依旧便宜。
- 中文乱码排查顺序：源文件保存为 UTF-8 → CMakeLists 的 `/utf-8` 在（已配）→ 终端代码页 chcp 65001。

## 6. 新手十坑（本项目代码评审对照清单）

1. **忘写 Q_OBJECT** → 链接错 `undefined reference to vtable`。
2. **栈对象挂 parent**（`QPushButton btn(this);`）→ parent 析构删栈地址 → 崩。
3. **挂 parent 又套智能指针** → 双重删除 → 崩。
4. **lambda 连接不带 context object** → 对象死了回调还来 → 悬垂崩溃。
5. **`=` 与 `==` 手滑** → `if (x = 5)` 永真。编译告警开着（/W4）能抓住。
6. **头文件互相 include** → 编译死循环；用前向声明 + .cpp 里才 include。
7. **对象切片**：`QList<QWidget> v;`（按值装多态对象）→ 子类信息全丢。
   容器装指针：`QList<QWidget*>` 或 QList<QPointer>。
8. **未初始化成员** → 读到随机值。声明处直接给默认值 `int count_ = 0;`。
9. **在 paintEvent 外乱 new QPainter** → 崩溃；绘制只在 paintEvent。
10. **跨线程直接碰 UI** → 偶现崩溃；UI 只主线程，跨线程走 Queued 信号。

## 7. 学习路线（绑定 agents.md 的阶段）

| 阶段 | 写什么 | 同时学的文档 |
|---|---|---|
| 0 验证切片 | HotkeyManager、DpiHelper、ForegroundTracker | docs/03（对象树）、docs/04（nativeEvent） |
| 1 PieMenu | 自绘控件、命中判定、动画 | docs/05（QPainter/动画）、docs/06（容器） |
| 2 切换+启动器 | QProcess/QSettings/托盘 | docs/05（组件）、docs/01（打包） |
| 3 SMTC | WinRT 异步 + worker 线程 | docs/07 §4（线程）、docs/03 §6（无主对象） |
| 4 SendInput | 焦点时序收尾 | docs/04（事件循环时序） |

建议节奏：每阶段先读对应文档 → 写切片 → 跑通验收标准 → 按 docs/02 提交。

## 8. 自检题

1. `QWidget *w = new QWidget;` 和 `QWidget w;` 的三个区别？（堆/栈、寿命、谁删）
2. 为什么 worker 对象不能挂 parent？（moveToThread 要求无主；生命周期改用 deleteLater）
3. `connect` 的 lambda 版本哪天会崩？（context 对象之外捕获的指针已死时）
4. Python list 和 QList 最本质的差异？（存引用 vs 存值拷贝）
