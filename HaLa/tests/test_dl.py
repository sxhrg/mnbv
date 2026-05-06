"""
HaLa 深度学习模块测试
"""

import pytest
import numpy as np


class TestTensor:
    """Tensor 自动微分测试"""

    def test_tensor_creation(self):
        """张量创建"""
        from hala.dl import tensor, zeros, ones, randn

        t = tensor([1, 2, 3])
        assert t.shape == (3,)

        z = zeros((2, 3))
        assert z.shape == (2, 3)

        o = ones((3, 2))
        assert o.shape == (3, 2)

        r = randn((4, 4))
        assert r.shape == (4, 4)

    def test_tensor_arithmetic(self):
        """张量算术运算"""
        from hala.dl import tensor

        a = tensor([[1.0, 2.0], [3.0, 4.0]])
        b = tensor([[5.0, 6.0], [7.0, 8.0]])

        c = a + b
        assert c.shape == (2, 2)

        d = a * b
        assert d.shape == (2, 2)

    def test_autograd_basic(self):
        """基础自动微分"""
        from hala.dl import tensor

        x = tensor([2.0, 3.0], requires_grad=True)
        y = (x * x).sum()
        y.backward()

        # dy/dx = 2x
        grad = x.grad
        assert abs(grad.data[0] - 4.0) < 1e-6
        assert abs(grad.data[1] - 6.0) < 1e-6


class TestLayers:
    """神经网络层测试"""

    def test_dense_layer(self):
        """全连接层"""
        from hala.dl import Dense, tensor

        layer = Dense(10, 5)
        x = tensor(np.random.randn(3, 10).astype(np.float32))
        out = layer(x)
        assert out.shape == (3, 5)

    def test_sequential_model(self):
        """Sequential 模型"""
        from hala.dl import Sequential, Dense, Activation

        model = Sequential([
            Dense(10, 20),
            Activation('relu'),
            Dense(20, 5),
        ])

        from hala.dl import tensor
        x = tensor(np.random.randn(4, 10).astype(np.float32))
        out = model(x)
        assert out.shape == (4, 5)


class TestActivations:
    """激活函数测试"""

    def test_relu(self):
        """ReLU"""
        from hala.dl import relu, tensor

        x = tensor([-2.0, -1.0, 0.0, 1.0, 2.0])
        y = relu(x)
        expected = [0.0, 0.0, 0.0, 1.0, 2.0]
        for i in range(5):
            assert abs(y.data[i] - expected[i]) < 1e-6

    def test_sigmoid(self):
        """Sigmoid"""
        from hala.dl import sigmoid, tensor

        x = tensor([0.0])
        y = sigmoid(x)
        assert abs(y.data[0] - 0.5) < 1e-6

    def test_softmax(self):
        """Softmax"""
        from hala.dl import softmax, tensor

        x = tensor([[1.0, 2.0, 3.0]])
        y = softmax(x)
        # softmax 输出应和为 1
        assert abs(np.sum(y.data) - 1.0) < 1e-6


class TestLosses:
    """损失函数测试"""

    def test_mse_loss(self):
        """MSE 损失"""
        from hala.dl import mse_loss, tensor

        pred = tensor([1.0, 2.0, 3.0])
        target = tensor([1.0, 2.0, 3.0])
        loss = mse_loss(pred, target)
        assert abs(loss.data) < 1e-6

    def test_cross_entropy(self):
        """交叉熵损失"""
        from hala.dl import cross_entropy, tensor

        # 完美预测时损失应较小
        logits = tensor([[10.0, -10.0, -10.0]])
        target = tensor([0], dtype='int')
        loss = cross_entropy(logits, target)
        assert loss.data < 0.1


class TestOptimizers:
    """优化器测试"""

    def test_sgd(self):
        """SGD 优化器"""
        from hala.dl import SGD, tensor, Parameter

        param = Parameter(tensor([5.0], requires_grad=True))
        optimizer = SGD([param], lr=0.1)

        # 模拟一步梯度下降
        loss = (param * param).sum()
        loss.backward()
        optimizer.step()

        # 参数应减小
        assert param.data[0] < 5.0

    def test_adam(self):
        """Adam 优化器"""
        from hala.dl import Adam, tensor, Parameter

        param = Parameter(tensor([5.0], requires_grad=True))
        optimizer = Adam([param], lr=0.1)

        loss = (param * param).sum()
        loss.backward()
        optimizer.step()

        assert param.data[0] < 5.0


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
