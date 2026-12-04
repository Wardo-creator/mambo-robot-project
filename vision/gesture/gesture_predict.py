"""实时识别 FIST / OPEN / THUMB_UP，按 Q 或 Esc 退出。"""
import argparse
import math
from pathlib import Path
import time

import cv2
import joblib
import mediapipe as mp
import serial
from sklearn.pipeline import Pipeline

from gesture_features import normalize_landmarks
from hand_tracking import create_landmarker, open_camera, draw_landmarks

MODEL_PATH = Path(__file__).resolve().parent / "gesture_model.pkl"
LABELS = {
    0: "FIST",
    1: "OPEN",
    2: "THUMB_UP",
    3: "POINT_LEFT",
    4: "POINT_RIGHT",
}
SERIAL_PORT = "COM8"
BAUDRATE = 9600
GESTURE_COMMANDS = {
    "OPEN": "F",
    "FIST": "S",
    "THUMB_UP": "B",
    "POINT_LEFT": "L",
    "POINT_RIGHT": "R",
}
SPEED_COMMANDS = {"LOW": "2", "MEDIUM": "4", "HIGH": "6"}
STABLE_FRAMES = 5
LOW_MAX_HAND_SIZE = 0.14
MEDIUM_MAX_HAND_SIZE = 0.22


class SerialController:
    """只在手势连续稳定五帧且指令改变时发送一个字符。"""

    def __init__(self):
        self.connection = None
        self.candidate = None
        self.streak = 0
        self.last_command = None
        self.last_speed_level = None
        try:
            self.connection = serial.Serial(
                SERIAL_PORT, BAUDRATE, timeout=0, write_timeout=0.2)
            print(f"Wireless serial opened: {SERIAL_PORT} @ {BAUDRATE}", flush=True)
        except (serial.SerialException, OSError, ValueError) as error:
            print(f"Serial open failed: {error}. Vision-only mode.", flush=True)

    def update(self, names):
        # 一帧只计数一次；没有手、无效手势或多只手时中断连续计数。
        # 多手仍按原逻辑显示骨架和识别结果，但不选择其中一只来控制车。
        gesture = names[0] if len(names) == 1 else None
        if gesture not in GESTURE_COMMANDS:
            self.candidate = None
            self.streak = 0
            return
        if gesture == self.candidate:
            self.streak = min(self.streak + 1, STABLE_FRAMES)
        else:
            self.candidate = gesture
            self.streak = 1
        command = GESTURE_COMMANDS[gesture]
        if self.streak < STABLE_FRAMES or command == self.last_command or self.connection is None:
            return
        try:
            # 无线串口接收单字符，所以只发一个 ASCII 字节，不加换行符。
            if self.connection.write(command.encode("ascii")) != 1:
                raise serial.SerialException("Incomplete serial write")
            self.last_command = command
            print(f"Gesture: {gesture} | TX: {command}", flush=True)
        except (serial.SerialException, OSError) as error:
            print(f"Serial send failed: {error}. Vision-only mode.", flush=True)
            self.close()

    def update_speed(self, names, speed_level):
        gesture = names[0] if len(names) == 1 else None
        if (gesture != "OPEN" or self.candidate != "OPEN" or
                self.streak < STABLE_FRAMES or
                speed_level == self.last_speed_level or
                self.connection is None):
            return
        command = SPEED_COMMANDS[speed_level]
        try:
            if self.connection.write(command.encode("ascii")) != 1:
                raise serial.SerialException("Incomplete serial write")
            self.last_speed_level = speed_level
            print(f"Gesture: OPEN | Speed Level: {speed_level} | TX: {command}", flush=True)
        except (serial.SerialException, OSError) as error:
            print(f"Serial send failed: {error}. Vision-only mode.", flush=True)
            self.close()

    def close(self):
        if self.connection is not None:
            try:
                self.connection.close()
            except (serial.SerialException, OSError) as error:
                print(f"Serial close failed: {error}", flush=True)
            finally:
                self.connection = None


def load_classifier():
    saved_model = joblib.load(MODEL_PATH)
    # 已保存的模型包含归一化和 KNN 两步。这里取出 KNN，配合下面显式归一化，
    # 避免把归一化后的坐标再送进完整流水线，重复处理同一份数据。
    if not isinstance(saved_model, Pipeline) or list(saved_model.named_steps) != ["normalize", "knn"]:
        raise ValueError("Expected the normalize + knn pipeline produced by train_model.py.")
    if saved_model.named_steps["normalize"].func is not normalize_landmarks:
        raise ValueError("Model normalization does not match gesture_features.py.")
    return saved_model.named_steps["knn"]


