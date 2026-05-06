"""
HaLa 深度学习 - 生成模型

提供 VAE、GAN、WGAN、AutoEncoder 等生成模型。纯 NumPy 实现。
"""

import numpy as np
from typing import Optional, Tuple, List


def _relu(x):
    return np.maximum(0, x)

def _sigmoid(x):
    return 1.0 / (1.0 + np.exp(-np.clip(x, -500, 500)))

def _leaky_relu(x, alpha=0.2):
    return np.where(x > 0, x, alpha * x)

def _linear(x, W, b=None):
    out = x @ W.T
    if b is not None:
        out += b
    return out

def _init_weight(shape):
    fan_in = np.prod(shape[1:])
    std = np.sqrt(2.0 / fan_in)
    return np.random.randn(*shape).astype(np.float32) * std


# ============ AutoEncoder ============

class AutoEncoder:
    """
    基础自编码器

    参数
    ----
    input_dim : int — 输入维度
    hidden_dims : list of int — 编码器隐藏层维度
    latent_dim : int — 潜在空间维度
    activation : str — 激活函数
    """

    def __init__(self, input_dim: int, latent_dim: int,
                 hidden_dims: List[int] = None, activation: str = 'relu'):
        if hidden_dims is None:
            hidden_dims = [256, 128]

        self.activation = activation

        # 编码器权重
        self.enc_weights = []
        self.enc_biases = []
        dims = [input_dim] + hidden_dims + [latent_dim]
        for i in range(len(dims) - 1):
            self.enc_weights.append(_init_weight((dims[i + 1], dims[i])))
            self.enc_biases.append(np.zeros(dims[i + 1], dtype=np.float32))

        # 解码器权重（镜像结构）
        self.dec_weights = []
        self.dec_biases = []
        dec_dims = [latent_dim] + hidden_dims[::-1] + [input_dim]
        for i in range(len(dec_dims) - 1):
            self.dec_weights.append(_init_weight((dec_dims[i + 1], dec_dims[i])))
            self.dec_biases.append(np.zeros(dec_dims[i + 1], dtype=np.float32))

    def _activate(self, x):
        if self.activation == 'relu':
            return _relu(x)
        elif self.activation == 'leaky_relu':
            return _leaky_relu(x)
        return np.tanh(x)

    def encode(self, x: np.ndarray) -> np.ndarray:
        """编码"""
        for i, (W, b) in enumerate(zip(self.enc_weights, self.enc_biases)):
            x = _linear(x, W, b)
            if i < len(self.enc_weights) - 1:
                x = self._activate(x)
        return x

    def decode(self, z: np.ndarray) -> np.ndarray:
        """解码"""
        x = z
        for i, (W, b) in enumerate(zip(self.dec_weights, self.dec_biases)):
            x = _linear(x, W, b)
            if i < len(self.dec_weights) - 1:
                x = self._activate(x)
            else:
                x = _sigmoid(x)  # 输出层用 sigmoid
        return x

    def forward(self, x: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """前向传播，返回 (重构, 潜在表示)"""
        z = self.encode(x)
        x_recon = self.decode(z)
        return x_recon, z

    def loss(self, x: np.ndarray, x_recon: np.ndarray) -> float:
        """重构损失 (MSE)"""
        return float(np.mean((x - x_recon) ** 2))


# ============ VAE ============

class VAE:
    """
    变分自编码器 (Variational AutoEncoder)

    参数
    ----
    input_dim : int — 输入维度
    latent_dim : int — 潜在空间维度
    hidden_dims : list of int — 隐藏层维度
    """

    def __init__(self, input_dim: int, latent_dim: int,
                 hidden_dims: List[int] = None):
        if hidden_dims is None:
            hidden_dims = [256, 128]

        self.latent_dim = latent_dim

        # 编码器
        self.enc_weights = []
        self.enc_biases = []
        dims = [input_dim] + hidden_dims
        for i in range(len(dims) - 1):
            self.enc_weights.append(_init_weight((dims[i + 1], dims[i])))
            self.enc_biases.append(np.zeros(dims[i + 1], dtype=np.float32))

        # mu 和 log_var 层
        last_hidden = hidden_dims[-1]
        self.mu_w = _init_weight((latent_dim, last_hidden))
        self.mu_b = np.zeros(latent_dim, dtype=np.float32)
        self.logvar_w = _init_weight((latent_dim, last_hidden))
        self.logvar_b = np.zeros(latent_dim, dtype=np.float32)

        # 解码器
        self.dec_weights = []
        self.dec_biases = []
        dec_dims = [latent_dim] + hidden_dims[::-1] + [input_dim]
        for i in range(len(dec_dims) - 1):
            self.dec_weights.append(_init_weight((dec_dims[i + 1], dec_dims[i])))
            self.dec_biases.append(np.zeros(dec_dims[i + 1], dtype=np.float32))

    def encode(self, x: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """编码，返回 (mu, log_var)"""
        h = x
        for W, b in zip(self.enc_weights, self.enc_biases):
            h = _relu(_linear(h, W, b))

        mu = _linear(h, self.mu_w, self.mu_b)
        log_var = _linear(h, self.logvar_w, self.logvar_b)
        return mu, log_var

    def reparameterize(self, mu: np.ndarray, log_var: np.ndarray) -> np.ndarray:
        """重参数化技巧: z = mu + std * eps"""
        std = np.exp(0.5 * log_var)
        eps = np.random.randn(*mu.shape).astype(np.float32)
        return mu + std * eps

    def decode(self, z: np.ndarray) -> np.ndarray:
        """解码"""
        x = z
        for i, (W, b) in enumerate(zip(self.dec_weights, self.dec_biases)):
            x = _linear(x, W, b)
            if i < len(self.dec_weights) - 1:
                x = _relu(x)
            else:
                x = _sigmoid(x)
        return x

    def forward(self, x: np.ndarray) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
        """前向传播，返回 (重构, mu, log_var)"""
        mu, log_var = self.encode(x)
        z = self.reparameterize(mu, log_var)
        x_recon = self.decode(z)
        return x_recon, mu, log_var

    def loss(self, x: np.ndarray, x_recon: np.ndarray,
             mu: np.ndarray, log_var: np.ndarray,
             beta: float = 1.0) -> Tuple[float, float, float]:
        """
        VAE 损失 = 重构损失 + β * KL 散度

        返回
        ----
        total_loss, recon_loss, kl_loss : float
        """
        recon_loss = float(np.mean((x - x_recon) ** 2))
        kl_loss = float(-0.5 * np.mean(1 + log_var - mu ** 2 - np.exp(log_var)))
        total = recon_loss + beta * kl_loss
        return total, recon_loss, kl_loss

    def sample(self, n_samples: int = 1) -> np.ndarray:
        """从先验采样并解码"""
        z = np.random.randn(n_samples, self.latent_dim).astype(np.float32)
        return self.decode(z)


# ============ GAN ============

class GAN:
    """
    生成对抗网络 (Generative Adversarial Network)

    参数
    ----
    latent_dim : int — 噪声维度
    gen_dims : list of int — 生成器隐藏层维度
    disc_dims : list of int — 判别器隐藏层维度
    output_dim : int — 输出维度
    """

    def __init__(self, latent_dim: int = 100, output_dim: int = 784,
                 gen_dims: List[int] = None, disc_dims: List[int] = None):
        if gen_dims is None:
            gen_dims = [256, 512]
        if disc_dims is None:
            disc_dims = [512, 256]

        self.latent_dim = latent_dim
        self.output_dim = output_dim

        # 生成器
        self.gen_weights = []
        self.gen_biases = []
        g_dims = [latent_dim] + gen_dims + [output_dim]
        for i in range(len(g_dims) - 1):
            self.gen_weights.append(_init_weight((g_dims[i + 1], g_dims[i])))
            self.gen_biases.append(np.zeros(g_dims[i + 1], dtype=np.float32))

        # 判别器
        self.disc_weights = []
        self.disc_biases = []
        d_dims = [output_dim] + disc_dims + [1]
        for i in range(len(d_dims) - 1):
            self.disc_weights.append(_init_weight((d_dims[i + 1], d_dims[i])))
            self.disc_biases.append(np.zeros(d_dims[i + 1], dtype=np.float32))

    def generator_forward(self, z: np.ndarray) -> np.ndarray:
        """生成器前向传播"""
        x = z
        for i, (W, b) in enumerate(zip(self.gen_weights, self.gen_biases)):
            x = _linear(x, W, b)
            if i < len(self.gen_weights) - 1:
                x = _leaky_relu(x, 0.2)
            else:
                x = np.tanh(x)
        return x

    def discriminator_forward(self, x: np.ndarray) -> np.ndarray:
        """判别器前向传播"""
        for i, (W, b) in enumerate(zip(self.disc_weights, self.disc_biases)):
            x = _linear(x, W, b)
            if i < len(self.disc_weights) - 1:
                x = _leaky_relu(x, 0.2)
            else:
                x = _sigmoid(x)
        return x

    def generator_loss(self, fake_scores: np.ndarray) -> float:
        """生成器损失: -log(D(G(z)))"""
        return float(-np.mean(np.log(np.clip(fake_scores, 1e-8, 1.0))))

    def discriminator_loss(self, real_scores: np.ndarray,
                           fake_scores: np.ndarray) -> float:
        """判别器损失: -[log(D(x)) + log(1-D(G(z)))]"""
        real_loss = -np.mean(np.log(np.clip(real_scores, 1e-8, 1.0)))
        fake_loss = -np.mean(np.log(np.clip(1 - fake_scores, 1e-8, 1.0)))
        return float(real_loss + fake_loss)

    def sample(self, n_samples: int = 1) -> np.ndarray:
        """生成样本"""
        z = np.random.randn(n_samples, self.latent_dim).astype(np.float32)
        return self.generator_forward(z)


# ============ WGAN ============

class WGAN:
    """
    Wasserstein GAN（带梯度惩罚）

    参数
    ----
    latent_dim : int — 噪声维度
    output_dim : int — 输出维度
    gen_dims : list of int — 生成器隐藏层
    critic_dims : list of int — 评论家隐藏层
    lambda_gp : float — 梯度惩罚系数
    """

    def __init__(self, latent_dim: int = 100, output_dim: int = 784,
                 gen_dims: List[int] = None, critic_dims: List[int] = None,
                 lambda_gp: float = 10.0):
        if gen_dims is None:
            gen_dims = [256, 512]
        if critic_dims is None:
            critic_dims = [512, 256]

        self.latent_dim = latent_dim
        self.lambda_gp = lambda_gp

        # 生成器（同 GAN）
        self.gen_weights = []
        self.gen_biases = []
        g_dims = [latent_dim] + gen_dims + [output_dim]
        for i in range(len(g_dims) - 1):
            self.gen_weights.append(_init_weight((g_dims[i + 1], g_dims[i])))
            self.gen_biases.append(np.zeros(g_dims[i + 1], dtype=np.float32))

        # 评论家（无 sigmoid）
        self.critic_weights = []
        self.critic_biases = []
        c_dims = [output_dim] + critic_dims + [1]
        for i in range(len(c_dims) - 1):
            self.critic_weights.append(_init_weight((c_dims[i + 1], c_dims[i])))
            self.critic_biases.append(np.zeros(c_dims[i + 1], dtype=np.float32))

    def generator_forward(self, z: np.ndarray) -> np.ndarray:
        x = z
        for i, (W, b) in enumerate(zip(self.gen_weights, self.gen_biases)):
            x = _linear(x, W, b)
            if i < len(self.gen_weights) - 1:
                x = _leaky_relu(x, 0.2)
            else:
                x = np.tanh(x)
        return x

    def critic_forward(self, x: np.ndarray) -> np.ndarray:
        """评论家前向（无 sigmoid）"""
        for i, (W, b) in enumerate(zip(self.critic_weights, self.critic_biases)):
            x = _linear(x, W, b)
            if i < len(self.critic_weights) - 1:
                x = _leaky_relu(x, 0.2)
        return x

    def wasserstein_loss(self, real_scores: np.ndarray,
                         fake_scores: np.ndarray) -> float:
        """Wasserstein 距离估计"""
        return float(np.mean(fake_scores) - np.mean(real_scores))

    def gradient_penalty(self, real_data: np.ndarray,
                         fake_data: np.ndarray) -> float:
        """梯度惩罚（数值近似）"""
        batch_size = real_data.shape[0]
        alpha = np.random.rand(batch_size, 1).astype(np.float32)
        interpolated = alpha * real_data + (1 - alpha) * fake_data

        delta = 1e-5
        grad_norm = 0.0
        score = self.critic_forward(interpolated)

        for i in range(interpolated.shape[1]):
            interp_p = interpolated.copy()
            interp_p[:, i] += delta
            score_p = self.critic_forward(interp_p)
            grad_i = (score_p - score) / delta
            grad_norm += grad_i ** 2

        grad_norm = np.sqrt(grad_norm + 1e-12)
        penalty = float(self.lambda_gp * np.mean((grad_norm - 1) ** 2))
        return penalty

    def sample(self, n_samples: int = 1) -> np.ndarray:
        z = np.random.randn(n_samples, self.latent_dim).astype(np.float32)
        return self.generator_forward(z)


# ============ Denoising AutoEncoder ============

class DenoisingAE(AutoEncoder):
    """
    去噪自编码器

    在输入中添加噪声，训练网络恢复干净输入。

    参数
    ----
    input_dim : int
    latent_dim : int
    hidden_dims : list of int
    noise_factor : float — 噪声强度
    """

    def __init__(self, input_dim: int, latent_dim: int,
                 hidden_dims: List[int] = None, noise_factor: float = 0.3):
        super().__init__(input_dim, latent_dim, hidden_dims)
        self.noise_factor = noise_factor

    def add_noise(self, x: np.ndarray) -> np.ndarray:
        """添加高斯噪声"""
        noise = np.random.randn(*x.shape).astype(np.float32) * self.noise_factor
        return np.clip(x + noise, 0.0, 1.0)

    def forward(self, x: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """前向传播（自动添加噪声）"""
        x_noisy = self.add_noise(x)
        z = self.encode(x_noisy)
        x_recon = self.decode(z)
        return x_recon, z
