"""
HaLa Notebook 显示模块

实现在 Jupyter Notebook 中的美观输出。
"""

from typing import Any, Optional
from enum import Enum
import html as html_module
import warnings

try:
    from IPython.display import display, Latex, HTML, Math
    from IPython.core.getipython import get_ipython
    IPYTHON_AVAILABLE = True
except ImportError:
    IPYTHON_AVAILABLE = False
    display = None
    Latex = None
    HTML = None
    Math = None


class DisplayMode(Enum):
    """显示模式"""
    LATEX = "latex"          # LaTeX 数学公式
    UNICODE = "unicode"      # Unicode 文本
    PLAIN = "plain"          # 纯文本
    HTML = "html"            # HTML 格式


# 全局显示配置
_display_config = {
    "mode": DisplayMode.LATEX,
    "use_mathjax": True,
    "equation_numbering": False,
    "inline_limit": 80,  # 行内显示的字符限制
}


def init_notebook(
    latex: bool = True,
    matplotlib_inline: bool = True,
    high_dpi: bool = True,
    equation_numbering: bool = False
):
    """
    初始化 Jupyter Notebook 环境

    配置 HaLa 在 Notebook 中的显示效果。

    Args:
        latex: 启用 LaTeX 显示
        matplotlib_inline: 启用 matplotlib 内联显示
        high_dpi: 启用高 DPI 图形
        equation_numbering: 启用方程编号

    Examples:
        >>> from hala.notebook import init_notebook
        >>> init_notebook()
    """
    if not IPYTHON_AVAILABLE:
        warnings.warn("IPython/Jupyter 不可用，notebook 功能将被禁用")
        return

    ipython = get_ipython()
    if ipython is None:
        warnings.warn("未在 IPython 环境中运行")
        return

    # 配置 matplotlib
    if matplotlib_inline:
        try:
            ipython.run_line_magic('matplotlib', 'inline')

            # 高 DPI 设置
            if high_dpi:
                ipython.run_line_magic('config', "InlineBackend.figure_format = 'retina'")
        except Exception as e:
            warnings.warn(f"配置 matplotlib 失败: {e}")

    # 配置 LaTeX 显示
    if latex:
        enable_latex()
        _display_config["equation_numbering"] = equation_numbering

    # 注册 HaLa 类型的显示函数
    _register_formatters(ipython)

    print("✓ HaLa Notebook 环境已初始化")
    if latex:
        print("✓ LaTeX 公式渲染已启用")
    if matplotlib_inline:
        print("✓ Matplotlib 内联显示已启用")


def enable_latex():
    """启用 LaTeX 显示模式"""
    _display_config["mode"] = DisplayMode.LATEX
    _display_config["use_mathjax"] = True


def disable_latex():
    """禁用 LaTeX，使用 Unicode 显示"""
    _display_config["mode"] = DisplayMode.UNICODE


def set_display_mode(mode: DisplayMode):
    """
    设置显示模式

    Args:
        mode: 显示模式 (LATEX, UNICODE, PLAIN, HTML)
    """
    _display_config["mode"] = mode


def display_object(obj: Any, title: Optional[str] = None):
    """
    Display a structured notebook object using the active notebook renderer.

    Falls back to Markdown/plain text outside IPython.
    """
    from hala.notebook.export import to_html, to_markdown

    if not IPYTHON_AVAILABLE:
        if title:
            print(title)
            print("=" * len(title))
        print(to_markdown(obj))
        return

    try:
        html = to_html(obj)
        if title:
            html = (
                f'<div><h4 style="margin: 0 0 12px;">'
                f'{html_module.escape(title)}</h4>{html}</div>'
            )
        display(HTML(html))
    except Exception as e:
        warnings.warn(f"Failed to render notebook object: {e}")
        print(obj)