def predict_hand(classifier, landmarks):
    if len(landmarks) != 21:
        return "INVALID HAND"
    features = [value for point in landmarks for value in (point.x, point.y, point.z)]
    try:
        normalized = normalize_landmarks(features)
    except ValueError:
        # 坐标无效或手掌尺度太小时，跳过这一只手，下一帧继续识别。
        return "INVALID HAND"
    label = int(classifier.predict(normalized)[0])
    return LABELS.get(label, "UNKNOWN")


def measure_hand_size(landmarks):
    """Return the 2D distance between index MCP (5) and pinky MCP (17)."""
    return math.hypot(
        landmarks[5].x - landmarks[17].x,
        landmarks[5].y - landmarks[17].y)


def speed_level_for(hand_size):
    if hand_size < LOW_MAX_HAND_SIZE:
        return "LOW"
    if hand_size < MEDIUM_MAX_HAND_SIZE:
        return "MEDIUM"
    return "HIGH"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--camera", type=int, default=0)
    parser.add_argument("--frames", type=int, default=0, help="Exit after N frames; 0 means unlimited")
    args = parser.parse_args()
    classifier = load_classifier()
    cap = None
    last_timestamp = -1
    count = 0
    predictions = 0
    speed_level = "MEDIUM"
    title = "Gesture Recognition - Q / Esc to quit"
    controller = None
    try:
        # 复用现有的 Tasks 初始化：内部用 model_asset_buffer 加载模型，兼容中文路径。
        with create_landmarker() as landmarker:
            cap = open_camera(args.camera)
            cv2.namedWindow(title, cv2.WINDOW_NORMAL)
            controller = SerialController()
            print("Gesture recognition ready: FIST / OPEN / THUMB_UP", flush=True)
            while True:
                ok, frame = cap.read()
                if not ok:
                    raise RuntimeError("Camera stopped returning frames.")
                # 与采集训练数据时一样，先将画面左右翻转。
                frame = cv2.flip(frame, 1)
                rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
                timestamp = max(last_timestamp + 1, time.monotonic_ns() // 1_000_000)
                last_timestamp = timestamp
                result = landmarker.detect_for_video(
                    mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb), timestamp)
                draw_landmarks(frame, result)
                names = []
                for hand in result.hand_landmarks:
                    name = predict_hand(classifier, hand)
                    names.append(name)
                    predictions += int(name in LABELS.values())
                    # 多只手分别标注，标签放在各自手腕附近。
                    height, width = frame.shape[:2]
                    x = max(5, min(width - 175, int(hand[0].x * width)))
                    y = max(65, min(height - 10, int(hand[0].y * height) + 30))
                    cv2.putText(frame, name, (x, y), cv2.FONT_HERSHEY_SIMPLEX,
                                0.75, (0, 255, 255), 2, cv2.LINE_AA)
                # 没有手时立刻清除上一次结果，不保留旧标签。
                status = " / ".join(names) if names else "NO HAND"
                controller.update(names)
                hand_size = None
                if len(names) == 1 and names[0] == "OPEN":
                    hand_size = measure_hand_size(result.hand_landmarks[0])
                    speed_level = speed_level_for(hand_size)
                    print(
                        f"Gesture: OPEN | Hand Size: {hand_size:.4f} | "
                        f"Speed Level: {speed_level}",
                        flush=True)
                    controller.update_speed(names, speed_level)
                cv2.putText(frame, f"Gesture: {status}", (10, 30), cv2.FONT_HERSHEY_SIMPLEX,
                            0.8, (0, 255, 255), 2, cv2.LINE_AA)
                # Command 显示最近成功写入串口的指令，不把未发送的候选结果当成已发送。
                command_text = controller.last_command or "--"
                serial_status = "CONNECTED" if controller.connection is not None else "OFFLINE"
                cv2.putText(frame, f"Command: {command_text} | {serial_status} | Stable: {controller.streak}/5",
                            (10, 57), cv2.FONT_HERSHEY_SIMPLEX, 0.55,
                            (0, 255, 255), 1, cv2.LINE_AA)
                hand_size_text = "--" if hand_size is None else f"{hand_size:.4f}"
                cv2.putText(frame, f"Hand Size: {hand_size_text}", (10, 84),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.65,
                            (0, 255, 255), 2, cv2.LINE_AA)
                cv2.putText(frame, f"Speed Level: {speed_level}", (10, 111),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.65,
                            (0, 255, 255), 2, cv2.LINE_AA)
                cv2.imshow(title, frame)
                count += 1
                if cv2.waitKey(1) & 0xFF in (ord("q"), ord("Q"), 27):
                    break
                if cv2.getWindowProperty(title, cv2.WND_PROP_VISIBLE) < 1:
                    break
                if args.frames > 0 and count >= args.frames:
                    break
    finally:
        if controller is not None:
            controller.close()
        if cap is not None:
            cap.release()
        cv2.destroyAllWindows()
        print(f"Processed {count} frames; classified {predictions} hand observations.", flush=True)


if __name__ == "__main__":
    main()
