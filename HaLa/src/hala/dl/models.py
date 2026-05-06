"""
HaLa 深度学习 - 模型

提供神经网络模型的构建和训练。
"""

from typing import List, Optional, Dict, Tuple, Union, Callable
import numpy as np
import pickle
from pathlib import Path

from hala.dl.layers import Layer
from hala.dl.losses import Loss, MSELoss, CrossEntropyLoss
from hala.dl.optimizers import Optimizer, Adam


class Model:
    """神经网络模型基类"""

    def __init__(self, name: str = 'model'):
        self.name = name
        self.layers: List[Layer] = []
        self.optimizer: Optional[Optimizer] = None
        self.loss_fn: Optional[Loss] = None
        self._built = False

    def add(self, layer: Layer) -> 'Model':
        """添加层"""
        self.layers.append(layer)
        return self

    def compile(self, optimizer: Union[str, Optimizer] = 'adam',
                loss: Union[str, Loss] = 'mse',
                metrics: Optional[List[str]] = None) -> None:
        """编译模型"""
        # 设置优化器
        if isinstance(optimizer, str):
            optimizer_map = {
                'adam': Adam(),
                'sgd': __import__('hala.dl.optimizers', fromlist=['SGD']).SGD(),
                'rmsprop': __import__('hala.dl.optimizers', fromlist=['RMSprop']).RMSprop(),
            }
            self.optimizer = optimizer_map.get(optimizer, Adam())
        else:
            self.optimizer = optimizer

        # 设置损失函数
        if isinstance(loss, str):
            loss_map = {
                'mse': MSELoss(),
                'cross_entropy': CrossEntropyLoss(),
                'categorical_crossentropy': CrossEntropyLoss(),
                'bce': __import__('hala.dl.losses', fromlist=['BCELoss']).BCELoss(),
                'binary_crossentropy': __import__('hala.dl.losses', fromlist=['BCELoss']).BCELoss(),
            }
            self.loss_fn = loss_map.get(loss, MSELoss())
        else:
            self.loss_fn = loss

        self.metrics = metrics or []

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        """前向传播"""
        for layer in self.layers:
            x = layer(x, training=training)
        return x

    def backward(self, loss_grad: np.ndarray) -> None:
        """反向传播"""
        grad = loss_grad
        for layer in reversed(self.layers):
            if hasattr(layer, 'backward'):
                grad = layer.backward(grad)

    def __call__(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        return self.forward(x, training)

    def predict(self, x: np.ndarray) -> np.ndarray:
        """预测"""
        return self.forward(x, training=False)

    def fit(self, x: np.ndarray, y: np.ndarray,
            epochs: int = 10, batch_size: int = 32,
            validation_data: Optional[Tuple[np.ndarray, np.ndarray]] = None,
            verbose: int = 1, callbacks: Optional[List] = None) -> Dict:
        """训练模型"""
        history = {'loss': [], 'val_loss': []}

        n_samples = len(x)
        n_batches = (n_samples + batch_size - 1) // batch_size

        for epoch in range(epochs):
            # 打乱数据
            indices = np.random.permutation(n_samples)
            x_shuffled = x[indices]
            y_shuffled = y[indices]

            epoch_loss = 0

            for batch in range(n_batches):
                start = batch * batch_size
                end = min(start + batch_size, n_samples)

                x_batch = x_shuffled[start:end]
                y_batch = y_shuffled[start:end]

                # 前向传播
                y_pred = self.forward(x_batch, training=True)

                # 计算损失
                loss = self.loss_fn(y_pred, y_batch)
                epoch_loss += loss

                # 反向传播
                loss_grad = self.loss_fn.gradient(y_pred, y_batch)
                self.backward(loss_grad)

                # 更新参数
                self.optimizer.step(self.layers)

            epoch_loss /= n_batches
            history['loss'].append(epoch_loss)

            # 验证
            val_loss = None
            if validation_data is not None:
                x_val, y_val = validation_data
                y_val_pred = self.predict(x_val)
                val_loss = self.loss_fn(y_val_pred, y_val)
                history['val_loss'].append(val_loss)

            if verbose:
                msg = f"Epoch {epoch + 1}/{epochs} - loss: {epoch_loss:.4f}"
                if val_loss is not None:
                    msg += f" - val_loss: {val_loss:.4f}"
                print(msg)

        return history

    def evaluate(self, x: np.ndarray, y: np.ndarray,
                 batch_size: int = 32) -> Tuple[float, Dict]:
        """评估模型"""
        y_pred = self.predict(x)
        loss = self.loss_fn(y_pred, y)

        metrics = {}
        if 'accuracy' in self.metrics:
            if y_pred.ndim > 1 and y_pred.shape[1] > 1:
                pred_labels = np.argmax(y_pred, axis=1)
                true_labels = np.argmax(y, axis=1) if y.ndim > 1 else y
            else:
                pred_labels = (y_pred > 0.5).astype(int).flatten()
                true_labels = y.flatten()
            metrics['accuracy'] = np.mean(pred_labels == true_labels)

        return loss, metrics

    def summary(self) -> None:
        """打印模型摘要"""
        print(f"Model: {self.name}")
        print("=" * 60)
        print(f"{'Layer':<20} {'Output Shape':<20} {'Params':<10}")
        print("=" * 60)

        total_params = 0
        for i, layer in enumerate(self.layers):
            layer_name = f"{layer.__class__.__name__}"
            if layer.name:
                layer_name += f" ({layer.name})"

            output_shape = str(layer.output_shape) if layer.output_shape else "?"

            n_params = sum(p.size for p in layer.params.values())
            total_params += n_params

            print(f"{layer_name:<20} {output_shape:<20} {n_params:<10}")

        print("=" * 60)
        print(f"Total params: {total_params:,}")

    def get_weights(self) -> List[Dict[str, np.ndarray]]:
        """获取所有权重"""
        return [layer.params.copy() for layer in self.layers]

    def set_weights(self, weights: List[Dict[str, np.ndarray]]) -> None:
        """设置权重"""
        for layer, w in zip(self.layers, weights):
            layer._params = w.copy()


class Sequential(Model):
    """顺序模型"""

    def __init__(self, layers: Optional[List[Layer]] = None, name: str = 'sequential'):
        super().__init__(name)
        if layers:
            for layer in layers:
                self.add(layer)


def save_model(model: Model, path: str) -> None:
    """保存模型"""
    path = Path(path)

    data = {
        'name': model.name,
        'layers': [],
        'weights': model.get_weights(),
    }

    for layer in model.layers:
        layer_data = {
            'class': layer.__class__.__name__,
            'config': layer.get_config(),
        }
        data['layers'].append(layer_data)

    with open(path, 'wb') as f:
        pickle.dump(data, f)


def load_model(path: str) -> Model:
    """加载模型"""
    path = Path(path)

    with open(path, 'rb') as f:
        data = pickle.load(f)

    model = Sequential(name=data['name'])

    # 重建层
    import hala.dl.layers as layers_module
    for layer_data in data['layers']:
        layer_class = getattr(layers_module, layer_data['class'])
        # 简化：只使用 name
        layer = layer_class(name=layer_data['config'].get('name'))
        model.add(layer)

    # 设置权重
    model.set_weights(data['weights'])

    return model


# 函数式 API
class Input:
    """输入层（用于函数式 API）"""

    def __init__(self, shape: Tuple):
        self.shape = shape
        self.output = None


def create_model(inputs: Input, outputs: Layer) -> Model:
    """从函数式 API 创建模型"""
    # 简化实现：假设是线性结构
    model = Sequential()
    # 需要追踪层的连接关系
    return model
