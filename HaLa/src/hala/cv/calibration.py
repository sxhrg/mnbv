"""
HaLa 计算机视觉 - 相机标定

提供相机标定和几何变换功能。
"""

from typing import Union, Optional, Tuple, List
import numpy as np


def calibrate_camera(object_points: List[np.ndarray],
                     image_points: List[np.ndarray],
                     image_size: Tuple[int, int]) -> Tuple[np.ndarray, np.ndarray, List, List, float]:
    """
    相机标定

    Args:
        object_points: 世界坐标点列表
        image_points: 图像坐标点列表
        image_size: 图像尺寸 (width, height)

    Returns:
        (相机矩阵, 畸变系数, 旋转向量列表, 平移向量列表, 重投影误差)

    Examples:
        >>> ret = calibrate_camera(obj_pts, img_pts, (640, 480))
        >>> camera_matrix, dist_coeffs, rvecs, tvecs, error = ret
    """
    # 简化实现：使用 DLT 算法
    n_images = len(object_points)

    # 初始化相机矩阵
    fx = fy = image_size[0]
    cx, cy = image_size[0] / 2, image_size[1] / 2
    camera_matrix = np.array([
        [fx, 0, cx],
        [0, fy, cy],
        [0, 0, 1]
    ], dtype=np.float64)

    dist_coeffs = np.zeros(5)
    rvecs = []
    tvecs = []

    total_error = 0

    for i in range(n_images):
        obj_pts = object_points[i]
        img_pts = image_points[i]

        # 估计位姿
        rvec, tvec = _estimate_pose(obj_pts, img_pts, camera_matrix)
        rvecs.append(rvec)
        tvecs.append(tvec)

        # 计算重投影误差
        projected = project_points(obj_pts, rvec, tvec, camera_matrix, dist_coeffs)
        error = np.sqrt(np.mean(np.sum((projected - img_pts) ** 2, axis=1)))
        total_error += error

    mean_error = total_error / n_images

    return camera_matrix, dist_coeffs, rvecs, tvecs, mean_error


def project_points(object_points: np.ndarray, rvec: np.ndarray,
                   tvec: np.ndarray, camera_matrix: np.ndarray,
                   dist_coeffs: np.ndarray) -> np.ndarray:
    """
    将 3D 点投影到图像平面

    Args:
        object_points: 3D 点 (N, 3)
        rvec: 旋转向量
        tvec: 平移向量
        camera_matrix: 相机内参矩阵
        dist_coeffs: 畸变系数

    Returns:
        图像点 (N, 2)
    """
    # 旋转矩阵
    R = _rodrigues(rvec)

    # 变换到相机坐标系
    points_cam = (R @ object_points.T).T + tvec.flatten()

    # 归一化坐标
    x = points_cam[:, 0] / points_cam[:, 2]
    y = points_cam[:, 1] / points_cam[:, 2]

    # 畸变校正（简化：忽略畸变）
    # 完整实现需要应用径向和切向畸变

    # 投影到图像平面
    fx, fy = camera_matrix[0, 0], camera_matrix[1, 1]
    cx, cy = camera_matrix[0, 2], camera_matrix[1, 2]

    u = fx * x + cx
    v = fy * y + cy

    return np.column_stack([u, v])


