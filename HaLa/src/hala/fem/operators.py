"""
HaLa 有限元微分算子

提供梯度、散度、旋度等微分算子。
"""

try:
    import fenics as fe
    HAS_FENICS = True
except ImportError:
    try:
        import dolfin as fe
        HAS_FENICS = True
    except ImportError:
        HAS_FENICS = False


def _check_fenics():
    if not HAS_FENICS:
        raise ImportError("有限元模块需要 FEniCS 库")


# 微分算子
def grad(f):
    """
    梯度算子

    对标量函数 f，返回 ∇f
    """
    _check_fenics()
    return fe.grad(f)


def div(f):
    """
    散度算子

    对向量函数 f，返回 ∇·f
    """
    _check_fenics()
    return fe.div(f)


def curl(f):
    """
    旋度算子

    对向量函数 f，返回 ∇×f
    """
    _check_fenics()
    return fe.curl(f)


def nabla_grad(f):
    """
    梯度算子（张量形式）
    """
    _check_fenics()
    return fe.nabla_grad(f)


def nabla_div(f):
    """
    散度算子（张量形式）
    """
    _check_fenics()
    return fe.nabla_div(f)


# 内积和点积
def inner(a, b):
    """
    内积

    对于向量: a·b
    对于张量: A:B = sum(A_ij * B_ij)
    """
    _check_fenics()
    return fe.inner(a, b)


def dot(a, b):
    """
    点积

    对于向量: a·b
    对于矩阵-向量: A·b
    """
    _check_fenics()
    return fe.dot(a, b)


def cross(a, b):
    """
    叉积

    a × b
    """
    _check_fenics()
    return fe.cross(a, b)


def outer(a, b):
    """
    外积

    a ⊗ b
    """
    _check_fenics()
    return fe.outer(a, b)


# 积分测度
class _DxMeasure:
    """体积积分测度"""

    def __init__(self):
        _check_fenics()
        self._dx = fe.dx

    def __rmul__(self, integrand):
        return integrand * self._dx

    def __call__(self, subdomain=None):
        if subdomain is not None:
            return fe.dx(subdomain)
        return self._dx


class _DsMeasure:
    """边界积分测度"""

    def __init__(self):
        _check_fenics()
        self._ds = fe.ds

    def __rmul__(self, integrand):
        return integrand * self._ds

    def __call__(self, subdomain=None):
        if subdomain is not None:
            return fe.ds(subdomain)
        return self._ds


class _DSMeasure:
    """内部面积分测度"""

    def __init__(self):
        _check_fenics()
        self._dS = fe.dS

    def __rmul__(self, integrand):
        return integrand * self._dS

    def __call__(self, subdomain=None):
        if subdomain is not None:
            return fe.dS(subdomain)
        return self._dS


# 创建测度实例
if HAS_FENICS:
    dx = fe.dx  # 体积积分
    ds = fe.ds  # 边界积分
    dS = fe.dS  # 内部面积分
else:
    dx = None
    ds = None
    dS = None


# 其他常用函数
def sqrt(x):
    """平方根"""
    _check_fenics()
    return fe.sqrt(x)


def exp(x):
    """指数函数"""
    _check_fenics()
    return fe.exp(x)


def ln(x):
    """自然对数"""
    _check_fenics()
    return fe.ln(x)


def sin(x):
    """正弦函数"""
    _check_fenics()
    return fe.sin(x)


def cos(x):
    """余弦函数"""
    _check_fenics()
    return fe.cos(x)


def tan(x):
    """正切函数"""
    _check_fenics()
    return fe.tan(x)


def abs_val(x):
    """绝对值"""
    _check_fenics()
    return fe.abs(x)


def sign(x):
    """符号函数"""
    _check_fenics()
    return fe.sign(x)


def conditional(condition, true_val, false_val):
    """条件表达式"""
    _check_fenics()
    return fe.conditional(condition, true_val, false_val)


# 张量操作
def tr(A):
    """矩阵的迹"""
    _check_fenics()
    return fe.tr(A)


def det(A):
    """矩阵的行列式"""
    _check_fenics()
    return fe.det(A)


def inv(A):
    """矩阵的逆"""
    _check_fenics()
    return fe.inv(A)


def sym(A):
    """对称部分"""
    _check_fenics()
    return fe.sym(A)


def skew(A):
    """反对称部分"""
    _check_fenics()
    return fe.skew(A)


def dev(A):
    """偏量部分"""
    _check_fenics()
    return fe.dev(A)


# 常用张量
def Identity(dim):
    """单位张量"""
    _check_fenics()
    return fe.Identity(dim)
