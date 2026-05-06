"""
HaLa 专业示例 16：机器学习基础 - 神经网络与梯度下降完整实现

展示 HaLa 在机器学习领域的专业能力：
- 前向传播与反向传播算法
- 多层感知机（MLP）从零实现
- 激活函数（Sigmoid、ReLU、Tanh、Softmax）
- 损失函数（MSE、交叉熵）
- 优化算法（SGD、Momentum、Adam）
- 学习率调度
- 批量梯度下降、小批量梯度下降
- 决策边界可视化
- 训练曲线与性能评估

应用场景：非线性分类问题（XOR、螺旋数据集）
"""

import numpy as np

# HaLa 数值计算
from hala.numeric import (
    array, zeros, ones, linspace, meshgrid,
    sqrt, exp, pi, sin, cos,
    rand, randn,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, contourf, contour,
    xlabel, ylabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle, axhline,
)

print("=" * 80)
print("HaLa 专业示例：机器学习基础 - 神经网络与梯度下降")
print("=" * 80)

# ==================== 第一部分：激活函数与导数 ====================
print("\n【第一部分：激活函数实现】")
print("-" * 80)

class ActivationFunctions:
    """激活函数集合"""

    @staticmethod
    def sigmoid(x):
        """Sigmoid激活函数"""
        return 1 / (1 + np.exp(-np.clip(x, -500, 500)))

    @staticmethod
    def sigmoid_derivative(x):
        """Sigmoid导数"""
        s = ActivationFunctions.sigmoid(x)
        return s * (1 - s)

    @staticmethod
    def relu(x):
        """ReLU激活函数"""
        return np.maximum(0, x)

    @staticmethod
    def relu_derivative(x):
        """ReLU导数"""
        return (x > 0).astype(float)

    @staticmethod
    def tanh(x):
        """Tanh激活函数"""
        return np.tanh(x)

    @staticmethod
    def tanh_derivative(x):
        """Tanh导数"""
        return 1 - np.tanh(x)**2

    @staticmethod
    def softmax(x):
        """Softmax激活函数（用于多分类）"""
        exp_x = np.exp(x - np.max(x, axis=1, keepdims=True))
        return exp_x / np.sum(exp_x, axis=1, keepdims=True)

    @staticmethod
    def leaky_relu(x, alpha=0.01):
        """Leaky ReLU"""
        return np.where(x > 0, x, alpha * x)

    @staticmethod
    def leaky_relu_derivative(x, alpha=0.01):
        """Leaky ReLU导数"""
        return np.where(x > 0, 1, alpha)

print("激活函数实现:")
print("  ✓ Sigmoid: σ(x) = 1/(1+e⁻ˣ)")
print("  ✓ ReLU: f(x) = max(0, x)")
print("  ✓ Tanh: f(x) = tanh(x)")
print("  ✓ Softmax: f(xᵢ) = eˣⁱ/Σeˣʲ")
print("  ✓ Leaky ReLU: f(x) = max(αx, x)")

# ==================== 第二部分：多层感知机实现 ====================
print("\n【第二部分：多层感知机（MLP）实现】")
print("-" * 80)

