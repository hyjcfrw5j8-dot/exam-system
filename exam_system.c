/*
 * ============================================================================
 * 文件名 : exam_system.c
 * 功能   : 试卷管理系统（程序设计基础实验·第2部分设计题目）
 *
 * 题目要求（对应指导书）：
 *   题库包含两个文件：选择题题库、填空题题库。
 *   系统从题库中随机抽取指定数量的题目，生成一份新试卷。
 *   单项选择题字段：编号、题目、选项A、选项B、选项C、选项D、答案
 *   填空题字段  ：编号、题目、答案（题目中只有一个空）
 *
 *   功能清单（菜单 1~10）：
 *    1. 添加试题：自动生成不重复的编号；所有内容不能为空
 *    2. 删除试题：按编号删除，给出成功/失败提示
 *    3. 修改试题：按编号查找，只修改指定的某一项（不是整题重写）
 *    4. 按编号查询：显示该题全部内容
 *    5. 按题干关键字查询：列出题干中包含关键字的全部题目
 *    6. 统计题目数量：选择题、填空题、合计
 *    7. 浏览全部题目
 *    8. 随机生成试卷与答案：exam.txt 和 answer.txt，各题型数量由用户输入
 *    9. 备份全部题目
 *   10. 清空全部题目
 *    0. 退出并保存
 *
 * 数据结构：单向链表（每个题型一个链表，头指针放在 Bank 结构里）
 * 数据文件：choice_bank.txt（选择题）、fill_bank.txt（填空题）
 *          每行一条记录，字段之间用竖线 '|' 分隔：
 *            选择题：编号|题干|A选项|B选项|C选项|D选项|答案字母
 *            填空题：编号|题干|答案
 *
 * 编译运行：
 *    gcc exam_system.c -o exam_system
 *    ./exam_system          （Windows 下为 exam_system.exe）
 *
 * 说明：
 *   - 第一次运行若找不到题库文件，会自动写入每类 12 道示例题，保证可直接运行。
 *   - 源文件使用 UTF-8 编码；Windows 控制台若显示乱码，程序已尝试切换为 65001 代码页。
 * ============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <errno.h>

#ifdef _WIN32
#include <windows.h>
#define CLEAR_COMMAND "cls"
#else
#include <unistd.h>
#define CLEAR_COMMAND "clear"
#endif

/* ----------------------------- 常量定义 ----------------------------- */

#define MAX_STEM    256      /* 题干最大字节数（UTF-8 下一个汉字占 3 字节） */
#define MAX_OPTION  128      /* 单个选项 / 答案最大字节数 */
#define CHOICE_FILE "choice_bank.txt"
#define FILL_FILE   "fill_bank.txt"
#define EXAM_FILE   "exam.txt"
#define ANSWER_FILE "answer.txt"
#define BACKUP_CHOICE_FILE "choice_backup.txt"
#define BACKUP_FILL_FILE   "fill_backup.txt"

/* ----------------------------- 数据结构 ----------------------------- */

/*
 * 选择题结点
 * 整道选择题就是一个结点，next 指向下一道题
 */
typedef struct ChoiceQuestion {
    int  id;                                 /* 题目编号（全库唯一，自动生成） */
    char stem[MAX_STEM];                     /* 题干 */
    char opt[4][MAX_OPTION];                 /* 四个选项，下标 0~3 对应 A~D */
    char answer;                             /* 正确答案，取值 'A'~'D' */
    struct ChoiceQuestion *next;             /* 指向下一道选择题 */
} ChoiceQuestion;

/*
 * 填空题结点
 */
typedef struct FillQuestion {
    int  id;                                 /* 题目编号（全库唯一，自动生成） */
    char stem[MAX_STEM];                     /* 题干（内含一个空，用下划线表示） */
    char answer[MAX_OPTION];                 /* 答案 */
    struct FillQuestion *next;               /* 指向下一道填空题 */
} FillQuestion;

/*
 * 题库：两个链表的头指针 + 计数 + 下一个可用编号
 * 把这三个变量放在一起，避免到处使用全局变量，函数之间通过指针传递。
 */
typedef struct Bank {
    ChoiceQuestion *choice_head;             /* 选择题链表头指针 */
    FillQuestion   *fill_head;               /* 填空题链表头指针 */
    int choice_count;                        /* 选择题数量 */
    int fill_count;                          /* 填空题数量 */
    int next_id;                             /* 新题可用的最小编号（当前最大编号+1） */
} Bank;

/* ----------------------------- 全局状态 ----------------------------- */

/*
 * g_eof：当标准输入结束（例如文件末、Ctrl+D/Ctrl+Z）时置 1。
 * 这样各个输入函数不会死循环，主循环也能安全地保存并退出。
 */
static int g_eof = 0;

/* ----------------------------- 函数声明 ----------------------------- */
/* 先声明所有函数，便于从前往后阅读代码 */

/* 界面与输入辅助 */
static void clear_screen(void);
static void welcome_screen(void);
static void pause_screen(void);
static int  input_line(const char *prompt, char *buf, size_t size);
static int  input_nonempty(const char *prompt, char *buf, size_t size);
static int  input_int_range(const char *prompt, int low, int high);
static int  input_yes_no(const char *prompt);
static void trim(char *s);
static int  is_blank(const char *s);

/* 题库基本操作 */
static void bank_init(Bank *bank);
static int  bank_load(Bank *bank);
static void bank_free(Bank *bank);
static int  bank_save_choice(const Bank *bank, const char *path);
static int  bank_save_fill(const Bank *bank, const char *path);
static int  bank_save_all(const Bank *bank);
static void bank_seed_defaults(void);
static void insert_choice(Bank *bank, ChoiceQuestion *node);
static void insert_fill(Bank *bank, FillQuestion *node);
static ChoiceQuestion *find_choice(Bank *bank, int id);
static FillQuestion   *find_fill(Bank *bank, int id);

