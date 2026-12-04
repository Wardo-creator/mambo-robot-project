"""按 0/1/2 采集手势训练数据，按 q 退出。"""
import csv
import math
import os
from pathlib import Path
import time

import cv2
import mediapipe as mp
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent
MODEL_PATH = ROOT / "models" / "hand_landmarker.task"
CSV_PATH = ROOT / "gesture_data.csv"
LABELS = {
    0: "fist",
    1: "open hand",
    2: "thumb up",
    3: "point left",
    4: "point right",
}
SAMPLES_PER_GESTURE = 500
HEADER = ["label"] + [f"{axis}{i}" for i in range(21) for axis in "xyz"]
CONNECTIONS = (
    (0, 1), (1, 2), (2, 3), (3, 4),
    (0, 5), (5, 6), (6, 7), (7, 8),
    (5, 9), (9, 10), (10, 11), (11, 12),
    (9, 13), (13, 14), (14, 15), (15, 16),
    (0, 17), (13, 17), (17, 18), (18, 19), (19, 20),
)


def create_landmarker():
    # 让 Python 读取中文路径，MediaPipe 直接接收模型内容。
    options = mp.tasks.vision.HandLandmarkerOptions(
        base_options=mp.tasks.BaseOptions(model_asset_buffer=MODEL_PATH.read_bytes()),
        running_mode=mp.tasks.vision.RunningMode.VIDEO,
        num_hands=1,
        min_hand_detection_confidence=0.5,
        min_hand_presence_confidence=0.5,
        min_tracking_confidence=0.5,
    )
    return mp.tasks.vision.HandLandmarker.create_from_options(options)


def open_camera(index=0):
    # 某个摄像头接口不能用时，自动尝试下一个。
    for backend in (cv2.CAP_DSHOW, cv2.CAP_MSMF, cv2.CAP_ANY):
        cap = cv2.VideoCapture(index, backend)
        if cap.isOpened():
            ok, frame = cap.read()
            if ok:
                print(f"Camera {index}: {frame.shape[1]}x{frame.shape[0]}", flush=True)
                return cap
        cap.release()
    raise RuntimeError("Cannot open camera. Close other camera apps and check camera permissions.")


def extract_landmarks(result):
    # 一帧只保存第一只手；没有手时返回 None，不会写入空数据。
    if not result.hand_landmarks:
        return None
    hand = result.hand_landmarks[0]
    if len(hand) != 21:
        return None
    features = [value for point in hand for value in (point.x, point.y, point.z)]
    return features if all(math.isfinite(v) for v in features) else None


def prepare_csv(path):
    # 重新运行时追加数据，保留之前采集的内容；表头只写一次。
    if path.exists() and path.stat().st_size:
        with path.open("r", newline="", encoding="utf-8-sig") as stream:
            if next(csv.reader(stream), None) != HEADER:
                raise ValueError(f"CSV header does not match the expected 64 columns: {path}")
    else:
        with path.open("w", newline="", encoding="utf-8") as stream:
            csv.writer(stream).writerow(HEADER)


def save_data(writer, stream, label, features):
    if label not in LABELS or len(features) != 63 or not all(math.isfinite(v) for v in features):
        raise ValueError("Expected a valid label and 63 finite landmark coordinates.")
    writer.writerow([label, *features])
    # 每写一行就刷新缓冲；提前按 q 退出时，已经采集的行仍然保留。
    stream.flush()


