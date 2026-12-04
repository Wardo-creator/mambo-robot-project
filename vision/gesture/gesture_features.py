"""训练和实时预测共用的关键点归一化方法。"""
import numpy as np

FEATURE_COLUMNS = [f"{axis}{i}" for i in range(21) for axis in "xyz"]
NORMALIZATION = {
    "version": 1,
    "wrist_index": 0,
    "scale_indices": [5, 17],
    "scale_metric": "euclidean_xyz",
    "minimum_scale": 1e-8,
    "feature_order": FEATURE_COLUMNS,
}


def normalize_landmarks(features):
    """输入一行或多行原始 63 维坐标，返回二维归一化数组。"""
    values = np.asarray(features, dtype=np.float64)
    if values.ndim == 1:
        values = values.reshape(1, -1)
    if values.ndim != 2 or values.shape[1] != 63:
        raise ValueError("Expected shape (n_samples, 63) or (63,).")
    if not np.isfinite(values).all():
        raise ValueError("Landmark coordinates contain NaN or infinity.")
    points = values.reshape(-1, 21, 3)
    # 以手腕为原点，消除手在画面中位置不同带来的影响。
    relative = points - points[:, 0:1, :]
    # 食指根部到小指根部的三维距离，作为每只手自己的缩放尺度。
    scale = np.linalg.norm(points[:, 5, :] - points[:, 17, :], axis=1)
    if np.any(scale <= NORMALIZATION["minimum_scale"]):
        raise ValueError("Palm scale is zero or too small; cannot normalize this sample.")
    return (relative / scale[:, None, None]).reshape(-1, 63)