/* 题目显示 */
static void print_choice(const ChoiceQuestion *q);
static void print_fill(const FillQuestion *q);
static void print_question_by_id(Bank *bank, int id);

/* 菜单功能 */
static void do_add(Bank *bank);
static void do_delete(Bank *bank);
static void do_modify(Bank *bank);
static void do_query_by_id(Bank *bank);
static void do_search_by_keyword(Bank *bank);
static void do_statistics(Bank *bank);
static void do_list_all(Bank *bank);
static void do_generate_exam(Bank *bank);
static void do_backup(Bank *bank);
static void do_clear_all(Bank *bank);
static void do_save_and_exit(Bank *bank);

/* ====================================================================
 *                     一、界面与输入辅助函数
 * ==================================================================== */

/* 清屏：Windows 用 cls，其它系统用 clear */
static void clear_screen(void)
{
    int rc = system(CLEAR_COMMAND);
    (void)rc;                                /* 忽略返回值，避免编译器警告 */
}

/* 欢迎界面 */
static void welcome_screen(void)
{
    printf("\n");
    printf("  ==============================================================\n");
    printf("                                                             \n");
    printf("                  试  卷  管  理  系  统                      \n");
    printf("                                                             \n");
    printf("           —— 程序设计基础实验 · 随机组卷系统 ——              \n");
    printf("                                                             \n");
    printf("  ==============================================================\n");
    printf("   题库文件：%s（选择题）  %s（填空题）\n", CHOICE_FILE, FILL_FILE);
    printf("   输出文件：%s（试卷）    %s（答案）\n", EXAM_FILE, ANSWER_FILE);
    printf("   使用说明：按菜单编号输入 0~10，回车确认。\n");
    printf("  ==============================================================\n\n");
}

/* 暂停，等待用户按回车 */
static void pause_screen(void)
{
    char buf[16];

    printf("\n按回车键返回主菜单...");
    fflush(stdout);
    if (fgets(buf, sizeof(buf), stdin) == NULL) {
        g_eof = 1;                           /* 输入已经结束 */
    }
}

/* 去掉字符串末尾的换行符 */
static void trim(char *s)
{
    size_t len = strlen(s);

    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

/* 判断字符串是否为空（或只含空格、制表符） */
static int is_blank(const char *s)
{
    while (*s != '\0') {
        if (*s != ' ' && *s != '\t') {
            return 0;                        /* 有可见字符，不算空 */
        }
        s++;
    }
    return 1;
}

/*
 * 读取一行输入。
 * 返回值：1 成功；0 表示输入结束（EOF）。
 * 说明：fgets 最多读 size-1 个字符；若一行太长，剩余字符会被丢弃，
 *       避免残留在缓冲区里影响下一次输入。
 */
static int input_line(const char *prompt, char *buf, size_t size)
{
    size_t len;

    if (prompt != NULL) {
        fputs(prompt, stdout);
        fflush(stdout);
    }
    if (fgets(buf, (int)size, stdin) == NULL) {
        g_eof = 1;
        return 0;
    }

    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        /* 读到了完整的一行：去掉行尾的换行（以及可能的 \r） */
        buf[--len] = '\0';
        if (len > 0 && buf[len - 1] == '\r') {
            buf[--len] = '\0';
        }
    } else {
        /* 没有读到换行：说明这一行超过了缓冲区，把剩余字符读掉，避免影响下一次输入 */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* 丢弃 */
        }
        if (len > 0 && buf[len - 1] == '\r') {
            buf[--len] = '\0';
        }
    }
    return 1;
}

/*
 * 读取一个非空字符串，直到用户输入有效内容为止。
 * 返回值：1 成功；0 输入结束。
 */
static int input_nonempty(const char *prompt, char *buf, size_t size)
{
    while (1) {
        if (!input_line(prompt, buf, size)) {
            return 0;
        }
        if (is_blank(buf)) {
            printf("  内容不能为空，请重新输入。\n");
            continue;
        }
        if (strchr(buf, '|') != NULL) {
            printf("  内容不能包含竖线字符 |（它用于分隔数据字段），请重新输入。\n");
            continue;
        }
        return 1;                            /* 合法，接受 */
    }
}

/*
 * 读取 [low, high] 范围内的整数。
 * 返回值：读到的整数；-1 表示输入结束（调用者通过 g_eof 判断）。
 */
static int input_int_range(const char *prompt, int low, int high)
{
    char buf[128];

    while (1) {
        char *end = NULL;
        long value;

        if (!input_line(prompt, buf, sizeof(buf))) {
            return -1;
        }
        errno = 0;
        value = strtol(buf, &end, 10);
        /* 跳过尾随空格 */
        if (end != NULL) {
            while (*end == ' ' || *end == '\t') {
                end++;
            }
        }
        if (end != buf && *end == '\0' && errno == 0 && value >= low && value <= high) {
            return (int)value;
        }
        printf("  输入无效，请输入 %d 到 %d 之间的整数。\n", low, high);
    }
}

/*
 * 读取 y/n（是/否）确认。
 * 返回值：1 表示 y；0 表示 n；-1 表示输入结束。
 */
static int input_yes_no(const char *prompt)
{
    char buf[32];

    while (1) {
        if (!input_line(prompt, buf, sizeof(buf))) {
            return -1;
        }
        if (buf[0] == 'y' || buf[0] == 'Y') {
            return 1;
        }
        if (buf[0] == 'n' || buf[0] == 'N') {
            return 0;
        }
        printf("  请输入 y 或 n。\n");
    }
}

/* ====================================================================
 *                       二、题库基本操作
 * ==================================================================== */

/* 初始化空题库 */
static void bank_init(Bank *bank)
{
    bank->choice_head = NULL;
    bank->fill_head = NULL;
    bank->choice_count = 0;
    bank->fill_count = 0;
    bank->next_id = 1;
}

