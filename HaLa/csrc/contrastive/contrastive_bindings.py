"""
Python bindings for HaLa Contrastive Learning Module
"""

import ctypes
import numpy as np
from typing import List, Tuple, Optional
import os

class SimCLR:
    """SimCLR: Simple Framework for Contrastive Learning"""

    def __init__(self, projection_dim: int = 128, temperature: float = 0.5):
        self.projection_dim = projection_dim
        self.temperature = temperature

    def normalize(self, embeddings: np.ndarray) -> np.ndarray:
        """L2 normalize embeddings"""
        norms = np.linalg.norm(embeddings, axis=1, keepdims=True)
        return embeddings / (norms + 1e-8)

    def compute_loss(self, embeddings_i: np.ndarray, embeddings_j: np.ndarray) -> float:
        """Compute NT-Xent loss"""
        batch_size = embeddings_i.shape[0]

        # Normalize
        z_i = self.normalize(embeddings_i)
        z_j = self.normalize(embeddings_j)

        # Compute similarity matrix
        representations = np.concatenate([z_i, z_j], axis=0)
        similarity_matrix = np.matmul(representations, representations.T)

        # Create labels
        labels = np.arange(batch_size)
        labels = np.concatenate([labels + batch_size, labels])

        # Mask out self-similarity
        mask = np.eye(2 * batch_size, dtype=bool)
        similarity_matrix = similarity_matrix[~mask].reshape(2 * batch_size, -1)

        # Compute loss
        similarity_matrix = similarity_matrix / self.temperature
        loss = 0.0

        for i in range(2 * batch_size):
            pos_idx = labels[i]
            if pos_idx >= i:
                pos_idx -= 1

            pos_sim = similarity_matrix[i, pos_idx]
            log_sum_exp = np.log(np.sum(np.exp(similarity_matrix[i])))
            loss += -pos_sim + log_sum_exp

        return loss / (2 * batch_size)


class MoCo:
    """MoCo: Momentum Contrast"""

    def __init__(self, queue_size: int = 65536, momentum: float = 0.999, temperature: float = 0.07):
        self.queue_size = queue_size
        self.momentum = momentum
        self.temperature = temperature
        self.queue = []

    def enqueue(self, keys: np.ndarray):
        """Add keys to memory queue"""
        for key in keys:
            if len(self.queue) >= self.queue_size:
                self.queue.pop(0)
            self.queue.append(key)

    def compute_loss(self, queries: np.ndarray, keys: np.ndarray) -> float:
        """Compute contrastive loss with memory queue"""
        batch_size = queries.shape[0]
        loss = 0.0

        for i in range(batch_size):
            # Positive pair
            pos_sim = np.dot(queries[i], keys[i]) / self.temperature

            # Negative pairs from queue
            neg_sims = []
            for neg_key in self.queue:
                neg_sim = np.dot(queries[i], neg_key) / self.temperature
                neg_sims.append(np.exp(neg_sim))

            neg_sum = np.sum(neg_sims)
            loss += -pos_sim + np.log(np.exp(pos_sim) + neg_sum)

        return loss / batch_size

    def update_momentum_encoder(self, momentum_params: np.ndarray, query_params: np.ndarray) -> np.ndarray:
        """Update momentum encoder parameters"""
        return self.momentum * momentum_params + (1.0 - self.momentum) * query_params


class BYOL:
    """BYOL: Bootstrap Your Own Latent"""

    def __init__(self, momentum: float = 0.996, projection_dim: int = 256):
        self.momentum = momentum
        self.projection_dim = projection_dim

    def normalize(self, embeddings: np.ndarray) -> np.ndarray:
        """L2 normalize embeddings"""
        norms = np.linalg.norm(embeddings, axis=1, keepdims=True)
        return embeddings / (norms + 1e-8)

    def compute_loss(self, predictions: np.ndarray, targets: np.ndarray) -> float:
        """Compute BYOL loss (mean squared error with normalization)"""
        pred_norm = self.normalize(predictions)
        target_norm = self.normalize(targets)

        mse = np.mean((pred_norm - target_norm) ** 2)
        return mse

    def compute_symmetric_loss(self, pred1: np.ndarray, target2: np.ndarray,
                               pred2: np.ndarray, target1: np.ndarray) -> float:
        """Compute symmetric BYOL loss"""
        loss1 = self.compute_loss(pred1, target2)
        loss2 = self.compute_loss(pred2, target1)
        return (loss1 + loss2) / 2.0

    def update_momentum(self, current_step: int, total_steps: int, base_momentum: float = 0.996) -> float:
        """Update momentum with cosine schedule"""
        cosine_decay = 0.5 * (1.0 + np.cos(np.pi * current_step / total_steps))
        self.momentum = 1.0 - (1.0 - base_momentum) * cosine_decay
        return self.momentum