def _register_formatters(ipython):
    """注册自定义类型的格式化器"""
    try:
        # 注册 SymPy 类型的 LaTeX 显示
        import sympy as sp

        def sympy_latex_repr(obj):
            if _display_config["mode"] == DisplayMode.LATEX:
                latex_str = sp.latex(obj)
                return f"$${latex_str}$$"
            return None

        # 为 SymPy 表达式注册格式化器
        formatter = ipython.display_formatter.formatters['text/latex']
        formatter.for_type(sp.Basic, sympy_latex_repr)

    except ImportError:
        pass

    try:
        # 注册 HaLa Matrix 类型的显示
        from hala.numeric.matrix import Matrix

        def matrix_html_repr(obj):
            """Matrix 的 HTML 表示"""
            import numpy as np

            if obj.size > 1000:  # 大矩阵只显示部分
                return f"<pre>Matrix{obj.shape} (显示省略，矩阵过大)</pre>"

            # 生成 HTML 表格
            html = '<table style="border-collapse: collapse; font-family: monospace;">'

            data = obj.data
            if data.ndim == 1:
                data = data.reshape(1, -1)
            elif data.ndim > 2:
                return f"<pre>{repr(obj)}</pre>"

            rows, cols = data.shape
            max_rows = min(rows, 20)
            max_cols = min(cols, 10)

            for i in range(max_rows):
                html += '<tr>'
                for j in range(max_cols):
                    val = data[i, j]
                    if isinstance(val, (int, np.integer)):
                        cell = str(val)
                    elif isinstance(val, (float, np.floating)):
                        cell = f"{val:.6g}"
                    else:
                        cell = str(val)

                    html += f'<td style="padding: 4px 8px; text-align: right; border: 1px solid #ddd;">{cell}</td>'

                if cols > max_cols:
                    html += '<td style="padding: 4px 8px;">...</td>'
                html += '</tr>'

            if rows > max_rows:
                html += '<tr><td colspan="100%" style="text-align: center;">...</td></tr>'

            html += '</table>'
            html = f'<div><b>Matrix{obj.shape}</b><br/>{html}</div>'
            return html

        formatter = ipython.display_formatter.formatters['text/html']
        formatter.for_type(Matrix, matrix_html_repr)

    except ImportError:
        pass

    try:
        import inspect
        from hala.notebook import _foundation as notebook_foundation
        from hala.notebook.export import to_html as notebook_to_html

        formatter = ipython.display_formatter.formatters['text/html']
        extra_type_names = {"DiagnosticRecord", "PythonSurfaceBackendPacket"}
        for attr in vars(notebook_foundation).values():
            if not inspect.isclass(attr):
                continue
            if not (
                attr.__name__.startswith("Notebook")
                or attr.__name__ in extra_type_names
            ):
                continue
            formatter.for_type(
                attr,
                lambda obj, _to_html=notebook_to_html: _to_html(obj),
            )

    except ImportError:
        pass


def display_equation(expr: Any, label: Optional[str] = None):
    """
    显示数学方程

    Args:
        expr: 符号表达式
        label: 方程标签

    Examples:
        >>> from hala.symbolic import symbols, sin, cos
        >>> from hala.notebook import display_equation
        >>> x = symbols('x')
        >>> display_equation(sin(x)**2 + cos(x)**2, "恒等式")
    """
    if not IPYTHON_AVAILABLE:
        print(expr)
        return

    try:
        import sympy as sp
        latex_str = sp.latex(expr)

        if label:
            output = f"$${label}: \\quad {latex_str}$$"
        else:
            output = f"$${latex_str}$$"

        display(Latex(output))
    except Exception as e:
        print(f"显示失败: {e}")
        print(expr)


def display_matrix(matrix: Any, label: Optional[str] = None):
    """
    以矩阵形式显示

    Args:
        matrix: 矩阵对象
        label: 标签
    """
    if not IPYTHON_AVAILABLE:
        print(matrix)
        return

    try:
        import sympy as sp

        # 转换为 SymPy 矩阵
        if hasattr(matrix, 'data'):  # HaLa Matrix
            mat = sp.Matrix(matrix.data.tolist())
        else:
            mat = sp.Matrix(matrix)

        latex_str = sp.latex(mat)

        if label:
            output = f"$${label} = {latex_str}$$"
        else:
            output = f"$${latex_str}$$"

        display(Latex(output))
    except Exception as e:
        print(f"显示失败: {e}")
        print(matrix)


def display_steps(steps: list, title: Optional[str] = None):
    """
    分步显示推导过程

    Args:
        steps: 步骤列表，每个元素为 (描述, 表达式) 或 表达式
        title: 标题

    Examples:
        >>> from hala.symbolic import symbols, expand, factor
        >>> x = symbols('x')
        >>> expr = (x + 1)**2
        >>> display_steps([
        ...     ("原式", expr),
        ...     ("展开", expand(expr)),
        ...     ("因式分解", factor(expand(expr)))
        ... ], "化简过程")
    """
    if not IPYTHON_AVAILABLE:
        if title:
            print(f"\n{title}\n{'=' * len(title)}")
        for i, step in enumerate(steps, 1):
            if isinstance(step, tuple):
                desc, expr = step
                print(f"{i}. {desc}: {expr}")
            else:
                print(f"{i}. {step}")
        return

    try:
        import sympy as sp

        html = ""
        if title:
            html += f"<h4>{title}</h4>"

        html += "<ol>"
        for step in steps:
            if isinstance(step, tuple):
                desc, expr = step
                latex_str = sp.latex(expr)
                html += f'<li><b>{desc}:</b> $${latex_str}$$</li>'
            else:
                latex_str = sp.latex(step)
                html += f'<li>$${latex_str}$$</li>'
        html += "</ol>"

        display(HTML(html))
    except Exception as e:
        print(f"显示失败: {e}")
        if title:
            print(f"\n{title}")
        for step in steps:
            print(step)


class ProgressiveDisplay:
    """渐进式显示助手"""

    def __init__(self, title: Optional[str] = None):
        self.title = title
        self.steps = []

    def add_step(self, description: str, expression: Any):
        """添加一个步骤"""
        self.steps.append((description, expression))
        return self

    def show(self):
        """显示所有步骤"""
        display_steps(self.steps, self.title)
        return self

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_val, exc_tb):
        if exc_type is None:
            self.show()