def make_menu(width):
    # OpenCV 自带字体不能画 emoji，用环境里已有的 Pillow 和 Windows 字体画菜单。
    canvas = Image.new("RGB", (max(width, 640), 148), (25, 25, 25))
    font_dir = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
    font = ImageFont.truetype(str(font_dir / "seguiemj.ttf"), 21)
    draw = ImageDraw.Draw(canvas)
    for i, text in enumerate((
            "0: fist ✊", "1: open hand ✋", "2: thumb up 👍",
            "3: point left", "4: point right", "q: quit")):
        draw.text((12 + (i % 2) * 310, 10 + (i // 2) * 40), text, font=font, fill="white")
    return cv2.cvtColor(np.asarray(canvas), cv2.COLOR_RGB2BGR)


def draw_hand(frame, result):
    if not result.hand_landmarks:
        return
    height, width = frame.shape[:2]
    points = [(int(p.x * width), int(p.y * height)) for p in result.hand_landmarks[0]]
    for a, b in CONNECTIONS:
        cv2.line(frame, points[a], points[b], (0, 220, 0), 2, cv2.LINE_AA)
    for point in points:
        cv2.circle(frame, point, 4, (0, 80, 255), -1, cv2.LINE_AA)


def main():
    cap = None
    title = "Gesture Data Collection"
    active_label = None
    deadline = 0.0
    count = 0
    last_timestamp = -1
    status = "Choose 0 / 1 / 2 / 3 / 4 to start"
    menu = None
    try:
        prepare_csv(CSV_PATH)
        with create_landmarker() as landmarker, CSV_PATH.open("a", newline="", encoding="utf-8") as stream:
            writer = csv.writer(stream)
            cap = open_camera()
            cv2.namedWindow(title, cv2.WINDOW_NORMAL)
            cv2.setWindowProperty(title, cv2.WND_PROP_TOPMOST, 1)
            print(f"Saving to: {CSV_PATH}", flush=True)
            while True:
                ok, frame = cap.read()
                if not ok:
                    raise RuntimeError("Camera stopped returning frames.")
                frame = cv2.flip(frame, 1)
                # 用采集这一帧的时间判断倒计时，避免把倒计时结束前的画面写进去。
                now = time.monotonic()
                timestamp = max(last_timestamp + 1, int(now * 1000))
                last_timestamp = timestamp
                rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
                result = landmarker.detect_for_video(
                    mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb), timestamp)
                features = extract_landmarks(result)

                if active_label is not None:
                    name = LABELS[active_label]
                    if now < deadline:
                        status = f"Get ready: {name} - {math.ceil(deadline - now)}"
                    else:
                        if features is not None:
                            save_data(writer, stream, active_label, features)
                            count += 1
                        status = f"Collecting {name}: {count}/{SAMPLES_PER_GESTURE}"
                        if features is None:
                            status += " - No hand!"
                        if count == SAMPLES_PER_GESTURE:
                            status = f"Completed {name}: {count}/{SAMPLES_PER_GESTURE}. Choose 0/1/2/3/4"
                            print(status, flush=True)
                            active_label = None

                draw_hand(frame, result)
                # 菜单和状态放在画面下面，避免遮住手。
                if menu is None:
                    menu = make_menu(frame.shape[1])
                display = np.zeros((frame.shape[0] + 200, menu.shape[1], 3), dtype=np.uint8)
                display[:frame.shape[0], :frame.shape[1]] = frame
                display[frame.shape[0]:frame.shape[0] + 148] = menu
                cv2.putText(display, status, (12, frame.shape[0] + 179),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.52, (0, 255, 255), 1, cv2.LINE_AA)
                cv2.imshow(title, display)
                key = cv2.waitKey(1) & 0xFF
                if key in (ord("q"), ord("Q"), 27) or cv2.getWindowProperty(title, cv2.WND_PROP_VISIBLE) < 1:
                    break
                # 采集期间忽略数字键，避免误按后把同一批数据换成其他标签。
                if active_label is None and key in tuple(ord(str(label)) for label in LABELS):
                    active_label = key - ord("0")
                    count = 0
                    deadline = time.monotonic() + 3.0
                    print(f"Get ready: {LABELS[active_label]} (3 seconds)", flush=True)
    finally:
        if cap is not None:
            cap.release()
        cv2.destroyAllWindows()
        if active_label is not None:
            print(f"Stopped {LABELS[active_label]}: {count}/{SAMPLES_PER_GESTURE} saved.", flush=True)


if __name__ == "__main__":
    main()
