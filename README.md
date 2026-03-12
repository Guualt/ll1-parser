# LL(1) 语法分析器

这是我在**编译原理**课程里的一个实验项目，实现的是一个面向算术表达式的 **LL(1) 语法分析器**。  
整个程序完成了从**简单词法分词**到**LL(1) 预测分析**的基本流程，输入一行表达式后，可以输出 Token 序列、分析栈变化、剩余输入以及每一步对应的分析动作。

这个项目本身不算特别大，但比较完整地把“**词法处理 + 语法分析**”这一套流程串了起来，对理解编译原理里自上而下分析的实现方式挺有帮助。

---

## 项目功能

目前程序支持下面这些内容：

- 识别标识符 `id`
- 识别整数 `num`
- 支持运算符 `+`、`*`
- 支持括号 `(`、`)`
- 基于 LL(1) 分析表进行预测分析
- 输出分析过程中的栈状态、输入串和动作
- 对非法字符和语法错误给出提示
- 对合法输入输出 `ACCEPT`

---

## 使用的文法

本实验采用的表达式文法如下：

```text
E  -> T E'
E' -> + T E' | ε
T  -> F T'
T' -> * F T' | ε
F  -> ( E ) | id | num
```

这个文法已经满足 LL(1) 分析的基本要求，适合直接构造分析表并进行预测分析。

---

## 支持的输入形式

程序支持的输入大概像这样：

```text
(a+12)*b+3
x*(y+2)
a+b*c
```

其中：

- 变量会被识别成 `id`
- 整数会被识别成 `num`
- 不支持减号、除号、浮点数、负数
- 不处理语义问题，只做词法和语法层面的分析

---

## 运行效果

输入一行表达式后，程序会先做分词，再进入 LL(1) 分析过程。  
输出内容包括：

- Token 序列
- 当前分析栈
- 当前剩余输入
- 当前使用的产生式或匹配动作
- 最终是否接受输入

比如合法输入：

```text
(a+12)*b+3
```

最后会输出：

```text
ACCEPT
```

如果输入不合法，比如括号缺失或者连续出现错误符号，程序会给出对应错误提示。

---

## 核心实现思路

### 1. 先做一个简化版词法分析

程序没有单独拆成完整词法分析器，而是在这个实验里直接用一个小型 `tokenize` 函数完成分词。  
它会跳过空白符，然后识别标识符、整数、括号和运算符，并在末尾补一个结束符 `$`。

代码里对应的 Token 类型定义如下：

```cpp
enum class TokType {
    ID,
    NUM,
    PLUS,
    MUL,
    LPAREN,
    RPAREN,
    END,
    INVALID
};
```

分词核心逻辑是按字符种类分类处理，比如字母或下划线开头识别为标识符，数字开头识别为整数，遇到非法字符就直接报错退出。

```cpp
static vector<Token> tokenize(const string& input, string& err) {
    vector<Token> tokens;
    err.clear();

    size_t i = 0;
    while (i < input.size()) {
        char c = input[i];
        if (isspace((unsigned char)c)) { i++; continue; }

        if (isIdStart(c)) {
            size_t j = i + 1;
            while (j < input.size() && isIdChar(input[j])) j++;
            tokens.push_back({ TokType::ID, input.substr(i, j - i) });
            i = j;
            continue;
        }

        if (isdigit((unsigned char)c)) {
            size_t j = i + 1;
            while (j < input.size() && isdigit((unsigned char)input[j])) j++;
            tokens.push_back({ TokType::NUM, input.substr(i, j - i) });
            i = j;
            continue;
        }
    }

    tokens.push_back({ TokType::END, "$" });
    return tokens;
}
```

---

### 2. 手动构造 LL(1) 分析表

这个实验里没有去写 FIRST / FOLLOW 的自动求解程序，而是根据文法手动把分析表写进代码里。  
分析表用的是嵌套 `unordered_map`：

```cpp
unordered_map<string, unordered_map<string, vector<string>>> M;
```

比如：

