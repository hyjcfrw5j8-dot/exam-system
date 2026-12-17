# 试卷管理系统（程序设计基础实验 · 第2部分设计题目）

按《程序设计基础实验指导书-2026》第 2 部分「试卷管理系统」要求实现，
用**单向链表**存储两个题库（选择题、填空题），支持随机抽题组卷、导出试卷与标准答案。

---

## 一、文件清单

| 文件 | 说明 |
|---|---|
| `exam_system.c` | 源程序（约 1400 行，含详细中文注释） |
| `choice_bank.txt` | 选择题题库（12 道示例题） |
| `fill_bank.txt` | 填空题题库（12 道示例题） |
| `exam.txt` / `answer.txt` | 运行后生成的试卷与标准答案 |
| `choice_backup.txt` / `fill_backup.txt` | 运行「备份」功能后生成 |
| `测试输入.txt` / `测试运行记录.txt` | 一次完整功能测试的输入与输出记录 |
| `LICENSE` | （可选）如需开源请自行添加；当前未附加许可证 |

> 第一次运行若题库文件不存在，程序会自动生成示例题（每类 12 道），无需手动建文件。

---

## 二、编译运行

**macOS / Linux**

```bash
gcc exam_system.c -o exam_system
./exam_system
```

**Windows（Dev-C++ 或 MinGW）**

- Dev-C++：打开 `exam_system.c` → 运行 → 编译运行（F11）；
- 命令行：`gcc exam_system.c -o exam_system.exe`，再运行 `exam_system.exe`。

程序内部已处理跨平台差异：
- 清屏用 `cls` / `clear`（`#ifdef _WIN32` 区分）；
- Windows 下自动把控制台切到 UTF-8 代码页，避免中文乱码；
- 不使用 `conio.h`、`getch()` 等 Windows 专有函数。

---

## 三、功能对照表（指导书要求 → 实现）

| 指导书要求 | 实现位置 | 说明 |
|---|---|---|
| （1）试题添加 | `do_add()` | 编号由系统自动生成（当前最大编号+1），不可手动输入；全部字段非空校验 |
| （2）试题删除 | `do_delete()` | 按编号查找，显示题目并确认；成功/失败均有提示 |
| （3）备份全部题目 | `do_backup()` | 输出 `choice_backup.txt`、`fill_backup.txt` |
| （4）删除全部题目 | `do_clear_all()` | 需 y/n 确认，清空链表并清空题库文件 |
| （5）试题修改 | `do_modify()` | 按编号查找后，菜单选择只改题干/某个选项/答案 |
| （6）试题查询 | `do_query_by_id()` | 按编号显示该题全部内容 |
| （7）统计题目数 | `do_statistics()` | 选择题、填空题、合计 |
| （8）按题干关键字查询 | `do_search_by_keyword()` | 用 `strstr` 匹配题干，列出全部命中题目 |
| （9）随机组卷 | `do_generate_exam()` | 两种题型题量分别由用户输入，生成 `exam.txt`、`answer.txt` |
| （10）菜单操作、合法性检查、链表 | `show_menu()` / 各 `input_*()` / 两个结点结构 | 菜单 0~10，全部输入均做合法性检查 |

菜单编号与指导书功能顺序略有调整（备份、清空放在后面），功能一一对应。

---

## 四、数据结构与文件格式

```c
typedef struct ChoiceQuestion {       /* 选择题结点 */
    int  id;                          /* 题目编号（全库唯一） */
    char stem[MAX_STEM];              /* 题干 */
    char opt[4][MAX_OPTION];          /* A~D 四个选项 */
    char answer;                      /* 答案 'A'~'D' */
    struct ChoiceQuestion *next;
} ChoiceQuestion;

typedef struct FillQuestion {         /* 填空题结点 */
    int  id;                          /* 题目编号（全库唯一） */
    char stem[MAX_STEM];              /* 题干（内用 ______ 表示空） */
    char answer[MAX_OPTION];          /* 答案 */
    struct FillQuestion *next;
} FillQuestion;

typedef struct Bank {                 /* 两个链表的头指针、计数、下一个编号 */
    ChoiceQuestion *choice_head;
    FillQuestion   *fill_head;
    int choice_count, fill_count;
    int next_id;
} Bank;
```

题库文件为纯文本，一行一道题，字段用竖线 `|` 分隔：

```
选择题：编号|题干|A选项|B选项|C选项|D选项|答案    （7 个字段）
填空题：编号|题干|答案                            （3 个字段）
```

例：

```
1|C 语言中，下列哪个是合法的标识符？|2abc|_sum|int|a-b|B
13|C 语言程序的入口函数是______。|main
```

> 因为字段用 `|` 分隔，录入题目时程序会拒绝包含竖线的内容。

**编号规则**：编号在两类题中全局唯一；新题取「当前最大编号 + 1」；
删除题目后其他编号不变，因此不会出现编号复用导致的歧义。
第一次运行种子题库编号为：选择题 1~12，填空题 13~24。

---

## 五、程序结构（函数划分）