/* 释放两个链表的所有结点 */
static void bank_free(Bank *bank)
{
    ChoiceQuestion *c = bank->choice_head;
    FillQuestion   *f = bank->fill_head;

    while (c != NULL) {
        ChoiceQuestion *next = c->next;
        free(c);
        c = next;
    }
    while (f != NULL) {
        FillQuestion *next = f->next;
        free(f);
        f = next;
    }
    bank->choice_head = NULL;
    bank->fill_head = NULL;
    bank->choice_count = 0;
    bank->fill_count = 0;
    bank->next_id = 1;
}

/*
 * 按编号从小到大插入选择题。
 * 用二级指针 pp 找到插入位置，这样链表为空或插在头部时也不用特判。
 */
static void insert_choice(Bank *bank, ChoiceQuestion *node)
{
    ChoiceQuestion **pp = &bank->choice_head;

    while (*pp != NULL && (*pp)->id < node->id) {
        pp = &(*pp)->next;
    }
    node->next = *pp;
    *pp = node;
    bank->choice_count++;
}

/* 按编号从小到大插入填空题 */
static void insert_fill(Bank *bank, FillQuestion *node)
{
    FillQuestion **pp = &bank->fill_head;

    while (*pp != NULL && (*pp)->id < node->id) {
        pp = &(*pp)->next;
    }
    node->next = *pp;
    *pp = node;
    bank->fill_count++;
}

/* 在选择题链表中按编号查找 */
static ChoiceQuestion *find_choice(Bank *bank, int id)
{
    ChoiceQuestion *p = bank->choice_head;

    while (p != NULL) {
        if (p->id == id) {
            return p;
        }
        p = p->next;
    }
    return NULL;
}

/* 在填空题链表中按编号查找 */
static FillQuestion *find_fill(Bank *bank, int id)
{
    FillQuestion *p = bank->fill_head;

    while (p != NULL) {
        if (p->id == id) {
            return p;
        }
        p = p->next;
    }
    return NULL;
}

/*
 * 把选择题链表保存到文件。
 * 每行格式：编号|题干|A|B|C|D|答案
 * 返回值：1 成功，0 失败
 */
static int bank_save_choice(const Bank *bank, const char *path)
{
    FILE *fp = fopen(path, "w");
    const ChoiceQuestion *p;

    if (fp == NULL) {
        return 0;
    }
    for (p = bank->choice_head; p != NULL; p = p->next) {
        fprintf(fp, "%d|%s|%s|%s|%s|%s|%c\n",
                p->id, p->stem,
                p->opt[0], p->opt[1], p->opt[2], p->opt[3],
                p->answer);
    }
    fclose(fp);
    return 1;
}

/*
 * 把填空题链表保存到文件。
 * 每行格式：编号|题干|答案
 */
static int bank_save_fill(const Bank *bank, const char *path)
{
    FILE *fp = fopen(path, "w");
    const FillQuestion *p;

    if (fp == NULL) {
        return 0;
    }
    for (p = bank->fill_head; p != NULL; p = p->next) {
        fprintf(fp, "%d|%s|%s\n", p->id, p->stem, p->answer);
    }
    fclose(fp);
    return 1;
}

/* 保存两个题库文件 */
static int bank_save_all(const Bank *bank)
{
    int ok1 = bank_save_choice(bank, CHOICE_FILE);
    int ok2 = bank_save_fill(bank, FILL_FILE);

    return ok1 && ok2;
}

/*
 * 把用 '|' 分隔的一行拆成若干个字段。
 * line 会被原地修改（把 '|' 改成 '\0'）。
 * fields 保存各字段的起始地址，返回字段个数。
 */
static int split_fields(char *line, char **fields, int max_fields)
{
    int count = 0;
    char *p = line;

    fields[count++] = p;
    while (*p != '\0' && count < max_fields) {
        if (*p == '|') {
            *p = '\0';
            fields[count++] = p + 1;
        }
        p++;
    }
    return count;
}

/*
 * 从文件加载题库。
 * 返回值：1 成功（文件不存在时会自动创建并写入示例题）；0 失败。
 * 说明：遇到格式不正确的行会跳过并给出提示，不会影响其它题目加载。
 */