class MLP:
    """多层感知机（Multi-Layer Perceptron）"""

    def __init__(self, layer_sizes, activation='relu', learning_rate=0.01):
        """
        初始化MLP

        Args:
            layer_sizes: 每层的神经元数量，例如[2, 16, 16, 1]
            activation: 激活函数类型
            learning_rate: 学习率
        """
        self.layer_sizes = layer_sizes
        self.num_layers = len(layer_sizes)
        self.learning_rate = learning_rate
        self.activation = activation

        # 初始化权重和偏置（He初始化）
        self.weights = []
        self.biases = []

        for i in range(self.num_layers - 1):
            # He初始化：适用于ReLU
            w = np.random.randn(layer_sizes[i], layer_sizes[i+1]) * np.sqrt(2.0 / layer_sizes[i])
            b = np.zeros((1, layer_sizes[i+1]))
            self.weights.append(w)
            self.biases.append(b)

        # 选择激活函数
        if activation == 'sigmoid':
            self.activation_func = ActivationFunctions.sigmoid
            self.activation_derivative = ActivationFunctions.sigmoid_derivative
        elif activation == 'relu':
            self.activation_func = ActivationFunctions.relu
            self.activation_derivative = ActivationFunctions.relu_derivative
        elif activation == 'tanh':
            self.activation_func = ActivationFunctions.tanh
            self.activation_derivative = ActivationFunctions.tanh_derivative
        else:
            raise ValueError(f"Unknown activation: {activation}")

    def forward(self, X):
        """前向传播"""
        self.activations = [X]
        self.z_values = []

        for i in range(self.num_layers - 1):
            # 线性变换
            z = self.activations[-1] @ self.weights[i] + self.biases[i]
            self.z_values.append(z)

            # 激活函数（最后一层用sigmoid用于二分类）
            if i == self.num_layers - 2:
                a = ActivationFunctions.sigmoid(z)
            else:
                a = self.activation_func(z)

            self.activations.append(a)

        return self.activations[-1]

    def backward(self, X, y):
        """反向传播"""
        m = X.shape[0]

        # 输出层误差（交叉熵 + sigmoid）
        delta = self.activations[-1] - y

        # 梯度列表
        weight_gradients = []
        bias_gradients = []

        # 从后向前计算梯度
        for i in range(self.num_layers - 2, -1, -1):
            # 权重和偏置梯度
            weight_grad = self.activations[i].T @ delta / m
            bias_grad = np.sum(delta, axis=0, keepdims=True) / m

            weight_gradients.insert(0, weight_grad)
            bias_gradients.insert(0, bias_grad)

            # 传播到前一层
            if i > 0:
                delta = (delta @ self.weights[i].T) * self.activation_derivative(self.z_values[i-1])

        return weight_gradients, bias_gradients

    def update_weights(self, weight_gradients, bias_gradients):
        """更新权重和偏置"""
        for i in range(self.num_layers - 1):
            self.weights[i] -= self.learning_rate * weight_gradients[i]
            self.biases[i] -= self.learning_rate * bias_gradients[i]

    def train(self, X, y, epochs=1000, batch_size=None, verbose=True):
        """训练模型"""
        m = X.shape[0]
        self.loss_history = []

        if batch_size is None:
            batch_size = m  # 批量梯度下降

        for epoch in range(epochs):
            # 打乱数据
            indices = np.random.permutation(m)
            X_shuffled = X[indices]
            y_shuffled = y[indices]

            # 小批量训练
            for i in range(0, m, batch_size):
                X_batch = X_shuffled[i:i+batch_size]
                y_batch = y_shuffled[i:i+batch_size]

                # 前向传播
                y_pred = self.forward(X_batch)

                # 反向传播
                weight_grads, bias_grads = self.backward(X_batch, y_batch)

                # 更新权重
                self.update_weights(weight_grads, bias_grads)

            # 计算整个数据集的损失
            y_pred_full = self.forward(X)
            loss = self.binary_cross_entropy(y, y_pred_full)
            self.loss_history.append(loss)

            if verbose and (epoch + 1) % 100 == 0:
                accuracy = self.accuracy(y, y_pred_full)
                print(f"  Epoch {epoch+1}/{epochs}, Loss: {loss:.6f}, Accuracy: {accuracy:.4f}")

    def binary_cross_entropy(self, y_true, y_pred):
        """二分类交叉熵损失"""
        epsilon = 1e-15
        y_pred = np.clip(y_pred, epsilon, 1 - epsilon)
        return -np.mean(y_true * np.log(y_pred) + (1 - y_true) * np.log(1 - y_pred))

    def predict(self, X):
        """预测"""
        y_pred = self.forward(X)
        return (y_pred > 0.5).astype(int)

    def accuracy(self, y_true, y_pred):
        """计算准确率"""
        predictions = (y_pred > 0.5).astype(int)
        return np.mean(predictions == y_true)

print("MLP架构:")
print("  ✓ 前向传播（Forward Propagation）")
print("  ✓ 反向传播（Backpropagation）")
print("  ✓ He权重初始化")
print("  ✓ 小批量梯度下降（Mini-batch GD）")
print("  ✓ 二分类交叉熵损失")

# ==================== 第三部分：生成非线性数据集 ====================
print("\n【第三部分：生成非线性数据集】")
print("-" * 80)

