"""
HaLa 交互式解释器 (REPL)

提供交互式命令行环境。
"""

import sys
import traceback
from typing import Dict, Any, Optional


def create_namespace() -> Dict[str, Any]:
    """
    创建 REPL 命名空间

    预导入常用模块和函数。
    """
    namespace = {
        '__name__': '__hala__',
        '__doc__': 'HaLa 交互式环境',
    }

    # 导入数值计算模块
    try:
        from hala.numeric import (
            Matrix, array, zeros, ones, eye, diag,
            det, inv, eig, svd, qr, lu, cholesky,
            norm, rank, trace, solve
        )
        from hala.numeric.matrix import linspace, arange, rand, randn

        namespace.update({
            'Matrix': Matrix,
            'array': array,
            'zeros': zeros,
            'ones': ones,
            'eye': eye,
            'diag': diag,
            'linspace': linspace,
            'arange': arange,
            'rand': rand,
            'randn': randn,
            'det': det,
            'inv': inv,
            'eig': eig,
            'svd': svd,
            'qr': qr,
            'lu': lu,
            'cholesky': cholesky,
            'norm': norm,
            'rank': rank,
            'trace': trace,
            'solve': solve,
        })
    except ImportError as e:
        print(f"警告: 无法导入数值计算模块: {e}")

    # 导入符号计算模块
    try:
        from hala.symbolic import (
            Symbol, symbols, Function,
            Integer, Rational, Float, pi, E, I, oo,
            sqrt, exp, log, ln, sin, cos, tan,
            simplify, expand, factor, collect,
            diff, integrate, limit, series,
            solve as sym_solve, dsolve
        )

        namespace.update({
            'Symbol': Symbol,
            'symbols': symbols,
            'Function': Function,
            'Integer': Integer,
            'Rational': Rational,
            'Float': Float,
            'pi': pi,
            'E': E,
            'I': I,
            'oo': oo,
            'sqrt': sqrt,
            'exp': exp,
            'log': log,
            'ln': ln,
            'sin': sin,
            'cos': cos,
            'tan': tan,
            'simplify': simplify,
            'expand': expand,
            'factor': factor,
            'collect': collect,
            'diff': diff,
            'integrate': integrate,
            'limit': limit,
            'series': series,
            'sym_solve': sym_solve,
            'dsolve': dsolve,
        })
    except ImportError as e:
        print(f"警告: 无法导入符号计算模块: {e}")

    # 导入可视化模块
    try:
        from hala.visualization import (
            plot, scatter, bar, hist,
            contour, contourf, imshow,
            plot3d, scatter3d, surface, wireframe,
            figure, subplot, subplots,
            show, savefig, close,
            title, xlabel, ylabel,
            legend, grid, axis,
            xlim, ylim
        )

        namespace.update({
            'plot': plot,
            'scatter': scatter,
            'bar': bar,
            'hist': hist,
            'contour': contour,
            'contourf': contourf,
            'imshow': imshow,
            'plot3d': plot3d,
            'scatter3d': scatter3d,
            'surface': surface,
            'wireframe': wireframe,
            'figure': figure,
            'subplot': subplot,
            'subplots': subplots,
            'show': show,
            'savefig': savefig,
            'close': close,
            'title': title,
            'xlabel': xlabel,
            'ylabel': ylabel,
            'legend': legend,
            'grid': grid,
            'axis': axis,
            'xlim': xlim,
            'ylim': ylim,
        })
    except ImportError as e:
        print(f"警告: 无法导入可视化模块: {e}")

    # 导入 NumPy（作为备用）
    try:
        import numpy as np
        namespace['np'] = np
    except ImportError:
        pass

    # 导入信号处理模块
    try:
        from hala.signal import (
            butter, cheby1, firwin, lfilter, filtfilt, freqz,
            periodogram, welch, spectrogram, stft, istft,
            cwt, dwt, idwt, wavedec, waverec,
        )
        namespace.update({
            'butter': butter, 'cheby1': cheby1, 'firwin': firwin,
            'lfilter': lfilter, 'filtfilt': filtfilt, 'freqz': freqz,
            'periodogram': periodogram, 'welch': welch,
            'spectrogram': spectrogram, 'stft': stft, 'istft': istft,
            'cwt': cwt, 'dwt': dwt, 'idwt': idwt,
            'wavedec': wavedec, 'waverec': waverec,
        })
    except ImportError:
        pass

    # 导入统计模块
    try:
        from hala.stats import (
            mean, median, std, var, describe,
            ttest_1samp, ttest_ind, pearsonr, spearmanr,
        )
        namespace.update({
            'mean': mean, 'median': median, 'std': std, 'var': var,
            'describe': describe,
            'ttest_1samp': ttest_1samp, 'ttest_ind': ttest_ind,
            'pearsonr': pearsonr, 'spearmanr': spearmanr,
        })
    except ImportError:
        pass

    # 导入控制系统模块
    try:
        from hala.control import (
            tf, ss, zpk, feedback,
            bode, nyquist, rlocus,
            step_response, impulse_response,
            margin, c2d,
        )
        namespace.update({
            'tf': tf, 'ss': ss, 'zpk': zpk, 'feedback': feedback,
            'bode': bode, 'nyquist': nyquist, 'rlocus': rlocus,
            'step_response': step_response, 'impulse_response': impulse_response,
            'margin': margin, 'c2d': c2d,
        })
    except ImportError:
        pass

    # 导入优化模块
    try:
        from hala.numeric import fft, ifft, fftfreq, fftshift
        namespace.update({
            'fft': fft, 'ifft': ifft,
            'fftfreq': fftfreq, 'fftshift': fftshift,
        })
    except ImportError:
        pass

    # 内置帮助函数
    def help_hala(obj=None):
        """HaLa 帮助函数"""
        if obj is None:
            print("""
HaLa 帮助
=========

数值计算:
  array, zeros, ones, eye, diag  - 创建矩阵
  linspace, arange, rand, randn  - 创建数组
  det, inv, eig, svd, qr, lu     - 线性代数
  solve, norm, rank, trace       - 矩阵运算
  fft, ifft, fftfreq, fftshift   - 傅里叶变换

符号计算:
  symbols, Symbol, Function      - 创建符号
  simplify, expand, factor       - 代数运算
  diff, integrate, limit, series - 微积分
  sym_solve, dsolve              - 方程求解

信号处理:
  butter, firwin, filtfilt       - 滤波器设计
  periodogram, welch, stft       - 频谱分析
  cwt, dwt, wavedec              - 小波变换

统计分析:
  mean, median, std, var         - 描述统计
  ttest_1samp, ttest_ind         - 假设检验
  pearsonr, spearmanr            - 相关分析

控制系统:
  tf, ss, zpk, feedback          - 系统建模
  bode, nyquist, rlocus          - 频域分析
  step_response, margin, c2d     - 时域分析

可视化:
  plot, scatter, bar, hist       - 2D 绑图
  plot3d, surface, wireframe     - 3D 绑图
  figure, subplot, show, savefig - 图形管理

输入 help(函数名) 查看具体函数的帮助。
输入 exit() 退出。
""")
        else:
            __builtins__['help'](obj)

    namespace['help'] = help_hala

    return namespace