| 类别 | 函数 | 作用 |
|---|---|---|
| 界面/输入 | `clear_screen` `welcome_screen` `pause_screen` `input_line` `input_nonempty` `input_int_range` `input_yes_no` | 清屏、欢迎页、暂停、统一的输入校验 |
| 题库管理 | `bank_init` `bank_load` `bank_save_choice` `bank_save_fill` `bank_save_all` `bank_free` `bank_seed_defaults` | 链表初始化、文件读写、示例题 |
| 链表操作 | `insert_choice` `insert_fill` `find_choice` `find_fill` | 按编号有序插入、按编号查找 |
| 显示 | `print_choice` `print_fill` `print_question_by_id` | 题目输出 |
| 菜单功能 | `do_add` `do_delete` `do_modify` `do_query_by_id` `do_search_by_keyword` `do_statistics` `do_list_all` `do_generate_exam` `do_backup` `do_clear_all` `do_save_and_exit` | 10 项功能 |
| 主控 | `show_menu` `main` | 菜单循环、退出保存 |

所有函数都有注释，注释写明了参数含义、返回值和实现思路。

---

## 六、合法性检查一览

- 菜单、题量、字段序号：必须是范围内的整数，非数字/超范围会重新提示；
- 题目内容：不能为空（只输入空格也算空），不能包含 `|`；
- 选择题答案：必须是 A、B、C、D 中的一个字母（小写会自动转大写）；
- 删除/修改/查询不存在的编号：给出明确提示，不崩溃；
- 组卷题量：不能超过题库数量；两种题型都填 0 时会拒绝；
- 题库为空时：可正常统计/查询，组卷会提示「题库为空」；
- 文件读入：格式错误、编号重复或答案非法的行会被跳过并统计提示；
- 输入结束（EOF）时：任何提示都不会死循环，自动保存并退出。

---

## 七、随机组卷算法

1. 把题库链表全部结点的指针装入数组；
2. 用 Fisher–Yates 洗牌打乱数组；
3. 取数组前 n 个作为本卷题目（n 由用户输入，≤ 题库数量）；
4. 随机种子为主题 `time(NULL) ^ clock()`，所以每次生成的题目与顺序都不同。

答案文件对应同一顺序输出，并标注题库编号，方便核对。

---

## 八、测试记录（摘要）

完整输出见 `测试运行记录.txt`。已覆盖：

| 场景 | 结果 |
|---|---|
| 首次运行自动建库 | 选择题 12 道、填空题 12 道 |
| 统计 | 12 + 12 = 24 |
| 按编号查询 | 显示完整题干、选项、答案 |
| 关键字「数组」查询 | 命中 2 道，列出并计数 |
| 添加选择题 | 自动编号 25，写入题库 |
| 添加填空题 | 自动编号 26 |
| 修改选择题的选项 A | 只改动该项，其它不变 |
| 按编号删除 26 / 删除不存在的 999 | 成功 / 失败提示 |
| 清空题库 | 计数归 0，重启后仍为 0（不会重新塞示例题） |
| 组卷 4 选 + 3 填 | 生成 exam.txt、answer.txt，格式正确 |
| 组卷 0 选 + 1 填 | 题头自动改为「一、填空题」 |
| 组卷 0 + 0 | 拒绝并提示 |
| 菜单输入 99、abc | 提示范围错误并重新输入 |
| 备份 | 生成两份备份文件，条数与题库一致 |

另外用 AddressSanitizer / UBSan 跑完同一套用例，无内存越界与未定义行为报告。

---

## 九、相对原项目的调整

原项目是 [xrandx/Student-Information-Management-System](https://github.com/xrandx/Student-Information-Management-System)（学生信息管理系统），按指导书要求改造成试卷管理系统（原项目为 AGPL-3.0，未随本仓库分发），
同时顺带修掉了原代码里的若干问题：

| 原问题 | 处理 |
|---|---|
| `conio.h`、`getch()`、`system("cls")` 只能在 Windows 跑 | 改为标准 C + 跨平台清屏，Windows 下另设控制台代码页 |
| 菜单 `case 4` 缺 `break`，修改后会掉进删除功能 | 重构为独立函数，结构清晰 |
| 数据文件不存在就直接退出 | 自动创建题库并写入示例题；读取时容忍坏行 |
| 用 `fscanf("%s")` 读文件，遇空格会错位 | 改为按行 `fgets` + `|` 分隔解析 |
| 链表无序插入，另用两次遍历的冒泡排序 | 插入时按编号有序，排序功能由「有序插入」天然保证 |
| 删除首个结点等边界情况处理不完整 | 用二级指针统一删除逻辑 |
| 无输入校验（空值、非法编号、非数字） | 增加 `input_*` 系列函数统一校验 |
| 注释很少、函数命名随意 | 重写为分段模块，注释详细，命名见名知意 |

---

## 十、自己录入题库

方式一：在程序菜单里逐题添加（推荐，编号自动生成）。

方式二：直接编辑 `choice_bank.txt` / `fill_bank.txt`，每行一题，格式见上；
注意字段用 `|` 分隔、编号全局唯一、选择题答案只能是 A~D。

---

## 十一、答辩常见问题速答

- **哪里用了链表？** 两个结点结构 + `Bank` 中的两个头指针，增删查改都在链表上完成。
- **编号怎么保证不重复？** `next_id = 全部题目的最大编号 + 1`，添加时才自增；
  读取文件时还会检查重复编号，重复的行会被丢弃。
- **随机怎么保证不重复？** 洗牌算法：所有题先打乱，取前 n 个，所以同一份试卷里不会出现重复题。
- **为什么用 `fgets` 不用 `scanf`？** 题干里可能有空格，按行读更安全；数值输入统一用 `strtol` 校验。
