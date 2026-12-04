"""读取手势 CSV，训练并保存包含归一化步骤的 KNN 模型。"""
import hashlib
import json
from pathlib import Path

import joblib
import numpy as np
import pandas as pd
import sklearn
from sklearn.metrics import accuracy_score, confusion_matrix, precision_recall_fscore_support
from sklearn.model_selection import train_test_split
from sklearn.neighbors import KNeighborsClassifier
from sklearn.pipeline import Pipeline
from sklearn.preprocessing import FunctionTransformer

# 把共用函数放在可导入模块里，避免保存后只能在训练脚本中加载的问题。
from gesture_features import FEATURE_COLUMNS, NORMALIZATION, normalize_landmarks

ROOT = Path(__file__).resolve().parent
CSV_PATH = ROOT / "gesture_data.csv"
MODEL_PATH = ROOT / "gesture_model.pkl"
REPORT_PATH = ROOT / "training_report.json"
LABELS = {
    0: "fist",
    1: "open hand",
    2: "thumb up",
    3: "point left",
    4: "point right",
}
RANDOM_STATE = 42


def train_model(csv_path=CSV_PATH, model_path=MODEL_PATH, report_path=REPORT_PATH):
    data = pd.read_csv(csv_path)
    if list(data.columns) != ["label", *FEATURE_COLUMNS]:
        raise ValueError("CSV must contain label,x0,y0,z0,...,x20,y20,z20 in that order.")
    if data.empty:
        raise ValueError("CSV contains no samples.")
    if not data["label"].isin(LABELS).all():
        raise ValueError("Labels must be 0, 1, 2, 3 or 4, with no missing values.")
    X = data[FEATURE_COLUMNS].to_numpy(dtype=np.float64)
    y = data["label"].to_numpy(dtype=np.int64)
    counts = {label: int(np.sum(y == label)) for label in LABELS}
    if any(count < 2 for count in counts.values()):
        raise ValueError("Each of the five gestures needs at least two samples.")
    # 预先检查无效坐标和零尺度；有问题就明确报错，不静默丢弃训练数据。
    normalize_landmarks(X)
    # 分层划分让训练集、测试集中的三类比例保持接近。
    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=0.2, random_state=RANDOM_STATE, stratify=y)
    if len(X_train) < 5:
        raise ValueError("KNN with k=5 requires at least five training samples.")
    # 保存整个流水线：以后 predict 接收原始坐标，内部会自动归一化一次。
    model = Pipeline([
        ("normalize", FunctionTransformer(normalize_landmarks, validate=False)),
        ("knn", KNeighborsClassifier(n_neighbors=5)),
    ])
    model.fit(X_train, y_train)
    predicted = model.predict(X_test)
    accuracy = float(accuracy_score(y_test, predicted))
    matrix = confusion_matrix(y_test, predicted, labels=list(LABELS))
    precision, recall, f1, support = precision_recall_fscore_support(
        y_test, predicted, labels=list(LABELS), zero_division=0)
    per_label_metrics = {
        str(label): {
            "name": LABELS[label],
            "precision": float(precision[index]),
            "recall": float(recall[index]),
            "f1_score": float(f1[index]),
            "support": int(support[index]),
        }
        for index, label in enumerate(LABELS)
    }
    report = {
        "accuracy": accuracy,
        "confusion_matrix": matrix.tolist(),
        "matrix_order": list(LABELS),
        "matrix_rows": "true label",
        "matrix_columns": "predicted label",
        "label_names": LABELS,
        "samples_per_label": counts,
        "per_label_metrics": per_label_metrics,
        "training_samples": len(X_train),
        "test_samples": len(X_test),
        "test_size": 0.2,
        "random_state": RANDOM_STATE,
        "stratify": True,
        "n_neighbors": 5,
        "normalization": NORMALIZATION,
        "input": "raw MediaPipe landmarks in x0,y0,z0,...,x20,y20,z20 order",
        "versions": {"numpy": np.__version__, "pandas": pd.__version__,
                     "scikit_learn": sklearn.__version__, "joblib": joblib.__version__},
        "csv_sha256": hashlib.sha256(Path(csv_path).read_bytes()).hexdigest(),
        "evaluation_note": "Random frame split; adjacent frames may be similar. Test on a separate recording for real-world accuracy.",
    }
    # 元数据和实际执行的归一化步骤都保存在模型中，JSON 另存一份方便查看。
    model.gesture_metadata_ = report
    joblib.dump(model, model_path)
    Path(report_path).write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"Samples per label: {counts}")
    print(f"Train: {len(X_train)} | Test: {len(X_test)} | random_state={RANDOM_STATE}")
    print(f"Test accuracy: {accuracy:.4%}")
    print("Confusion matrix (rows=true, columns=predicted; order=0,1,2,3,4):")
    print(matrix)
    print("Per-class metrics:")
    for label, metrics in per_label_metrics.items():
        print(
            f"  {label} ({metrics['name']}): "
            f"precision={metrics['precision']:.4f}, "
            f"recall={metrics['recall']:.4f}, "
            f"F1={metrics['f1_score']:.4f}, "
            f"support={metrics['support']}")
    print(f"Model saved: {model_path}")
    print(f"Report saved: {report_path}")
    print("Note: adjacent video frames can inflate accuracy; evaluate on a separate recording next.")
    return model, report


def main():
    train_model()


if __name__ == "__main__":
    main()
