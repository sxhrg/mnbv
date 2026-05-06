"""
HaLa 深度学习新模块测试
"""

import pytest
import numpy as np


class TestMLP:
    """MLP 测试"""

    def test_mlp_forward(self):
        from hala.dl.architectures import MLP
        mlp = MLP([10, 32, 16, 5])
        x = np.random.randn(4, 10).astype(np.float32)
        out = mlp(x)
        assert out.shape == (4, 5)

    def test_mlp_activations(self):
        from hala.dl.architectures import MLP
        for act in ['relu', 'tanh', 'sigmoid']:
            mlp = MLP([5, 10, 3], activation=act)
            out = mlp(np.random.randn(2, 5).astype(np.float32))
            assert out.shape == (2, 3)


class TestLeNet5:
    """LeNet-5 测试"""

    def test_lenet_forward(self):
        from hala.dl.architectures import LeNet5
        net = LeNet5(num_classes=10)
        x = np.random.randn(1, 1, 32, 32).astype(np.float32)
        out = net(x)
        assert out.shape == (1, 10)


class TestResidualBlock:
    """残差块测试"""

    def test_residual_block(self):
        from hala.dl.architectures import ResidualBlock
        block = ResidualBlock(16, 16, downsample=False)
        x = np.random.randn(1, 16, 8, 8).astype(np.float32)
        out = block.forward(x)
        assert out.shape == (1, 16, 8, 8)


class TestAutoEncoder:
    """自编码器测试"""

    def test_ae_forward(self):
        from hala.dl.generative import AutoEncoder
        ae = AutoEncoder(784, 32, [256, 128])
        x = np.random.rand(4, 784).astype(np.float32)
        recon, z = ae.forward(x)
        assert recon.shape == (4, 784)
        assert z.shape == (4, 32)

    def test_ae_loss(self):
        from hala.dl.generative import AutoEncoder
        ae = AutoEncoder(100, 10)
        x = np.random.rand(4, 100).astype(np.float32)
        recon, z = ae.forward(x)
        loss = ae.loss(x, recon)
        assert loss >= 0


class TestVAE:
    """VAE 测试"""

    def test_vae_forward(self):
        from hala.dl.generative import VAE
        vae = VAE(784, 32)
        x = np.random.rand(4, 784).astype(np.float32)
        recon, mu, log_var = vae.forward(x)
        assert recon.shape == (4, 784)
        assert mu.shape == (4, 32)

    def test_vae_loss(self):
        from hala.dl.generative import VAE
        vae = VAE(100, 10)
        x = np.random.rand(4, 100).astype(np.float32)
        recon, mu, log_var = vae.forward(x)
        total, recon_loss, kl = vae.loss(x, recon, mu, log_var)
        assert total >= 0
        assert kl >= 0

    def test_vae_sample(self):
        from hala.dl.generative import VAE
        vae = VAE(100, 10)
        samples = vae.sample(5)
        assert samples.shape == (5, 100)


class TestGAN:
    """GAN 测试"""

    def test_gan_generate(self):
        from hala.dl.generative import GAN
        gan = GAN(latent_dim=50, output_dim=100)
        samples = gan.sample(3)
        assert samples.shape == (3, 100)

    def test_gan_discriminator(self):
        from hala.dl.generative import GAN
        gan = GAN(latent_dim=50, output_dim=100)
        x = np.random.randn(3, 100).astype(np.float32)
        scores = gan.discriminator_forward(x)
        assert scores.shape == (3, 1)
        assert np.all(scores >= 0) and np.all(scores <= 1)


class TestWGAN:
    """WGAN 测试"""

    def test_wgan_generate(self):
        from hala.dl.generative import WGAN
        wgan = WGAN(latent_dim=50, output_dim=100)
        samples = wgan.sample(3)
        assert samples.shape == (3, 100)

    def test_wasserstein_loss(self):
        from hala.dl.generative import WGAN
        wgan = WGAN()
        real = np.array([[0.5], [0.8], [0.9]])
        fake = np.array([[-0.1], [0.2], [0.3]])
        loss = wgan.wasserstein_loss(real, fake)
        assert isinstance(loss, float)