class SimSiam:
    """SimSiam: Simple Siamese Representation Learning"""

    def __init__(self, projection_dim: int = 2048):
        self.projection_dim = projection_dim

    def normalize(self, embeddings: np.ndarray) -> np.ndarray:
        """L2 normalize embeddings"""
        norms = np.linalg.norm(embeddings, axis=1, keepdims=True)
        return embeddings / (norms + 1e-8)

    def negative_cosine_similarity(self, p: np.ndarray, z: np.ndarray) -> float:
        """Compute negative cosine similarity"""
        p_norm = self.normalize(p)
        z_norm = self.normalize(z)
        return -np.mean(np.sum(p_norm * z_norm, axis=1))

    def compute_loss(self, p1: np.ndarray, z2: np.ndarray,
                    p2: np.ndarray, z1: np.ndarray) -> float:
        """Compute SimSiam loss (symmetric)"""
        loss1 = self.negative_cosine_similarity(p1, z2)
        loss2 = self.negative_cosine_similarity(p2, z1)
        return (loss1 + loss2) / 2.0


class BarlowTwins:
    """Barlow Twins: Self-Supervised Learning via Redundancy Reduction"""

    def __init__(self, lambda_param: float = 0.005, projection_dim: int = 8192):
        self.lambda_param = lambda_param
        self.projection_dim = projection_dim

    def batch_normalize(self, embeddings: np.ndarray) -> np.ndarray:
        """Batch normalization"""
        mean = np.mean(embeddings, axis=0, keepdims=True)
        std = np.std(embeddings, axis=0, keepdims=True)
        return (embeddings - mean) / (std + 1e-8)

    def compute_cross_correlation(self, z1: np.ndarray, z2: np.ndarray) -> np.ndarray:
        """Compute cross-correlation matrix"""
        z1_norm = self.batch_normalize(z1)
        z2_norm = self.batch_normalize(z2)

        batch_size = z1.shape[0]
        c = np.matmul(z1_norm.T, z2_norm) / batch_size
        return c

    def compute_loss(self, z1: np.ndarray, z2: np.ndarray) -> float:
        """Compute Barlow Twins loss"""
        c = self.compute_cross_correlation(z1, z2)
        dim = c.shape[0]

        # Diagonal terms (invariance)
        on_diag = np.sum((np.diag(c) - 1.0) ** 2)

        # Off-diagonal terms (redundancy reduction)
        off_diag = np.sum(c ** 2) - np.sum(np.diag(c) ** 2)
        off_diag *= self.lambda_param

        return on_diag + off_diag


class DataAugmentation:
    """Data augmentation for contrastive learning"""

    @staticmethod
    def random_crop(image: np.ndarray, crop_size: Tuple[int, int]) -> np.ndarray:
        """Random crop"""
        h, w = image.shape[:2]
        crop_h, crop_w = crop_size

        top = np.random.randint(0, h - crop_h + 1)
        left = np.random.randint(0, w - crop_w + 1)

        return image[top:top+crop_h, left:left+crop_w]

    @staticmethod
    def color_jitter(image: np.ndarray, brightness: float = 0.4,
                    contrast: float = 0.4, saturation: float = 0.4) -> np.ndarray:
        """Color jitter"""
        # Brightness
        bright_factor = np.random.uniform(1.0 - brightness, 1.0 + brightness)
        image = image * bright_factor

        # Contrast
        contrast_factor = np.random.uniform(1.0 - contrast, 1.0 + contrast)
        image = (image - 0.5) * contrast_factor + 0.5

        return np.clip(image, 0.0, 1.0)

    @staticmethod
    def gaussian_blur(image: np.ndarray, kernel_size: int = 5, sigma: float = 1.0) -> np.ndarray:
        """Gaussian blur"""
        from scipy.ndimage import gaussian_filter
        return gaussian_filter(image, sigma=sigma)

    @staticmethod
    def random_horizontal_flip(image: np.ndarray, prob: float = 0.5) -> np.ndarray:
        """Random horizontal flip"""
        if np.random.random() < prob:
            return np.fliplr(image)
        return image

    @staticmethod
    def mixup(data1: np.ndarray, data2: np.ndarray, alpha: float = 1.0) -> Tuple[np.ndarray, float]:
        """Mixup augmentation"""
        lam = np.random.beta(alpha, alpha)
        lam = max(lam, 1.0 - lam)
        mixed = lam * data1 + (1.0 - lam) * data2
        return mixed, lam

    @staticmethod
    def cutmix(image1: np.ndarray, image2: np.ndarray, alpha: float = 1.0) -> Tuple[np.ndarray, float]:
        """CutMix augmentation"""
        h, w = image1.shape[:2]
        lam = np.random.beta(alpha, alpha)

        cut_h = int(h * np.sqrt(1.0 - lam))
        cut_w = int(w * np.sqrt(1.0 - lam))

        cx = np.random.randint(0, h - cut_h + 1)
        cy = np.random.randint(0, w - cut_w + 1)

        mixed = image1.copy()
        mixed[cx:cx+cut_h, cy:cy+cut_w] = image2[cx:cx+cut_h, cy:cy+cut_w]

        lam = 1.0 - (cut_h * cut_w) / (h * w)
        return mixed, lam