def undistort(image: np.ndarray, camera_matrix: np.ndarray,
              dist_coeffs: np.ndarray) -> np.ndarray:
    """
    去除图像畸变

    Args:
        image: 输入图像
        camera_matrix: 相机内参矩阵
        dist_coeffs: 畸变系数

    Returns:
        去畸变图像
    """
    h, w = image.shape[:2]
    fx, fy = camera_matrix[0, 0], camera_matrix[1, 1]
    cx, cy = camera_matrix[0, 2], camera_matrix[1, 2]

    k1, k2, p1, p2, k3 = dist_coeffs[:5] if len(dist_coeffs) >= 5 else list(dist_coeffs) + [0] * (5 - len(dist_coeffs))

    # 创建映射
    map_x = np.zeros((h, w), dtype=np.float32)
    map_y = np.zeros((h, w), dtype=np.float32)

    for v in range(h):
        for u in range(w):
            # 归一化坐标
            x = (u - cx) / fx
            y = (v - cy) / fy

            # 径向畸变
            r2 = x ** 2 + y ** 2
            radial = 1 + k1 * r2 + k2 * r2 ** 2 + k3 * r2 ** 3

            # 切向畸变
            x_dist = x * radial + 2 * p1 * x * y + p2 * (r2 + 2 * x ** 2)
            y_dist = y * radial + p1 * (r2 + 2 * y ** 2) + 2 * p2 * x * y

            # 映射回像素坐标
            map_x[v, u] = fx * x_dist + cx
            map_y[v, u] = fy * y_dist + cy

    # 重映射
    return _remap(image, map_x, map_y)


def find_homography(src_points: np.ndarray, dst_points: np.ndarray,
                    method: str = 'dlt') -> Tuple[np.ndarray, np.ndarray]:
    """
    计算单应性矩阵

    Args:
        src_points: 源点 (N, 2)
        dst_points: 目标点 (N, 2)
        method: 方法 ('dlt', 'ransac')

    Returns:
        (单应性矩阵, 内点掩码)

    Examples:
        >>> H, mask = find_homography(src_pts, dst_pts)
        >>> warped = warp_perspective(image, H, (width, height))
    """
    n = len(src_points)

    if method == 'ransac':
        return _ransac_homography(src_points, dst_points)

    # DLT 算法
    A = []
    for i in range(n):
        x, y = src_points[i]
        u, v = dst_points[i]
        A.append([-x, -y, -1, 0, 0, 0, u*x, u*y, u])
        A.append([0, 0, 0, -x, -y, -1, v*x, v*y, v])

    A = np.array(A)

    # SVD 求解
    _, _, Vt = np.linalg.svd(A)
    H = Vt[-1].reshape(3, 3)
    H /= H[2, 2]

    mask = np.ones(n, dtype=np.uint8)

    return H, mask


def warp_perspective(image: np.ndarray, H: np.ndarray,
                     output_size: Tuple[int, int]) -> np.ndarray:
    """
    透视变换

    Args:
        image: 输入图像
        H: 单应性矩阵
        output_size: 输出尺寸 (width, height)

    Returns:
        变换后的图像
    """
    w, h = output_size
    H_inv = np.linalg.inv(H)

    if image.ndim == 2:
        output = np.zeros((h, w), dtype=image.dtype)
    else:
        output = np.zeros((h, w, image.shape[2]), dtype=image.dtype)

    for v in range(h):
        for u in range(w):
            # 逆变换
            pt = H_inv @ np.array([u, v, 1])
            pt /= pt[2]
            x, y = pt[0], pt[1]

            # 双线性插值
            if 0 <= x < image.shape[1] - 1 and 0 <= y < image.shape[0] - 1:
                x0, y0 = int(x), int(y)
                dx, dy = x - x0, y - y0

                if image.ndim == 2:
                    output[v, u] = (
                        (1 - dx) * (1 - dy) * image[y0, x0] +
                        dx * (1 - dy) * image[y0, x0 + 1] +
                        (1 - dx) * dy * image[y0 + 1, x0] +
                        dx * dy * image[y0 + 1, x0 + 1]
                    )
                else:
                    output[v, u] = (
                        (1 - dx) * (1 - dy) * image[y0, x0] +
                        dx * (1 - dy) * image[y0, x0 + 1] +
                        (1 - dx) * dy * image[y0 + 1, x0] +
                        dx * dy * image[y0 + 1, x0 + 1]
                    )

    return output


def get_perspective_transform(src_points: np.ndarray,
                              dst_points: np.ndarray) -> np.ndarray:
    """
    从 4 个点对计算透视变换矩阵

    Args:
        src_points: 源点 (4, 2)
        dst_points: 目标点 (4, 2)

    Returns:
        3x3 变换矩阵
    """
    H, _ = find_homography(src_points, dst_points)
    return H