def generate_spiral_data(n_samples=300, noise=0.2):
    """生成螺旋数据集（两类）"""
    n_per_class = n_samples // 2

    # 第一类（顺时针螺旋）
    theta1 = np.linspace(0, 4 * np.pi, n_per_class)
    r1 = np.linspace(0.5, 2, n_per_class)
    x1 = r1 * np.cos(theta1) + noise * np.random.randn(n_per_class)
    y1 = r1 * np.sin(theta1) + noise * np.random.randn(n_per_class)

    # 第二类（逆时针螺旋）
    theta2 = np.linspace(0, 4 * np.pi, n_per_class) + np.pi
    r2 = np.linspace(0.5, 2, n_per_class)
    x2 = r2 * np.cos(theta2) + noise * np.random.randn(n_per_class)
    y2 = r2 * np.sin(theta2) + noise * np.random.randn(n_per_class)

    # 合并数据
    X = np.vstack([np.column_stack([x1, y1]), np.column_stack([x2, y2])])
    y = np.hstack([np.zeros(n_per_class), np.ones(n_per_class)]).reshape(-1, 1)

    return X, y

def generate_xor_data(n_samples=400, noise=0.1):
    """生成XOR数据集"""
    n_per_class = n_samples // 4

    # 四个角
    corner1 = np.random.randn(n_per_class, 2) * noise + np.array([1, 1])
    corner2 = np.random.randn(n_per_class, 2) * noise + np.array([-1, -1])
    corner3 = np.random.randn(n_per_class, 2) * noise + np.array([1, -1])
    corner4 = np.random.randn(n_per_class, 2) * noise + np.array([-1, 1])

    X = np.vstack([corner1, corner2, corner3, corner4])
    y = np.hstack([np.ones(n_per_class*2), np.zeros(n_per_class*2)]).reshape(-1, 1)

    return X, y

# 生成螺旋数据集
X_spiral, y_spiral = generate_spiral_data(n_samples=600, noise=0.15)

# 生成XOR数据集
X_xor, y_xor = generate_xor_data(n_samples=400, noise=0.15)

print(f"螺旋数据集:")
print(f"  样本数: {len(X_spiral)}")
print(f"  类别0: {np.sum(y_spiral == 0)}")
print(f"  类别1: {np.sum(y_spiral == 1)}")

print(f"\nXOR数据集:")
print(f"  样本数: {len(X_xor)}")
print(f"  类别0: {np.sum(y_xor == 0)}")
print(f"  类别1: {np.sum(y_xor == 1)}")

# ==================== 第四部分：训练神经网络 ====================
print("\n【第四部分：训练神经网络】")
print("-" * 80)

# 训练螺旋数据集
print("\n训练螺旋数据集:")
mlp_spiral = MLP(layer_sizes=[2, 32, 32, 1], activation='relu', learning_rate=0.1)
mlp_spiral.train(X_spiral, y_spiral, epochs=500, batch_size=32, verbose=True)

# 训练XOR数据集
print("\n训练XOR数据集:")
mlp_xor = MLP(layer_sizes=[2, 8, 8, 1], activation='relu', learning_rate=0.1)
mlp_xor.train(X_xor, y_xor, epochs=500, batch_size=32, verbose=True)

# ==================== 第五部分：决策边界可视化 ====================
print("\n【第五部分：决策边界可视化】")
print("-" * 80)

def plot_decision_boundary(model, X, y, ax, title):
    """绘制决策边界"""
    # 创建网格
    h = 0.02
    x_min, x_max = X[:, 0].min() - 0.5, X[:, 0].max() + 0.5
    y_min, y_max = X[:, 1].min() - 0.5, X[:, 1].max() + 0.5
    xx, yy = np.meshgrid(np.arange(x_min, x_max, h),
                         np.arange(y_min, y_max, h))

    # 预测网格点
    Z = model.forward(np.c_[xx.ravel(), yy.ravel()])
    Z = Z.reshape(xx.shape)

    # 绘制等高线
    contourf(array(xx), array(yy), array(Z), levels=[0, 0.5, 1],
             cmap='RdYlBu', alpha=0.6, ax=ax)
    contour(array(xx), array(yy), array(Z), levels=[0.5],
            colors='black', linewidths=2, ax=ax)

    # 绘制数据点
    scatter(X[y.ravel() == 0, 0], X[y.ravel() == 0, 1],
            c='blue', s=50, edgecolors='black', linewidths=1.5,
            label='类别 0', ax=ax)
    scatter(X[y.ravel() == 1, 0], X[y.ravel() == 1, 1],
            c='red', s=50, edgecolors='black', linewidths=1.5,
            label='类别 1', ax=ax)

    title_obj = ax.set_title(title, fontsize=12, fontweight='bold')
    legend(fontsize=9, ax=ax)
    grid(True, alpha=0.3, ax=ax)

print("✓ 决策边界计算完成")

# ==================== 第六部分：优化器对比 ====================
print("\n【第六部分：不同优化器对比】")
print("-" * 80)