class MultimodalContrastive:
    """CLIP-style Multimodal Contrastive Learning"""

    def __init__(self, temperature: float = 0.07):
        self.temperature = temperature

    def normalize(self, embeddings: np.ndarray) -> np.ndarray:
        """L2 normalize embeddings"""
        norms = np.linalg.norm(embeddings, axis=1, keepdims=True)
        return embeddings / (norms + 1e-8)

    def compute_clip_loss(self, image_features: np.ndarray, text_features: np.ndarray) -> float:
        """Compute CLIP loss (symmetric)"""
        batch_size = image_features.shape[0]

        # Normalize features
        image_features = self.normalize(image_features)
        text_features = self.normalize(text_features)

        # Compute similarity matrix
        logits = np.matmul(image_features, text_features.T) / self.temperature

        # Image-to-text loss
        labels = np.arange(batch_size)
        i2t_loss = -np.mean(logits[labels, labels] - np.log(np.sum(np.exp(logits), axis=1)))

        # Text-to-image loss
        t2i_loss = -np.mean(logits[labels, labels] - np.log(np.sum(np.exp(logits), axis=0)))

        return (i2t_loss + t2i_loss) / 2.0

    def compute_retrieval_metrics(self, query_features: np.ndarray,
                                  gallery_features: np.ndarray) -> dict:
        """Compute retrieval metrics"""
        query_features = self.normalize(query_features)
        gallery_features = self.normalize(gallery_features)

        # Compute similarity matrix
        similarities = np.matmul(query_features, gallery_features.T)

        # Get ranks
        ranks = []
        for i in range(len(query_features)):
            sorted_indices = np.argsort(-similarities[i])
            rank = np.where(sorted_indices == i)[0][0] + 1
            ranks.append(rank)

        ranks = np.array(ranks)

        return {
            'recall_at_1': np.mean(ranks <= 1),
            'recall_at_5': np.mean(ranks <= 5),
            'recall_at_10': np.mean(ranks <= 10),
            'mean_rank': np.mean(ranks)
        }


# Example usage
if __name__ == "__main__":
    print("HaLa Contrastive Learning Python Bindings")

    # Test SimCLR
    print("\n=== Testing SimCLR ===")
    simclr = SimCLR(projection_dim=128, temperature=0.5)
    emb_i = np.random.randn(4, 128)
    emb_j = np.random.randn(4, 128)
    loss = simclr.compute_loss(emb_i, emb_j)
    print(f"SimCLR Loss: {loss:.4f}")

    # Test BYOL
    print("\n=== Testing BYOL ===")
    byol = BYOL(momentum=0.996, projection_dim=256)
    pred1 = np.random.randn(4, 256)
    target2 = np.random.randn(4, 256)
    pred2 = np.random.randn(4, 256)
    target1 = np.random.randn(4, 256)
    loss = byol.compute_symmetric_loss(pred1, target2, pred2, target1)
    print(f"BYOL Loss: {loss:.4f}")

    # Test Barlow Twins
    print("\n=== Testing Barlow Twins ===")
    barlow = BarlowTwins(lambda_param=0.005, projection_dim=128)
    z1 = np.random.randn(8, 128)
    z2 = np.random.randn(8, 128)
    loss = barlow.compute_loss(z1, z2)
    print(f"Barlow Twins Loss: {loss:.4f}")

    # Test Multimodal
    print("\n=== Testing Multimodal ===")
    clip = MultimodalContrastive(temperature=0.07)
    img_feat = np.random.randn(4, 512)
    txt_feat = np.random.randn(4, 512)
    loss = clip.compute_clip_loss(img_feat, txt_feat)
    print(f"CLIP Loss: {loss:.4f}")

    metrics = clip.compute_retrieval_metrics(img_feat, txt_feat)
    print(f"Recall@1: {metrics['recall_at_1']:.4f}")
    print(f"Mean Rank: {metrics['mean_rank']:.2f}")