```cpp
M["E"]["("] = { "T", "E'" };
M["E"]["id"] = { "T", "E'" };
M["E"]["num"] = { "T", "E'" };

M["E'"]["+"] = { "+", "T", "E'" };
M["E'"][")"] = { };
M["E'"]["$"] = { };
```

这里空向量就表示 `ε` 产生式。  
这种写法比较直接，虽然不算特别通用，但对于课程实验来说比较清楚，也方便调试。

---

### 3. 用栈实现预测分析

LL(1) 分析的核心还是“**栈 + 分析表 + 当前输入符号**”。  
程序开始时先把 `$` 和开始符号 `E` 压栈，然后循环比较栈顶符号和当前输入：

```cpp
stack<string> st;
st.push("$");
st.push("E");
```

主循环里分成两种情况：

- 栈顶是终结符：直接和当前输入匹配
- 栈顶是非终结符：查分析表，找到对应产生式后逆序压栈

相关代码如下：

```cpp
while (!st.empty()) {
    string X = st.top();
    string a = tokenToTerminal(tokens[pos]);

    if (X == "$" && a == "$") {
        cout << "ACCEPT\n";
        break;
    }

    if (!isNonTerminal(X)) {
        if (X == a) {
            st.pop();
            pos++;
        } else {
            cout << "ERROR: expected '" << X << "' but got '" << a << "'\n";
            return 0;
        }
    } else {
        if (M.count(X) && M[X].count(a)) {
            vector<string> rhs = M[X][a];
            st.pop();
            for (int i = (int)rhs.size() - 1; i >= 0; i--) {
                st.push(rhs[i]);
            }
        } else {
            cout << "ERROR: no rule for (" << X << ", " << a << ")\n";
            return 0;
        }
    }
}
```

这里比较关键的一点是：**产生式右部要逆序压栈**。  
比如 `E -> T E'`，压栈时要先压 `E'`，再压 `T`，这样下一步栈顶才会先处理 `T`。

---

### 4. 输出分析过程

这个实验里我觉得比较有用的一点，是把分析过程打印出来了，而不是只输出“对 / 错”。  
程序会把：

- 当前栈内容
- 当前剩余输入
- 当前动作

按表格形式输出出来，这样能比较直观地看到 LL(1) 分析到底是怎么一步一步走的。

比如栈的格式化输出是这样做的：

```cpp
static string stackToString(stack<string> st) {
    vector<string> v;
    while (!st.empty()) {
        v.push_back(st.top());
        st.pop();
    }
    reverse(v.begin(), v.end());
    ostringstream oss;
    for (auto& s : v) oss << s << ' ';
    return oss.str();
}
```

因为栈天然是“顶到底”的访问方式，所以这里先弹出来再反转，最后打印成“底到顶”的顺序，会更符合阅读习惯。

---

## 项目结构

这个仓库目前比较简单，核心文件大概就是下面这些：

```text
.
├── lab2.cpp          // LL(1) 语法分析器主程序
└── README.md         // 项目说明
```

如果把实验报告也一起放仓库里，也可以再补一个 `docs/` 目录来存放文档。

---

## 编译与运行

这个项目是标准 C++ 控制台程序，直接用 g++ 就能编译。

### 编译

```bash
g++ lab2.cpp -o lab2
```

### 运行

```bash
./lab2
```

运行后输入一行表达式，例如：

```text
(a+12)*b+3
```

---

## 测试样例

### 合法输入

```text
(a+12)*b+3
```

预期结果：能够顺利完成分析并输出 `ACCEPT`。

### 非法输入 1：括号不匹配

```text
(a+12*b+3
```

预期结果：提示缺少右括号，对应终结符匹配失败。

### 非法输入 2：表达式结构错误

```text
a++b
```

预期结果：在分析表查询阶段报错，提示没有可用产生式。

---


## 说明

这个项目主要是我在**编译原理课程实验**里实现的一个 LL(1) 语法分析器。  
如果你也在学这部分内容，这个项目比较适合作为“从文法到代码实现”的入门练习。