static int bank_load(Bank *bank)
{
    FILE *fp;
    char line[1024];
    int max_id = 0;
    int bad_lines = 0;

    /* ---------- 加载选择题 ---------- */
    fp = fopen(CHOICE_FILE, "r");
    if (fp == NULL) {
        /* 文件不存在：先尝试写入示例题，再重新打开 */
        bank_seed_defaults();
        fp = fopen(CHOICE_FILE, "r");
        if (fp == NULL) {
            printf("  [错误] 无法创建选择题题库文件 %s\n", CHOICE_FILE);
            return 0;
        }
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        char *fields[8];
        int n;
        ChoiceQuestion *node;

        trim(line);
        if (is_blank(line)) {
            continue;                        /* 空行跳过 */
        }
        n = split_fields(line, fields, 8);
        if (n != 7) {
            bad_lines++;
            continue;
        }
        node = (ChoiceQuestion *)malloc(sizeof(ChoiceQuestion));
        if (node == NULL) {
            printf("  [错误] 内存不足\n");
            fclose(fp);
            return 0;
        }
        node->id = atoi(fields[0]);
        strncpy(node->stem, fields[1], MAX_STEM - 1);
        node->stem[MAX_STEM - 1] = '\0';
        strncpy(node->opt[0], fields[2], MAX_OPTION - 1);
        node->opt[0][MAX_OPTION - 1] = '\0';
        strncpy(node->opt[1], fields[3], MAX_OPTION - 1);
        node->opt[1][MAX_OPTION - 1] = '\0';
        strncpy(node->opt[2], fields[4], MAX_OPTION - 1);
        node->opt[2][MAX_OPTION - 1] = '\0';
        strncpy(node->opt[3], fields[5], MAX_OPTION - 1);
        node->opt[3][MAX_OPTION - 1] = '\0';
        node->answer = (char)toupper((unsigned char)fields[6][0]);
        node->next = NULL;

        if (node->id <= 0 || node->answer < 'A' || node->answer > 'D') {
            free(node);                      /* 编号或答案非法，丢弃 */
            bad_lines++;
            continue;
        }
        if (find_choice(bank, node->id) != NULL) {
            free(node);                      /* 编号重复，丢弃 */
            bad_lines++;
            continue;
        }
        insert_choice(bank, node);
        if (node->id > max_id) {
            max_id = node->id;
        }
    }
    fclose(fp);

    /* ---------- 加载填空题 ---------- */
    fp = fopen(FILL_FILE, "r");
    if (fp == NULL) {
        bank_seed_defaults();                /* 只创建缺失的填空题文件 */
        fp = fopen(FILL_FILE, "r");
        if (fp == NULL) {
            printf("  [错误] 无法创建填空题题库文件 %s\n", FILL_FILE);
            return 0;
        }
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        char *fields[4];
        int n;
        FillQuestion *node;

        trim(line);
        if (is_blank(line)) {
            continue;
        }
        n = split_fields(line, fields, 4);
        if (n != 3) {
            bad_lines++;
            continue;
        }
        node = (FillQuestion *)malloc(sizeof(FillQuestion));
        if (node == NULL) {
            printf("  [错误] 内存不足\n");
            fclose(fp);
            return 0;
        }
        node->id = atoi(fields[0]);
        strncpy(node->stem, fields[1], MAX_STEM - 1);
        node->stem[MAX_STEM - 1] = '\0';
        strncpy(node->answer, fields[2], MAX_OPTION - 1);
        node->answer[MAX_OPTION - 1] = '\0';
        node->next = NULL;

        if (node->id <= 0 || is_blank(node->stem) || is_blank(node->answer)) {
            free(node);
            bad_lines++;
            continue;
        }
        if (find_fill(bank, node->id) != NULL || find_choice(bank, node->id) != NULL) {
            free(node);                      /* 与已有题号重复，丢弃 */
            bad_lines++;
            continue;
        }
        insert_fill(bank, node);
        if (node->id > max_id) {
            max_id = node->id;
        }
    }
    fclose(fp);

    bank->next_id = max_id + 1;

    if (bad_lines > 0) {
        printf("  [提示] 有 %d 行数据格式不正确，已跳过。\n", bad_lines);
    }
    return 1;
}

/*
 * 首次运行时的示例题库：每个题型 12 道题。
 * 注意：字符串里的 '|' 是字段分隔符，题干内容本身不能包含 '|'。
 */
static const char *DEFAULT_CHOICE_LINES[] = {
    "1|C 语言中，下列哪个是合法的标识符？|2abc|_sum|int|a-b|B",
    "2|下列哪个不是 C 语言的基本数据类型？|int|float|char|string|D",
    "3|表达式 7 / 2 的值是？|3.5|3|4|2|B",
    "4|若有语句 int a = 3; 则执行 a++ 后 a 的值是？|2|3|4|5|C",
    "5|在循环中，用于直接结束整个循环的语句是？|continue|break|return|goto|B",
    "6|若有定义 int a[5]; 则数组元素合法的下标范围是？|0~4|1~5|0~5|1~4|A",
    "7|若指针 p 指向变量 a，则访问 a 的值应写成？|p|&p|*p|p*|C",
    "8|下列运算符中优先级最高的是？|+|*|=|&&|B",
    "9|函数返回值的类型由什么决定？|return 语句|函数名|函数首部中的类型|调用者|C",
    "10|字符串 \"hello\" 在内存中占用的字节数是？|5|6|7|8|B",
    "11|下列说法正确的是？|C 语言区分大小写|C 语言不区分大小写|main 必须写在第一个|一行只能写一条语句|A",
    "12|执行 for (i = 0; i < 5; i++) 时，循环体共执行多少次？|4|5|6|0|B",
    NULL
};

static const char *DEFAULT_FILL_LINES[] = {
    "13|C 语言程序的入口函数是______。|main",
    "14|C 语言中注释有 /* */ 和 ______ 两种形式。|//",
    "15|从标准输入读取一个整数的库函数是______。|scanf",
    "16|C 语言中八进制整数以______开头。|0",
    "17|sizeof(int) 的值通常是______字节。|4",
    "18|在循环中执行到______语句时，会立即跳转到下一次循环。|continue",
    "19|数组名在大多数情况下表示数组首元素的______。|地址",
    "20|动态分配内存用 malloc，释放内存用______。|free",
    "21|定义结构体要使用关键字______。|struct",
    "22|printf 中输出单个字符使用的格式符是______。|%c",
    "23|C 语言中最简单、什么都不做的语句是______。|空语句",
    "24|交换两个整型变量的值，通常需要借助一个______变量。|临时",
    NULL
};

/*
 * 写入示例题库：只创建“不存在”的题库文件，
 * 已经存在的文件不会被覆盖（防止清空题库后重启又被示例题填满）。
 */
static void bank_seed_defaults(void)
{
    FILE *fp;
    int i;

    fp = fopen(CHOICE_FILE, "r");
    if (fp != NULL) {
        fclose(fp);                          /* 已存在，不覆盖 */
    } else {
        fp = fopen(CHOICE_FILE, "w");
        if (fp != NULL) {
            for (i = 0; DEFAULT_CHOICE_LINES[i] != NULL; i++) {
                fprintf(fp, "%s\n", DEFAULT_CHOICE_LINES[i]);
            }
            fclose(fp);
        }
    }

    fp = fopen(FILL_FILE, "r");
    if (fp != NULL) {
        fclose(fp);
    } else {
        fp = fopen(FILL_FILE, "w");
        if (fp != NULL) {
            for (i = 0; DEFAULT_FILL_LINES[i] != NULL; i++) {
                fprintf(fp, "%s\n", DEFAULT_FILL_LINES[i]);
            }
            fclose(fp);
        }
    }
}