class REPL:
    """
    HaLa 交互式解释器

    提供类似 Python/MATLAB 的交互式环境。
    """

    def __init__(self):
        self.namespace = create_namespace()
        self.history = []
        self.prompt = "hala> "
        self.continuation_prompt = "...   "
        self._running = False

    def run(self):
        """运行 REPL 主循环"""
        self._running = True

        while self._running:
            try:
                # 读取输入
                code = self._read_input()
                if code is None:
                    continue

                # 执行代码
                result = self._execute(code)

                # 显示结果
                if result is not None:
                    self._display_result(result)

            except KeyboardInterrupt:
                print("\n键盘中断")
            except EOFError:
                print("\n再见!")
                break

    def _read_input(self) -> Optional[str]:
        """读取用户输入，支持多行"""
        try:
            line = input(self.prompt)
        except EOFError:
            raise

        if not line.strip():
            return None

        # 检查是否需要继续输入（多行）
        lines = [line]
        while self._needs_continuation(lines):
            try:
                continuation = input(self.continuation_prompt)
                lines.append(continuation)
            except EOFError:
                break

        code = '\n'.join(lines)
        self.history.append(code)
        return code

    def _needs_continuation(self, lines: list) -> bool:
        """检查是否需要继续输入"""
        code = '\n'.join(lines)

        # 检查括号是否匹配
        open_parens = code.count('(') - code.count(')')
        open_brackets = code.count('[') - code.count(']')
        open_braces = code.count('{') - code.count('}')

        if open_parens > 0 or open_brackets > 0 or open_braces > 0:
            return True

        # 检查是否以冒号结尾（如 if, for, def 等）
        stripped = code.rstrip()
        if stripped.endswith(':'):
            return True

        # 检查是否以反斜杠结尾（行继续）
        if stripped.endswith('\\'):
            return True

        # 尝试编译，看是否有语法错误
        try:
            compile(code, '<input>', 'exec')
            return False
        except SyntaxError as e:
            # 如果是 "unexpected EOF" 类型的错误，需要继续输入
            if 'unexpected EOF' in str(e) or 'EOF while' in str(e):
                return True
            return False

    def _execute(self, code: str) -> Any:
        """执行代码"""
        # 检查特殊命令
        stripped = code.strip()

        if stripped in ('exit', 'exit()', 'quit', 'quit()'):
            self._running = False
            print("再见!")
            return None

        if stripped in ('clear', 'clear()'):
            # 清屏
            print('\033[2J\033[H', end='')
            return None

        try:
            # 首先尝试作为表达式求值
            try:
                compiled = compile(code, '<input>', 'eval')
                result = eval(compiled, self.namespace)
                # 保存最后一个结果到 ans
                self.namespace['ans'] = result
                return result
            except SyntaxError:
                pass

            # 作为语句执行
            compiled = compile(code, '<input>', 'exec')
            exec(compiled, self.namespace)
            return None

        except Exception as e:
            self._handle_error(e)
            return None

    def _display_result(self, result: Any):
        """显示结果"""
        if result is None:
            return

        # 使用 SymPy 的美观打印（如果可用）
        try:
            import sympy
            if isinstance(result, sympy.Basic):
                sympy.pprint(result)
                return
        except ImportError:
            pass

        # 默认打印
        print(repr(result))

    def _handle_error(self, error: Exception):
        """处理错误"""
        # 获取简化的错误信息
        error_type = type(error).__name__
        error_msg = str(error)

        print(f"{error_type}: {error_msg}")

        # 在调试模式下显示完整堆栈
        if self.namespace.get('_debug', False):
            traceback.print_exc()


def run_repl():
    """运行 REPL 的便捷函数"""
    repl = REPL()
    repl.run()


if __name__ == '__main__':
    run_repl()