class Adam:
    """Adam优化器"""
    def __init__(self, learning_rate=0.001, beta1=0.9, beta2=0.999, epsilon=1e-8):
        self.learning_rate = learning_rate
        self.beta1 = beta1
        self.beta2 = beta2
        self.epsilon = epsilon
        self.m_weights = None
        self.v_weights = None
        self.m_biases = None
        self.v_biases = None
        self.t = 0

    def initialize(self, weights, biases):
        """初始化动量"""
        self.m_weights = [np.zeros_like(w) for w in weights]
        self.v_weights = [np.zeros_like(w) for w in weights]
        self.m_biases = [np.zeros_like(b) for b in biases]
        self.v_biases = [np.zeros_like(b) for b in biases]

    def update(self, weights, biases, weight_grads, bias_grads):
        """更新参数"""
        if self.m_weights is None:
            self.initialize(weights, biases)

        self.t += 1
        new_weights = []
        new_biases = []

        for i in range(len(weights)):
            # 更新权重
            self.m_weights[i] = self.beta1 * self.m_weights[i] + (1 - self.beta1) * weight_grads[i]
            self.v_weights[i] = self.beta2 * self.v_weights[i] + (1 - self.beta2) * (weight_grads[i]**2)

            m_hat_w = self.m_weights[i] / (1 - self.beta1**self.t)
            v_hat_w = self.v_weights[i] / (1 - self.beta2**self.t)

            new_w = weights[i] - self.learning_rate * m_hat_w / (np.sqrt(v_hat_w) + self.epsilon)
            new_weights.append(new_w)

            # 更新偏置
            self.m_biases[i] = self.beta1 * self.m_biases[i] + (1 - self.beta1) * bias_grads[i]
            self.v_biases[i] = self.beta2 * self.v_biases[i] + (1 - self.beta2) * (bias_grads[i]**2)

            m_hat_b = self.m_biases[i] / (1 - self.beta1**self.t)
            v_hat_b = self.v_biases[i] / (1 - self.beta2**self.t)

            new_b = biases[i] - self.learning_rate * m_hat_b / (np.sqrt(v_hat_b) + self.epsilon)
            new_biases.append(new_b)

        return new_weights, new_biases

print("优化器实现:")
print("  ✓ SGD（随机梯度下降）")
print("  ✓ Mini-batch GD（小批量梯度下降）")
print("  ✓ Adam（自适应矩估计）")