def get_affine_transform(src_points: np.ndarray,
                         dst_points: np.ndarray) -> np.ndarray:
    """
    从 3 个点对计算仿射变换矩阵

    Args:
        src_points: 源点 (3, 2)
        dst_points: 目标点 (3, 2)

    Returns:
        2x3 变换矩阵
    """
    # 构建方程组
    A = np.zeros((6, 6))
    b = np.zeros(6)

    for i in range(3):
        x, y = src_points[i]
        u, v = dst_points[i]

        A[2*i] = [x, y, 1, 0, 0, 0]
        A[2*i + 1] = [0, 0, 0, x, y, 1]
        b[2*i] = u
        b[2*i + 1] = v

    # 求解
    params = np.linalg.solve(A, b)

    return params.reshape(2, 3)


def warp_affine(image: np.ndarray, M: np.ndarray,
                output_size: Tuple[int, int]) -> np.ndarray:
    """
    仿射变换

    Args:
        image: 输入图像
        M: 2x3 仿射变换矩阵
        output_size: 输出尺寸 (width, height)

    Returns:
        变换后的图像
    """
    w, h = output_size

    # 转换为 3x3 矩阵
    H = np.vstack([M, [0, 0, 1]])

    return warp_perspective(image, H, output_size)


def estimate_rigid_transform(src_points: np.ndarray,
                             dst_points: np.ndarray) -> np.ndarray:
    """
    估计刚体变换（旋转 + 平移）

    Args:
        src_points: 源点 (N, 2)
        dst_points: 目标点 (N, 2)

    Returns:
        2x3 变换矩阵
    """
    # 计算质心
    src_center = np.mean(src_points, axis=0)
    dst_center = np.mean(dst_points, axis=0)

    # 中心化
    src_centered = src_points - src_center
    dst_centered = dst_points - dst_center

    # SVD 求解旋转
    H = src_centered.T @ dst_centered
    U, _, Vt = np.linalg.svd(H)
    R = Vt.T @ U.T

    # 确保是旋转矩阵
    if np.linalg.det(R) < 0:
        Vt[-1] *= -1
        R = Vt.T @ U.T

    # 计算平移
    t = dst_center - R @ src_center

    # 构建变换矩阵
    M = np.zeros((2, 3))
    M[:2, :2] = R
    M[:, 2] = t

    return M


def decompose_homography(H: np.ndarray, camera_matrix: np.ndarray) -> List[Tuple]:
    """
    分解单应性矩阵

    Args:
        H: 单应性矩阵
        camera_matrix: 相机内参矩阵

    Returns:
        可能的 (旋转矩阵, 平移向量, 法向量) 列表
    """
    K_inv = np.linalg.inv(camera_matrix)
    H_normalized = K_inv @ H @ camera_matrix

    # SVD 分解
    U, S, Vt = np.linalg.svd(H_normalized)

    # 简化：返回一个解
    R = U @ Vt
    if np.linalg.det(R) < 0:
        R = -R

    t = H_normalized[:, 2] / S[0]
    n = Vt[2]

    return [(R, t, n)]


# ============ 辅助函数 ============

def _rodrigues(rvec: np.ndarray) -> np.ndarray:
    """罗德里格斯公式：旋转向量转旋转矩阵"""
    rvec = rvec.flatten()
    theta = np.linalg.norm(rvec)

    if theta < 1e-10:
        return np.eye(3)

    k = rvec / theta
    K = np.array([
        [0, -k[2], k[1]],
        [k[2], 0, -k[0]],
        [-k[1], k[0], 0]
    ])

    R = np.eye(3) + np.sin(theta) * K + (1 - np.cos(theta)) * K @ K

    return R


