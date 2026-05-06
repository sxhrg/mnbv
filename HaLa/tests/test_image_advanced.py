"""
HaLa 图像处理新模块测试（医学图像、视频、区域属性）
"""

import pytest
import numpy as np


class TestWindowLevel:
    """窗宽窗位测试"""

    def test_window_level(self):
        from hala.image.medical import window_level
        img = np.array([[-1000, 0, 40, 80, 400]])
        result = window_level(img, window=400, level=40)
        assert result.shape == img.shape
        assert np.all(result >= 0) and np.all(result <= 1)

    def test_hounsfield_to_density(self):
        from hala.image.medical import hounsfield_to_density
        hu = np.array([0, 1000, -1000])
        density = hounsfield_to_density(hu)
        assert np.isclose(density[0], 1.0)  # 水


class TestOtsuThreshold:
    """Otsu 阈值测试"""

    def test_otsu(self):
        from hala.image.medical import otsu_threshold
        np.random.seed(42)
        img = np.zeros((100, 100))
        img[:50, :] = 0.8
        img[50:, :] = 0.2
        img += np.random.randn(100, 100) * 0.05
        img = np.clip(img, 0, 1)
        thresh, binary = otsu_threshold(img)
        assert 0.3 < thresh < 0.7
        assert binary.shape == img.shape

    def test_adaptive_threshold(self):
        from hala.image.medical import adaptive_threshold
        img = np.random.rand(50, 50)
        binary = adaptive_threshold(img, block_size=11)
        assert binary.shape == img.shape
        assert set(np.unique(binary)).issubset({0.0, 1.0})


class TestRegionGrowing:
    """区域生长测试"""

    def test_region_growing(self):
        from hala.image.medical import region_growing
        img = np.zeros((50, 50))
        img[10:30, 10:30] = 1.0
        mask = region_growing(img, seed=(20, 20), threshold=0.5)
        assert mask.shape == img.shape
        assert mask[20, 20] == 1.0
        assert mask[0, 0] == 0.0


class TestActiveContour:
    """活动轮廓测试"""

    def test_active_contour(self):
        from hala.image.medical import active_contour
        img = np.zeros((64, 64))
        # 画一个圆
        for i in range(64):
            for j in range(64):
                if (i - 32)**2 + (j - 32)**2 < 15**2:
                    img[i, j] = 1.0

        # 初始轮廓（大圆）
        theta = np.linspace(0, 2 * np.pi, 50, endpoint=False)
        init = np.column_stack([32 + 25 * np.sin(theta), 32 + 25 * np.cos(theta)])
        contour = active_contour(img, init, n_iter=10)
        assert contour.shape == (50, 2)


class TestHistogramEqualization:
    """直方图均衡化测试"""

    def test_histeq(self):
        from hala.image.medical import histogram_equalization
        img = np.random.rand(50, 50) * 0.3 + 0.3  # 低对比度
        result = histogram_equalization(img)
        assert result.shape == img.shape
        # 均衡化后范围应更大
        assert result.max() - result.min() > img.max() - img.min() - 0.1

    def test_clahe(self):
        from hala.image.medical import clahe
        img = np.random.rand(64, 64)
        result = clahe(img, clip_limit=2.0, grid_size=(4, 4))
        assert result.shape == img.shape


class TestMedicalFilters:
    """医学图像滤波测试"""

    def test_gaussian_filter(self):
        from hala.image.medical import gaussian_filter_2d
        img = np.random.rand(32, 32)
        result = gaussian_filter_2d(img, sigma=1.0)
        assert result.shape == img.shape

    def test_median_filter(self):
        from hala.image.medical import median_filter_2d
        img = np.random.rand(32, 32)
        result = median_filter_2d(img, size=3)
        assert result.shape == img.shape


class TestMorphology:
    """形态学操作测试"""

    def test_distance_transform(self):
        from hala.image.medical import distance_transform
        img = np.zeros((20, 20))
        img[5:15, 5:15] = 1.0
        dist = distance_transform(img)
        assert dist.shape == img.shape
        assert dist[10, 10] == 0  # 前景点距离为 0
        assert dist[0, 0] > 0  # 背景点距离 > 0

    def test_fill_holes(self):
        from hala.image.medical import fill_holes
        img = np.zeros((20, 20))
        img[5:15, 5:15] = 1.0
        img[8:12, 8:12] = 0.0  # 孔洞
        filled = fill_holes(img)
        assert filled[10, 10] == 1.0  # 孔洞被填充


class TestVideoProcessor:
    """视频处理测试"""

    def test_video_reader(self):
        from hala.image.video import VideoReader
        frames = np.random.rand(10, 64, 64, 3)
        reader = VideoReader(frames=frames)
        assert reader.frame_count == 10
        frame = reader.read_frame(0)
        assert frame.shape == (64, 64, 3)

    def test_frame_interpolation(self):
        from hala.image.video import frame_interpolation
        f1 = np.zeros((32, 32))
        f2 = np.ones((32, 32))
        mid = frame_interpolation(f1, f2, alpha=0.5)
        assert np.allclose(mid, 0.5)

    def test_temporal_median(self):
        from hala.image.video import temporal_median
        frames = np.random.rand(10, 32, 32)
        result = temporal_median(frames)
        assert result.shape == (32, 32)

    def test_motion_energy(self):
        from hala.image.video import motion_energy
        frames = np.random.rand(10, 32, 32)
        energy = motion_energy(frames)
        assert energy.shape == (32, 32)


class TestRegionProps:
    """区域属性测试"""

    def test_label_image(self):
        from hala.image.regionprops import label_image
        img = np.zeros((20, 20))
        img[2:5, 2:5] = 1
        img[10:15, 10:15] = 1
        labels = label_image(img)
        assert labels.max() >= 2

    def test_contour_area(self):
        from hala.image.regionprops import contour_area
        # 正方形轮廓
        contour = np.array([[0, 0], [0, 10], [10, 10], [10, 0]])
        area = contour_area(contour)
        assert np.isclose(abs(area), 100.0)

    def test_contour_perimeter(self):
        from hala.image.regionprops import contour_perimeter
        contour = np.array([[0, 0], [0, 10], [10, 10], [10, 0]])
        perim = contour_perimeter(contour)
        assert np.isclose(perim, 40.0, atol=1.0)