/* ====================================================================
 *                        三、题目显示
 * ==================================================================== */

/* 打印一道选择题 */
static void print_choice(const ChoiceQuestion *q)
{
    printf("  [选择题] 编号 %d\n", q->id);
    printf("    题干：%s\n", q->stem);
    printf("    A. %s\n    B. %s\n    C. %s\n    D. %s\n",
           q->opt[0], q->opt[1], q->opt[2], q->opt[3]);
    printf("    答案：%c\n", q->answer);
}

/* 打印一道填空题 */
static void print_fill(const FillQuestion *q)
{
    printf("  [填空题] 编号 %d\n", q->id);
    printf("    题干：%s\n", q->stem);
    printf("    答案：%s\n", q->answer);
}

/* 按编号打印题目（先找选择题，再找填空题）；返回 1 表示找到 */
static void print_question_by_id(Bank *bank, int id)
{
    ChoiceQuestion *c = find_choice(bank, id);
    FillQuestion   *f;

    if (c != NULL) {
        print_choice(c);
        return;
    }
    f = find_fill(bank, id);
    if (f != NULL) {
        print_fill(f);
        return;
    }
    printf("  未找到编号为 %d 的试题。\n", id);
}

/* ====================================================================
 *                           四、菜单功能
 * ==================================================================== */

/*
 * 功能 1：添加试题
 * - 先选择题型（1 选择题 / 2 填空题 / 0 取消）
 * - 编号由系统自动生成（当前最大编号 + 1），用户不能手动输入
 * - 每一项内容都必须非空
 */
static void do_add(Bank *bank)
{
    int type;

    printf("\n========== 添加试题 ==========\n");
    printf("  1. 添加选择题\n");
    printf("  2. 添加填空题\n");
    printf("  0. 返回\n");
    type = input_int_range("请选择题型：", 0, 2);
    if (type < 0 || type == 0) {
        return;
    }

    if (type == 1) {
        ChoiceQuestion *node = (ChoiceQuestion *)malloc(sizeof(ChoiceQuestion));
        char buf[MAX_STEM];
        int i;

        if (node == NULL) {
            printf("  [错误] 内存不足。\n");
            return;
        }
        node->next = NULL;

        if (!input_nonempty("请输入题干：", buf, sizeof(buf))) {
            free(node);
            return;
        }
        strncpy(node->stem, buf, MAX_STEM - 1);
        node->stem[MAX_STEM - 1] = '\0';

        /* 依次读入 A~D 四个选项，均不能为空 */
        for (i = 0; i < 4; i++) {
            char prompt[32];
            snprintf(prompt, sizeof(prompt), "请输入选项 %c：", 'A' + i);
            if (!input_nonempty(prompt, buf, sizeof(buf))) {
                free(node);
                return;
            }
            strncpy(node->opt[i], buf, MAX_OPTION - 1);
            node->opt[i][MAX_OPTION - 1] = '\0';
        }

        /* 答案只能是 A~D（允许输入小写，自动转大写） */
        while (1) {
            if (!input_line("请输入正确答案（A~D）：", buf, sizeof(buf))) {
                free(node);
                return;
            }
            node->answer = (char)toupper((unsigned char)buf[0]);
            if ((node->answer >= 'A' && node->answer <= 'D') && strlen(buf) == 1) {
                break;
            }
            printf("  答案必须是 A、B、C、D 中的一个字母。\n");
        }

        node->id = bank->next_id++;          /* 自动编号，保证唯一 */
        insert_choice(bank, node);
        bank_save_all(bank);
        printf("\n  添加成功！该题编号为 %d（系统自动生成，可凭此编号查询/修改/删除）。\n", node->id);
    } else {
        FillQuestion *node = (FillQuestion *)malloc(sizeof(FillQuestion));
        char buf[MAX_STEM];

        if (node == NULL) {
            printf("  [错误] 内存不足。\n");
            return;
        }
        node->next = NULL;

        if (!input_nonempty("请输入题干（空用 ______ 表示）：", buf, sizeof(buf))) {
            free(node);
            return;
        }
        strncpy(node->stem, buf, MAX_STEM - 1);
        node->stem[MAX_STEM - 1] = '\0';

        if (!input_nonempty("请输入答案：", buf, sizeof(buf))) {
            free(node);
            return;
        }
        strncpy(node->answer, buf, MAX_OPTION - 1);
        node->answer[MAX_OPTION - 1] = '\0';

        node->id = bank->next_id++;
        insert_fill(bank, node);
        bank_save_all(bank);
        printf("\n  添加成功！该题编号为 %d。\n", node->id);
    }
}

/*
 * 功能 2：删除试题（按编号）
 * 删除前会显示题目并要求确认；成功/失败都会给出提示。
 */