class TestAugmentation:
    """数据增强测试"""

    def test_random_crop(self):
        from hala.dl.augmentation import random_crop
        img = np.random.rand(3, 32, 32)
        cropped = random_crop(img, (28, 28))
        assert cropped.shape == (3, 28, 28)

    def test_random_flip(self):
        from hala.dl.augmentation import random_flip_horizontal
        img = np.random.rand(3, 32, 32)
        flipped = random_flip_horizontal(img, p=1.0)
        assert flipped.shape == img.shape
        assert np.allclose(flipped[:, :, ::-1], img)

    def test_cutout(self):
        from hala.dl.augmentation import cutout
        img = np.ones((3, 32, 32))
        result = cutout(img, n_holes=1, hole_size=8)
        assert result.shape == img.shape
        # 应该有一些零值
        assert np.sum(result == 0) > 0

    def test_mixup(self):
        from hala.dl.augmentation import mixup
        x1 = np.ones((4, 10))
        y1 = np.array([1, 0, 0, 0])
        x2 = np.zeros((4, 10))
        y2 = np.array([0, 1, 0, 0])
        x_mix, y_mix, lam = mixup(x1, y1, x2, y2, alpha=1.0)
        assert x_mix.shape == (4, 10)

    def test_compose(self):
        from hala.dl.augmentation import Compose, random_flip_horizontal
        transform = Compose([
            lambda img: random_flip_horizontal(img, p=0.5),
        ])
        img = np.random.rand(3, 32, 32)
        result = transform(img)
        assert result.shape == img.shape


class TestRegularization:
    """正则化测试"""

    def test_dropout(self):
        from hala.dl.regularization import dropout
        x = np.ones((4, 10))
        out = dropout(x, p=0.5, training=True)
        assert out.shape == x.shape
        # 推理模式不改变
        out_eval = dropout(x, p=0.5, training=False)
        assert np.allclose(out_eval, x)

    def test_l1_reg(self):
        from hala.dl.regularization import l1_regularization
        params = [np.array([1.0, -2.0, 3.0])]
        loss = l1_regularization(params, lambda_=0.1)
        assert np.isclose(loss, 0.1 * 6.0)

    def test_l2_reg(self):
        from hala.dl.regularization import l2_regularization
        params = [np.array([3.0, 4.0])]
        loss = l2_regularization(params, lambda_=0.5)
        assert np.isclose(loss, 0.5 * 25.0)

    def test_batch_norm(self):
        from hala.dl.regularization import batch_norm
        x = np.random.randn(4, 3, 8, 8)
        gamma = np.ones(3)
        beta = np.zeros(3)
        out = batch_norm(x, gamma, beta)
        assert out.shape == x.shape

    def test_label_smoothing(self):
        from hala.dl.regularization import label_smoothing
        targets = np.array([0, 1, 2])
        smoothed = label_smoothing(targets, n_classes=3, epsilon=0.1)
        assert smoothed.shape == (3, 3)
        # 正确类别应该有最大值
        for i in range(3):
            assert smoothed[i, targets[i]] > smoothed[i, (targets[i] + 1) % 3]

    def test_early_stopping(self):
        from hala.dl.regularization import EarlyStopping
        es = EarlyStopping(patience=3)
        assert es(1.0) is False
        assert es(0.9) is False
        assert es(0.95) is False
        assert es(0.96) is False
        assert es(0.97) is True  # 3 次没改善


class TestFunctional:
    """函数式接口测试"""

    def test_linear(self):
        from hala.dl.functional import linear
        x = np.random.randn(4, 10)
        W = np.random.randn(5, 10)
        b = np.random.randn(5)
        out = linear(x, W, b)
        assert out.shape == (4, 5)

    def test_conv2d(self):
        from hala.dl.functional import conv2d
        x = np.random.randn(1, 3, 8, 8)
        W = np.random.randn(16, 3, 3, 3)
        out = conv2d(x, W, padding=1)
        assert out.shape == (1, 16, 8, 8)

    def test_max_pool2d(self):
        from hala.dl.functional import max_pool2d
        x = np.random.randn(1, 3, 8, 8)
        out = max_pool2d(x, kernel_size=2)
        assert out.shape == (1, 3, 4, 4)

    def test_softmax(self):
        from hala.dl.functional import softmax
        x = np.array([[1.0, 2.0, 3.0]])
        out = softmax(x)
        assert np.isclose(out.sum(), 1.0)

    def test_cross_entropy(self):
        from hala.dl.functional import cross_entropy
        logits = np.array([[2.0, 1.0, 0.1]])
        targets = np.array([0])
        loss = cross_entropy(logits, targets)
        assert loss > 0

    def test_interpolate(self):
        from hala.dl.functional import interpolate
        x = np.random.randn(1, 3, 4, 4)
        out = interpolate(x, size=(8, 8))
        assert out.shape == (1, 3, 8, 8)