def _estimate_pose(object_points: np.ndarray, image_points: np.ndarray,
                   camera_matrix: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """估计相机位姿（简化版 PnP）"""
    # 简化实现：假设物体在 z=0 平面
    fx, fy = camera_matrix[0, 0], camera_matrix[1, 1]
    cx, cy = camera_matrix[0, 2], camera_matrix[1, 2]

    # 使用单应性估计
    src = object_points[:, :2]
    dst = image_points

    H, _ = find_homography(src, dst)

    # 分解单应性
    h1 = H[:, 0]
    h2 = H[:, 1]
    h3 = H[:, 2]

    K_inv = np.linalg.inv(camera_matrix)

    r1 = K_inv @ h1
    r2 = K_inv @ h2
    t = K_inv @ h3

    # 归一化
    scale = (np.linalg.norm(r1) + np.linalg.norm(r2)) / 2
    r1 /= scale
    r2 /= scale
    t /= scale

    r3 = np.cross(r1, r2)

    R = np.column_stack([r1, r2, r3])

    # 确保是旋转矩阵
    U, _, Vt = np.linalg.svd(R)
    R = U @ Vt

    # 转换为旋转向量
    rvec = _rotation_matrix_to_vector(R)

    return rvec, t


def _rotation_matrix_to_vector(R: np.ndarray) -> np.ndarray:
    """旋转矩阵转旋转向量"""
    theta = np.arccos(np.clip((np.trace(R) - 1) / 2, -1, 1))

    if theta < 1e-10:
        return np.zeros(3)

    k = np.array([
        R[2, 1] - R[1, 2],
        R[0, 2] - R[2, 0],
        R[1, 0] - R[0, 1]
    ]) / (2 * np.sin(theta))

    return theta * k


def _ransac_homography(src_points: np.ndarray, dst_points: np.ndarray,
                       n_iterations: int = 1000,
                       threshold: float = 3.0) -> Tuple[np.ndarray, np.ndarray]:
    """RANSAC 单应性估计"""
    n = len(src_points)
    best_H = None
    best_inliers = 0
    best_mask = np.zeros(n, dtype=np.uint8)

    for _ in range(n_iterations):
        # 随机选择 4 个点
        indices = np.random.choice(n, 4, replace=False)
        src_sample = src_points[indices]
        dst_sample = dst_points[indices]

        # 计算单应性
        try:
            H, _ = find_homography(src_sample, dst_sample, method='dlt')
        except:
            continue

        # 计算内点
        src_h = np.column_stack([src_points, np.ones(n)])
        dst_proj = (H @ src_h.T).T
        dst_proj = dst_proj[:, :2] / dst_proj[:, 2:3]

        errors = np.sqrt(np.sum((dst_proj - dst_points) ** 2, axis=1))
        mask = errors < threshold
        n_inliers = np.sum(mask)

        if n_inliers > best_inliers:
            best_inliers = n_inliers
            best_H = H
            best_mask = mask.astype(np.uint8)

    # 使用所有内点重新估计
    if best_inliers >= 4:
        inlier_src = src_points[best_mask == 1]
        inlier_dst = dst_points[best_mask == 1]
        best_H, _ = find_homography(inlier_src, inlier_dst, method='dlt')

    return best_H, best_mask


def _remap(image: np.ndarray, map_x: np.ndarray, map_y: np.ndarray) -> np.ndarray:
    """图像重映射"""
    h, w = map_x.shape

    if image.ndim == 2:
        output = np.zeros((h, w), dtype=image.dtype)
    else:
        output = np.zeros((h, w, image.shape[2]), dtype=image.dtype)

    for v in range(h):
        for u in range(w):
            x, y = map_x[v, u], map_y[v, u]

            if 0 <= x < image.shape[1] - 1 and 0 <= y < image.shape[0] - 1:
                x0, y0 = int(x), int(y)
                dx, dy = x - x0, y - y0

                output[v, u] = (
                    (1 - dx) * (1 - dy) * image[y0, x0] +
                    dx * (1 - dy) * image[y0, x0 + 1] +
                    (1 - dx) * dy * image[y0 + 1, x0] +
                    dx * dy * image[y0 + 1, x0 + 1]
                )

    return output