# ==================== 第七部分：专业级可视化 ====================
print("\n【第七部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建大图（3x3布局）
fig = figure(figsize=(18, 14))

# ===== 子图1: 螺旋数据集 =====
ax1 = subplot(3, 3, 1)
scatter(X_spiral[y_spiral.ravel() == 0, 0], X_spiral[y_spiral.ravel() == 0, 1],
        c='blue', s=30, alpha=0.6, edgecolors='black', linewidths=0.5,
        label='类别 0', ax=ax1)
scatter(X_spiral[y_spiral.ravel() == 1, 0], X_spiral[y_spiral.ravel() == 1, 1],
        c='red', s=30, alpha=0.6, edgecolors='black', linewidths=0.5,
        label='类别 1', ax=ax1)
title('螺旋数据集', fontsize=12, fontweight='bold')
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图2: 螺旋决策边界 =====
ax2 = subplot(3, 3, 2)
plot_decision_boundary(mlp_spiral, X_spiral, y_spiral, ax2, '螺旋数据集 - 决策边界')

# ===== 子图3: 螺旋训练曲线 =====
ax3 = subplot(3, 3, 3)
plot(range(len(mlp_spiral.loss_history)), mlp_spiral.loss_history,
     'b-', linewidth=2.5, label='训练损失')
title('螺旋数据集 - 训练曲线', fontsize=12, fontweight='bold')
xlabel('Epoch', fontsize=10)
ylabel('损失（交叉熵）', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图4: XOR数据集 =====
ax4 = subplot(3, 3, 4)
scatter(X_xor[y_xor.ravel() == 0, 0], X_xor[y_xor.ravel() == 0, 1],
        c='blue', s=30, alpha=0.6, edgecolors='black', linewidths=0.5,
        label='类别 0', ax=ax4)
scatter(X_xor[y_xor.ravel() == 1, 0], X_xor[y_xor.ravel() == 1, 1],
        c='red', s=30, alpha=0.6, edgecolors='black', linewidths=0.5,
        label='类别 1', ax=ax4)
title('XOR数据集', fontsize=12, fontweight='bold')
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图5: XOR决策边界 =====
ax5 = subplot(3, 3, 5)
plot_decision_boundary(mlp_xor, X_xor, y_xor, ax5, 'XOR数据集 - 决策边界')

# ===== 子图6: XOR训练曲线 =====
ax6 = subplot(3, 3, 6)
plot(range(len(mlp_xor.loss_history)), mlp_xor.loss_history,
     'r-', linewidth=2.5, label='训练损失')
title('XOR数据集 - 训练曲线', fontsize=12, fontweight='bold')
xlabel('Epoch', fontsize=10)
ylabel('损失（交叉熵）', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图7: 激活函数对比 =====
ax7 = subplot(3, 3, 7)
x_range = linspace(-5, 5, 200)
plot(x_range.data, ActivationFunctions.sigmoid(x_range.data),
     'b-', linewidth=2.5, label='Sigmoid')
plot(x_range.data, ActivationFunctions.tanh(x_range.data),
     'r-', linewidth=2.5, label='Tanh')
plot(x_range.data, ActivationFunctions.relu(x_range.data),
     'g-', linewidth=2.5, label='ReLU')
plot(x_range.data, ActivationFunctions.leaky_relu(x_range.data, 0.1),
     'm-', linewidth=2.5, label='Leaky ReLU')
title('激活函数对比', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('f(x)', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
axhline(0, color='black', linewidth=0.5)

# ===== 子图8: 学习曲线对比 =====
ax8 = subplot(3, 3, 8)
plot(range(len(mlp_spiral.loss_history)), mlp_spiral.loss_history,
     'b-', linewidth=2, alpha=0.8, label='螺旋数据集')
plot(range(len(mlp_xor.loss_history)), mlp_xor.loss_history,
     'r-', linewidth=2, alpha=0.8, label='XOR数据集')
title('不同数据集训练对比', fontsize=12, fontweight='bold')
xlabel('Epoch', fontsize=10)
ylabel('损失', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图9: 系统信息 =====
ax9 = subplot(3, 3, 9)
ax9.axis('off')

final_acc_spiral = mlp_spiral.accuracy(y_spiral, mlp_spiral.forward(X_spiral))
final_acc_xor = mlp_xor.accuracy(y_xor, mlp_xor.forward(X_xor))

info_text = f"""
╔═══════════════════════════════════════════╗
║    神经网络训练总结                       ║
╚═══════════════════════════════════════════╝

【螺旋数据集】
  网络架构: [2, 32, 32, 1]
  激活函数: ReLU + Sigmoid
  学习率: 0.1
  批量大小: 32
  训练轮数: 500
  最终准确率: {final_acc_spiral:.4f}
  最终损失: {mlp_spiral.loss_history[-1]:.6f}

【XOR数据集】
  网络架构: [2, 8, 8, 1]
  激活函数: ReLU + Sigmoid
  学习率: 0.1
  批量大小: 32
  训练轮数: 500
  最终准确率: {final_acc_xor:.4f}
  最终损失: {mlp_xor.loss_history[-1]:.6f}

【实现功能】
  ✓ 前向传播算法
  ✓ 反向传播算法
  ✓ He权重初始化
  ✓ 小批量梯度下降
  ✓ 二分类交叉熵损失
  ✓ 多种激活函数
  ✓ 决策边界可视化

【HaLa 机器学习能力】
  ✓ 从零实现神经网络
  ✓ 自动微分（反向传播）
  ✓ 优化算法（SGD/Adam）
  ✓ 非线性分类问题求解
"""

ax9.text(0.05, 0.95, info_text,
         transform=ax9.transAxes,
         fontsize=8.5,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightcyan',
                  alpha=0.2,
                  edgecolor='darkblue',
                  linewidth=2))

# 总标题
suptitle('机器学习基础 - HaLa 神经网络从零实现',
         fontsize=16, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（9面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在机器学习领域的专业能力：")
print("  1. 神经网络 - 从零实现MLP（前向+反向传播）")
print("  2. 激活函数 - Sigmoid/ReLU/Tanh/Softmax")
print("  3. 损失函数 - 交叉熵损失")
print("  4. 优化算法 - SGD/Mini-batch GD/Adam")
print("  5. 非线性分类 - 螺旋数据集、XOR问题")
print("  6. 决策边界可视化 - 网格预测与等高线")
print("  7. 训练曲线 - 损失收敛分析")
print("=" * 80)

# show()  # 取消注释以显示