static void do_delete(Bank *bank)
{
    int id;
    int yes;

    printf("\n========== 删除试题 ==========\n");
    id = input_int_range("请输入要删除的题目编号（输入 0 取消）：", 0, 100000000);
    if (id < 0 || id == 0) {
        return;
    }

    /* 先找到题目，确认存在后再让用户确认 */
    if (find_choice(bank, id) == NULL && find_fill(bank, id) == NULL) {
        printf("\n  删除失败：未找到编号为 %d 的试题。\n", id);
        return;
    }

    printf("\n  即将删除以下试题：\n");
    print_question_by_id(bank, id);

    yes = input_yes_no("\n  确认删除吗？(y/n)：");
    if (yes < 0) {
        return;
    }
    if (!yes) {
        printf("  已取消删除。\n");
        return;
    }

    if (find_choice(bank, id) != NULL) {
        ChoiceQuestion **pp = &bank->choice_head;
        while (*pp != NULL && (*pp)->id != id) {
            pp = &(*pp)->next;
        }
        /* 上面的 find 已经保证结点存在，这里再保险检查一次 */
        if (*pp != NULL) {
            ChoiceQuestion *victim = *pp;
            *pp = victim->next;
            free(victim);
            bank->choice_count--;
            bank_save_all(bank);
            printf("\n  删除成功！\n");
            return;
        }
    }
    if (find_fill(bank, id) != NULL) {
        FillQuestion **pp = &bank->fill_head;
        while (*pp != NULL && (*pp)->id != id) {
            pp = &(*pp)->next;
        }
        if (*pp != NULL) {
            FillQuestion *victim = *pp;
            *pp = victim->next;
            free(victim);
            bank->fill_count--;
            bank_save_all(bank);
            printf("\n  删除成功！\n");
            return;
        }
    }
    printf("\n  删除失败。\n");
}

/*
 * 功能 3：修改试题（局部修改）
 * 按编号找到题目后，菜单列出各个字段，只修改用户指定的那一项。
 */
static void do_modify(Bank *bank)
{
    int id;
    ChoiceQuestion *c;
    FillQuestion   *f;
    int field;
    char buf[MAX_STEM];

    printf("\n========== 修改试题 ==========\n");
    id = input_int_range("请输入要修改的题目编号（输入 0 取消）：", 0, 100000000);
    if (id < 0 || id == 0) {
        return;
    }

    c = find_choice(bank, id);
    f = find_fill(bank, id);
    if (c == NULL && f == NULL) {
        printf("\n  未找到编号为 %d 的试题，无法修改。\n", id);
        return;
    }

    printf("\n  当前题目内容：\n");
    if (c != NULL) {
        print_choice(c);
        printf("\n  请选择要修改的内容：\n");
        printf("    1. 题干\n    2. 选项 A\n    3. 选项 B\n");
        printf("    4. 选项 C\n    5. 选项 D\n    6. 答案\n    0. 取消\n");
        field = input_int_range("请输入序号：", 0, 6);
        if (field < 0 || field == 0) {
            return;
        }
        if (field == 6) {
            while (1) {
                if (!input_line("请输入新的答案（A~D）：", buf, sizeof(buf))) {
                    return;
                }
                if (strlen(buf) == 1) {
                    char ch = (char)toupper((unsigned char)buf[0]);
                    if (ch >= 'A' && ch <= 'D') {
                        c->answer = ch;
                        break;
                    }
                }
                printf("  答案必须是 A、B、C、D 中的一个字母。\n");
            }
        } else if (field == 1) {
            if (!input_nonempty("请输入新的题干：", buf, sizeof(buf))) {
                return;
            }
            strncpy(c->stem, buf, MAX_STEM - 1);
            c->stem[MAX_STEM - 1] = '\0';
        } else {
            int idx = field - 2;             /* 选项 A~D 对应下标 0~3 */
            char prompt[32];
            snprintf(prompt, sizeof(prompt), "请输入新的选项 %c：", 'A' + idx);
            if (!input_nonempty(prompt, buf, sizeof(buf))) {
                return;
            }
            strncpy(c->opt[idx], buf, MAX_OPTION - 1);
            c->opt[idx][MAX_OPTION - 1] = '\0';
        }
    } else {
        print_fill(f);
        printf("\n  请选择要修改的内容：\n");
        printf("    1. 题干\n    2. 答案\n    0. 取消\n");
        field = input_int_range("请输入序号：", 0, 2);
        if (field < 0 || field == 0) {
            return;
        }
        if (field == 1) {
            if (!input_nonempty("请输入新的题干：", buf, sizeof(buf))) {
                return;
            }
            strncpy(f->stem, buf, MAX_STEM - 1);
            f->stem[MAX_STEM - 1] = '\0';
        } else if (field == 2) {
            if (!input_nonempty("请输入新的答案：", buf, sizeof(buf))) {
                return;
            }
            strncpy(f->answer, buf, MAX_OPTION - 1);
            f->answer[MAX_OPTION - 1] = '\0';
        }
    }

    bank_save_all(bank);
    printf("\n  修改成功！\n");
}

/*
 * 功能 4：按编号查询试题，显示全部内容
 */
static void do_query_by_id(Bank *bank)
{
    int id;

    printf("\n========== 按编号查询 ==========\n");
    id = input_int_range("请输入要查询的题目编号（输入 0 取消）：", 0, 100000000);
    if (id < 0 || id == 0) {
        return;
    }
    print_question_by_id(bank, id);
}

/*
 * 功能 5：按题干关键字查询
 * 使用 strstr 判断题干中是否包含用户输入的内容。
 */
static void do_search_by_keyword(Bank *bank)
{
    char keyword[MAX_STEM];
    ChoiceQuestion *c;
    FillQuestion *f;
    int found = 0;

    printf("\n========== 按题干关键字查询 ==========\n");
    if (!input_nonempty("请输入题干关键字：", keyword, sizeof(keyword))) {
        return;
    }

    printf("\n  查询结果：\n");
    for (c = bank->choice_head; c != NULL; c = c->next) {
        if (strstr(c->stem, keyword) != NULL) {
            print_choice(c);
            printf("\n");
            found++;
        }
    }
    for (f = bank->fill_head; f != NULL; f = f->next) {
        if (strstr(f->stem, keyword) != NULL) {
            print_fill(f);
            printf("\n");
            found++;
        }
    }
    if (found == 0) {
        printf("  没有找到题干中包含“%s”的题目。\n", keyword);
    } else {
        printf("  共找到 %d 道题目。\n", found);
    }
}

/*
 * 功能 6：统计题目数量
 */
