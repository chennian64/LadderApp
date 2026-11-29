# Markdown渲染测试

## 1. 基本文本格式

这是普通文本，支持**粗体**、*斜体*和`行内代码`。

## 2. 代码高亮测试

```javascript
// JavaScript代码示例
function factorial(n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

class Calculator {
    constructor() {
        this.value = 0;
    }
    
    add(n) {
        this.value += n;
        return this;
    }
}
```

```python
# Python代码示例
def quick_sort(arr):
    if len(arr) <= 1:
        return arr
    pivot = arr[len(arr) // 2]
    left = [x for x in arr if x < pivot]
    middle = [x for x in arr if x == pivot]
    right = [x for x in arr if x > pivot]
    return quick_sort(left) + middle + quick_sort(right)
```

## 3. 数学公式测试

行内公式：$E = mc^2$

独立公式：
$$
\frac{-b \pm \sqrt{b^2 - 4ac}}{2a}
$$

## 4. 流程图测试

```mermaid
graph TD
    A[开始] --> B{是否有数据?}
    B -->|是| C[处理数据]
    B -->|否| D[获取数据]
    C --> E[结束]
    D --> B
```

## 5. 表格测试

| 功能 | 支持情况 | 说明 |
|------|----------|------|
| Markdown | ✅ | 基本语法 |
| 代码高亮 | ✅ | 内置实现 |
| 数学公式 | ✅ | MathJax |
| 流程图 | ✅ | Mermaid |

## 6. 列表测试

有序列表：
1. 第一项
2. 第二项
3. 第三项

无序列表：
- 项目一
- 项目二
- 项目三