static void do_statistics(Bank *bank)
{
    printf("\n========== 题目数量统计 ==========\n");
    printf("  选择题：%d 道\n", bank->choice_count);
    printf("  填空题：%d 道\n", bank->fill_count);
    printf("  合  计：%d 道\n", bank->choice_count + bank->fill_count);
}

/*
 * 功能 7：浏览全部题目
 */
static void do_list_all(Bank *bank)
{
    ChoiceQuestion *c;
    FillQuestion *f;

    printf("\n========== 全部题目 ==========\n");
    if (bank->choice_count == 0 && bank->fill_count == 0) {
        printf("  题库目前是空的。\n");
        return;
    }

    printf("\n  ----- 单项选择题（%d 道）-----\n", bank->choice_count);
    for (c = bank->choice_head; c != NULL; c = c->next) {
        print_choice(c);
        printf("\n");
    }

    printf("\n  ----- 填空题（%d 道）-----\n", bank->fill_count);
    for (f = bank->fill_head; f != NULL; f = f->next) {
        print_fill(f);
        printf("\n");
    }
}

/*
 * 功能 8：随机生成试卷与答案
 * - 用户分别输入选择题、填空题的数量（可以为 0，但不能都 < 0 或超过题库数量）
 * - 采用“部分洗牌”算法：先把题目指针放进数组，再用 Fisher-Yates 洗牌，
 *   取前 n 个，保证不重复、顺序随机。
 * - 输出 exam.txt（试卷）和 answer.txt（标准答案）。
 */
static void do_generate_exam(Bank *bank)
{
    int want_choice;
    int want_fill;
    ChoiceQuestion **cpick = NULL;
    FillQuestion   **fpick = NULL;
    ChoiceQuestion *c;
    FillQuestion *f;
    int i, n;
    FILE *fe;
    FILE *fa;
    time_t now;
    char timebuf[64];

    printf("\n========== 随机生成试卷与答案 ==========\n");
    printf("  当前题库：选择题 %d 道，填空题 %d 道。\n", bank->choice_count, bank->fill_count);
    if (bank->choice_count == 0 && bank->fill_count == 0) {
        printf("  题库为空，无法组卷。\n");
        return;
    }

    want_choice = input_int_range("请输入选择题数量：", 0, bank->choice_count);
    if (want_choice < 0) {
        return;
    }
    want_fill = input_int_range("请输入填空题数量：", 0, bank->fill_count);
    if (want_fill < 0) {
        return;
    }
    if (want_choice == 0 && want_fill == 0) {
        printf("  试卷总题数不能为 0，已取消。\n");
        return;
    }

    /* 分配指针数组 */
    if (want_choice > 0) {
        /* 注意：要先把全部选择题放进数组再打乱，所以按“全库数量”分配 */
        cpick = (ChoiceQuestion **)malloc(sizeof(ChoiceQuestion *) * (size_t)bank->choice_count);
        if (cpick == NULL) {
            printf("  [错误] 内存不足。\n");
            return;
        }
    }
    if (want_fill > 0) {
        fpick = (FillQuestion **)malloc(sizeof(FillQuestion *) * (size_t)bank->fill_count);
        if (fpick == NULL) {
            free(cpick);
            printf("  [错误] 内存不足。\n");
            return;
        }
    }

    /* 把选择题指针依次放入数组（链表本身已按编号有序） */
    i = 0;
    if (want_choice > 0) {
        for (c = bank->choice_head; c != NULL; c = c->next) {
            cpick[i++] = c;
        }
        /* Fisher-Yates 洗牌 */
        for (n = bank->choice_count - 1; n > 0; n--) {
            int j = rand() % (n + 1);
            ChoiceQuestion *tmp = cpick[n];
            cpick[n] = cpick[j];
            cpick[j] = tmp;
        }
    }

    /* 填空题同理 */
    i = 0;
    if (want_fill > 0) {
        for (f = bank->fill_head; f != NULL; f = f->next) {
            fpick[i++] = f;
        }
        for (n = bank->fill_count - 1; n > 0; n--) {
            int j = rand() % (n + 1);
            FillQuestion *tmp = fpick[n];
            fpick[n] = fpick[j];
            fpick[j] = tmp;
        }
    }

    /* ---------- 写试卷 ---------- */
    fe = fopen(EXAM_FILE, "w");
    if (fe == NULL) {
        printf("  [错误] 无法写入试卷文件 %s。\n", EXAM_FILE);
        free(cpick);
        free(fpick);
        return;
    }
    now = time(NULL);
    strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", localtime(&now));

    fprintf(fe, "《程序设计基础》随机试卷\n");
    fprintf(fe, "生成时间：%s\n", timebuf);
    fprintf(fe, "总题数：%d（选择题 %d，填空题 %d）\n", want_choice + want_fill, want_choice, want_fill);
    fprintf(fe, "========================================\n\n");

    if (want_choice > 0) {
        fprintf(fe, "一、单项选择题（共 %d 题）\n\n", want_choice);
        for (i = 0; i < want_choice; i++) {
            fprintf(fe, "%d. %s\n", i + 1, cpick[i]->stem);
            fprintf(fe, "    A. %s\n", cpick[i]->opt[0]);
            fprintf(fe, "    B. %s\n", cpick[i]->opt[1]);
            fprintf(fe, "    C. %s\n", cpick[i]->opt[2]);
            fprintf(fe, "    D. %s\n\n", cpick[i]->opt[3]);
        }
    }
    if (want_fill > 0) {
        fprintf(fe, "%s、填空题（共 %d 题）\n\n", want_choice > 0 ? "二" : "一", want_fill);
        for (i = 0; i < want_fill; i++) {
            fprintf(fe, "%d. %s\n\n", i + 1, fpick[i]->stem);
        }
    }
    fclose(fe);

    /* ---------- 写标准答案 ---------- */
    fa = fopen(ANSWER_FILE, "w");
    if (fa == NULL) {
        printf("  [错误] 无法写入答案文件 %s。\n", ANSWER_FILE);
        free(cpick);
        free(fpick);
        return;
    }
    fprintf(fa, "《程序设计基础》随机试卷 · 标准答案\n");
    fprintf(fa, "生成时间：%s\n", timebuf);
    fprintf(fa, "========================================\n\n");

    if (want_choice > 0) {
        fprintf(fa, "一、单项选择题（共 %d 题）\n\n", want_choice);
        for (i = 0; i < want_choice; i++) {
            fprintf(fa, "%d. %c    （题库编号 %d）\n", i + 1, cpick[i]->answer, cpick[i]->id);
        }
        fprintf(fa, "\n");
    }
    if (want_fill > 0) {
        fprintf(fa, "%s、填空题（共 %d 题）\n\n", want_choice > 0 ? "二" : "一", want_fill);
        for (i = 0; i < want_fill; i++) {
            fprintf(fa, "%d. %s    （题库编号 %d）\n", i + 1, fpick[i]->answer, fpick[i]->id);
        }
        fprintf(fa, "\n");
    }
    fclose(fa);

    free(cpick);
    free(fpick);

    printf("\n  生成成功！\n");
    printf("  试卷文件：%s（单项选择题 %d 题，填空题 %d 题）\n", EXAM_FILE, want_choice, want_fill);
    printf("  答案文件：%s\n", ANSWER_FILE);
    printf("  提示：每次生成的题目与顺序都是随机的，重新生成会得到不同的试卷。\n");
}

/*
 * 功能 9：备份全部题目
 * 把当前两个题库分别写到备份文件。
 */
static void do_backup(Bank *bank)
{
    int ok1 = bank_save_choice(bank, BACKUP_CHOICE_FILE);
    int ok2 = bank_save_fill(bank, BACKUP_FILL_FILE);

    printf("\n========== 备份全部题目 ==========\n");
    if (ok1 && ok2) {
        printf("  备份成功！\n");
        printf("  选择题 %d 道 -> %s\n", bank->choice_count, BACKUP_CHOICE_FILE);
        printf("  填空题 %d 道 -> %s\n", bank->fill_count, BACKUP_FILL_FILE);
    } else {
        printf("  备份失败：无法写入备份文件。\n");
    }
}

/*
 * 功能 10：清空全部题目
 * 需要用户确认；确认后释放链表并清空题库文件。
 */
static void do_clear_all(Bank *bank)
{
    int yes;

    printf("\n========== 清空全部题目 ==========\n");
    printf("  当前共有选择题 %d 道、填空题 %d 道。\n", bank->choice_count, bank->fill_count);
    printf("  此操作会删除全部题目且不可恢复，是否确认？\n");
    yes = input_yes_no("  确认清空吗？(y/n)：");
    if (yes < 0) {
        return;
    }
    if (!yes) {
        printf("  已取消。\n");
        return;
    }
    bank_free(bank);
    bank_save_all(bank);
    printf("  已清空全部题目。\n");
}

/*
 * 功能 0：保存并退出
 */
static void do_save_and_exit(Bank *bank)
{
    if (bank_save_all(bank)) {
        printf("\n  数据已保存。\n");
    } else {
        printf("\n  [警告] 数据保存失败，请检查文件写入权限。\n");
    }
}

/* ====================================================================
 *                        五、主菜单与主函数
 * ==================================================================== */

/* 打印主菜单并返回用户选择 */
static int show_menu(void)
{
    int op;

    printf("\n");
    printf("  =================== 主  菜  单 ===================\n");
    printf("      1. 添加试题            2. 删除试题\n");
    printf("      3. 修改试题            4. 按编号查询\n");
    printf("      5. 按题干关键字查询    6. 统计题目数量\n");
    printf("      7. 浏览全部题目        8. 随机生成试卷与答案\n");
    printf("      9. 备份全部题目       10. 清空全部题目\n");
    printf("      0. 退出并保存\n");
    printf("  ==================================================\n");

    op = input_int_range("  请选择功能编号：", 0, 10);
    return op;
}

int main(void)
{
    Bank bank;

    /* Windows 下把控制台代码页切到 UTF-8，避免中文乱码 */
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    /* 用当前时间和时钟初始化随机数发生器，保证每次抽题顺序不同 */
    srand((unsigned int)(time(NULL) ^ (unsigned int)clock()));

    bank_init(&bank);
    if (!bank_load(&bank)) {
        printf("  [错误] 题库加载失败，程序退出。\n");
        return 1;
    }

    clear_screen();
    welcome_screen();
    printf("  当前题库：选择题 %d 道，填空题 %d 道。\n", bank.choice_count, bank.fill_count);
    pause_screen();

    /*
     * 主循环：清屏 -> 显示菜单 -> 执行功能 -> 暂停
     * 当输入结束（g_eof）或用户选择 0 时退出并保存。
     */
    while (!g_eof) {
        int op;

        clear_screen();
        op = show_menu();
        if (op < 0) {                        /* 输入结束 */
            break;
        }
        if (op == 0) {
            do_save_and_exit(&bank);
            break;
        }

        clear_screen();
        switch (op) {
            case 1: do_add(&bank); break;
            case 2: do_delete(&bank); break;
            case 3: do_modify(&bank); break;
            case 4: do_query_by_id(&bank); break;
            case 5: do_search_by_keyword(&bank); break;
            case 6: do_statistics(&bank); break;
            case 7: do_list_all(&bank); break;
            case 8: do_generate_exam(&bank); break;
            case 9: do_backup(&bank); break;
            case 10: do_clear_all(&bank); break;
            default:
                printf("  输入无效。\n");
                break;
        }
        if (!g_eof) {
            pause_screen();
        }
    }

    /* 退出前再保存一次，并释放内存 */
    bank_save_all(&bank);
    bank_free(&bank);
    printf("\n  感谢使用试卷管理系统，再见！\n");
    return 0;
}
