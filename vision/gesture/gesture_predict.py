"""实时识别 FIST / OPEN / V_SIGN，按 Q 或 Esc 退出。"""
import os

# A single KNN query per frame does not benefit from a large worker pool.
os.environ.setdefault("OMP_NUM_THREADS", "1")

import argparse
import re
from serial.tools import list_ports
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
BAUDRATE = 9600
TURN_BYTES = {"LEFT": b"\x07", "RIGHT": b"\x08"}
STOP_BYTE = b"\x03"
STABLE_FRAMES = 5
CONTROL_GESTURES = {"FIST", "OPEN", "V_SIGN"}


class SerialController:
    """按稳定手势的进入事件触发，V 字只预选方向。"""

    def __init__(self, port=None):
        self.started_at = time.monotonic()
        self.connection = None
        self.candidate = None
        self.streak = 0
        self.active_gesture = None
        self.last_command = None
        self.direction = "LEFT"
        self.armed_until = 0
        self.turning = False
        if port is None:
            return
        try:
            self.connection = serial.Serial(
                port, BAUDRATE, bytesize=serial.EIGHTBITS, parity=serial.PARITY_NONE,
                stopbits=serial.STOPBITS_ONE, timeout=0, write_timeout=0.2)
            print(f"Bluetooth serial opened: {port} @ {BAUDRATE}", flush=True)
        except (serial.SerialException, OSError, ValueError) as error:
            print(f"Serial open failed: {error}. Vision-only mode.", flush=True)

    def log(self, message):
        elapsed = time.monotonic() - self.started_at
        print(f"[{elapsed:7.3f}s] {message}", flush=True)

    def arm(self):
        if self.candidate == "OPEN" and self.streak >= STABLE_FRAMES:
            self.armed_until = time.monotonic() + 3
            self.log("ARMED for one turn within 3s")

    def stop(self, reason):
        self.armed_until = 0
        self.turning = False
        self.send(STOP_BYTE, f"{reason} STOP | 0x03")

    def update(self, names):
        gesture = names[0] if len(names) == 1 and names[0] in CONTROL_GESTURES else None
        if gesture != "FIST" and self.turning:
            self.stop(" / ".join(names) or "NO HAND")
            self.active_gesture = gesture if gesture == "OPEN" else None
            self.candidate = None
        if len(names) != 1 or gesture == "V_SIGN":
            self.armed_until = 0
        if gesture != self.candidate:
            self.candidate = gesture
            self.streak = 0
        self.streak = min(self.streak + 1, STABLE_FRAMES)
        if self.streak < STABLE_FRAMES:
            return
        if gesture is None:
            self.armed_until = 0
        if gesture == self.active_gesture:
            return
        self.active_gesture = gesture
        if gesture is None:
            return
        if gesture == "V_SIGN":
            self.direction = "RIGHT" if self.direction == "LEFT" else "LEFT"
            self.log(f"TRIGGER V_SIGN | next turn: {self.direction} | no TX")
            return
        if gesture == "OPEN":
            self.stop("OPEN")
            return
        if time.monotonic() >= self.armed_until:
            self.log("BLOCKED FIST | show OPEN and press SPACE first")
            return
        self.armed_until = 0
        self.turning = True
        command = TURN_BYTES[self.direction]
        self.send(command, f"FIST START {self.direction} | 0x{command[0]:02X}")

    def send(self, command, detail):
        if self.connection is None:
            self.log(f"TRIGGER {detail} | not sent (offline)")
            return
        try:
            if self.connection.write(command) != 1:
                raise serial.SerialException("Incomplete serial write")
            self.last_command = f"0x{command[0]:02X}"
            self.log(f"TX {detail}")
        except (serial.SerialException, OSError) as error:
            self.turning = False
            self.log(f"TX FAILED {detail} | {error}. Vision-only mode.")
            self.close()


    def close(self):
        if self.turning:
            self.stop("EXIT")
        if self.connection is not None:
            try:
                self.connection.close()
            except (serial.SerialException, OSError) as error:
                print(f"Serial close failed: {error}", flush=True)
            finally:
                self.connection = None


class GestureController(SerialController):
    """Require continuous observation of the same hand, with one start per open palm."""

    def __init__(self, port=None):
        super().__init__(port)
        self.previous = None
        self.last_frame = None
        self.since = 0
        self.held = 0
        self.lock_reason = "not armed"

    def observe(self, names, pose, now):
        gesture = names[0] if len(names) == 1 else None
        gap = self.last_frame is not None and now - self.last_frame > 0.25
        self.last_frame = now
        jump = False
        if pose and self.previous:
            x, y, width = pose
            px, py, old = self.previous
            jump = (math.hypot(x-px, y-py) > 0.8 * min(width, old)
                    or not 0.5 <= width / old <= 2)
        self.previous = pose
        if not pose or gap or jump:
            reason = "FRAME GAP" if gap else "HAND JUMP" if jump else (
                "MULTIPLE HANDS" if len(names) > 1 else "INVALID HAND" if names else "NO HAND")
            if self.turning or self.armed_until:
                self.lock_reason = reason
            if self.turning:
                self.stop(reason)
            elif self.armed_until:
                self.log("LOCKED " + reason)
            self.armed_until = self.held = 0
            self.candidate = self.active_gesture = None
            return

        if (self.turning and gesture != "FIST") or (gesture == "OPEN" and self.candidate != "OPEN"):
            self.lock_reason = f"STOP on {gesture}; hold OPEN 0.5s"
            self.stop(gesture)
        if gesture != self.candidate:
            self.candidate = gesture
            self.since = now
            self.active_gesture = None
        self.held = now - self.since
        if self.armed_until and now >= self.armed_until:
            self.armed_until = 0
            self.lock_reason = "timeout"
            self.log("LOCKED timeout")
        if self.active_gesture == gesture:
            return
        if gesture == "OPEN" and self.held >= 0.5:
            self.armed_until = now + 5
            self.log("ARMED for one turn within 5s")
        elif gesture == "V_SIGN" and self.held >= 0.4:
            if self.armed_until:
                self.direction = "RIGHT" if self.direction == "LEFT" else "LEFT"
                self.log(f"V_SIGN next turn: {self.direction}")
        elif gesture == "FIST" and self.held >= 0.35:
            if not self.armed_until:
                self.log(f"BLOCKED FIST | {self.lock_reason}")
            else:
                self.armed_until = 0
                self.turning = True
                command = TURN_BYTES[self.direction]
                self.send(command, f"FIST START {self.direction} | 0x{command[0]:02X}")
        elif gesture not in CONTROL_GESTURES and self.held >= 0.3:
            if self.armed_until:
                self.lock_reason = f"{gesture} held {self.held:.3f}s"
                self.log("LOCKED " + self.lock_reason)
                self.armed_until = 0
        else:
            return
        self.active_gesture = gesture


def palm_pose(hand):
    if len(hand) != 21:
        return None

    def dist(i, j):
        a, b = hand[i], hand[j]
        return math.dist((a.x, a.y, a.z), (b.x, b.y, b.z))

    width = dist(5, 17)
    if not 0.045 <= width <= 0.55 or not 0.65 <= dist(0, 9)/width <= 5:
        return None
    for base in (5, 9, 13, 17):
        length = sum(dist(i, i+1) for i in range(base, base+3))
        if not 0.28 <= length / width <= 4:
            return None
    return hand[0].x, hand[0].y, width


def load_classifier():
    saved_model = joblib.load(MODEL_PATH)
    # 已保存的模型包含归一化和 KNN 两步。这里取出 KNN，配合下面显式归一化，
    # 避免把归一化后的坐标再送进完整流水线，重复处理同一份数据。
    if not isinstance(saved_model, Pipeline) or list(saved_model.named_steps) != ["normalize", "knn"]:
        raise ValueError("Expected the normalize + knn pipeline produced by train_model.py.")
    if saved_model.named_steps["normalize"].func is not normalize_landmarks:
        raise ValueError("Model normalization does not match gesture_features.py.")
    return saved_model.named_steps["knn"]


def is_v_sign(landmarks):
    """判断食指和中指伸直分开，同时无名指和小指弯曲。"""
    def distance(a, b):
        p, q = landmarks[a], landmarks[b]
        return math.dist((p.x, p.y, p.z), (q.x, q.y, q.z))

    def straight(mcp, pip, dip, tip):
        length = distance(mcp, pip) + distance(pip, dip) + distance(dip, tip)
        return distance(mcp, tip) / length if length > 0 else 0.0

    palm_width = distance(5, 17)
    return (
        palm_width > 0
        and landmarks[8].y < landmarks[5].y - 0.4 * palm_width
        and landmarks[12].y < landmarks[9].y - 0.4 * palm_width
        and distance(8, 0) > 1.08 * distance(6, 0)
        and distance(12, 0) > 1.08 * distance(10, 0)
        and straight(5, 6, 7, 8) >= 0.92
        and straight(9, 10, 11, 12) >= 0.92
        and straight(13, 14, 15, 16) <= 0.80
        and straight(17, 18, 19, 20) <= 0.80
        and distance(8, 12) >= 0.45 * palm_width
    )


def predict_hand(classifier, landmarks):
    if not palm_pose(landmarks):
        return "INVALID HAND"
    features = [value for point in landmarks for value in (point.x, point.y, point.z)]
    try:
        normalized = normalize_landmarks(features)
    except ValueError:
        # 坐标无效或手掌尺度太小时，跳过这一只手，下一帧继续识别。
        return "INVALID HAND"
    if is_v_sign(landmarks):
        return "V_SIGN"
    label = int(classifier.predict(normalized)[0])
    points = normalized.reshape(21, 3)
    ratios = [math.hypot(*points[i]) / max(math.hypot(*points[i-2]), 1e-8)
              for i in (8, 12, 16, 20)]
    if label == 1 and min(ratios) < 1.10:
        return "UNKNOWN"
    if label == 0:
        if max(ratios) > 0.95:
            return "UNKNOWN"
        distances, _ = classifier.kneighbors(normalized, n_neighbors=5)
        if distances[0, -1] > 2.3 or classifier.predict_proba(normalized).max() < 0.9:
            return "UNKNOWN"
    return LABELS.get(label, "UNKNOWN")


def choose_port():
    while True:
        ports = {p.device.upper(): p.description for p in list_ports.comports()}
        for port, description in sorted(ports.items()):
            print(f"{port}  {description}")
        value = input("请输入 HC-05 出站串口号（如 6 或 COM6，回车刷新，Q 退出）：").strip().upper()
        if value == "Q":
            return None
        if not value:
            continue
        match = re.fullmatch(r"(?:COM)?([1-9][0-9]*)", value)
        if match and "COM" + match[1] in ports:
            return "COM" + match[1]
        print("串口无效或未列出，请检查蓝牙配对和出站端口后重试。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--camera", type=int, default=0)
    parser.add_argument("--width", type=int, default=1280, help="Requested camera width (default: 1280)")
    parser.add_argument("--height", type=int, default=720, help="Requested camera height (default: 720)")
    parser.add_argument("--frames", type=int, default=0, help="Exit after N frames; 0 means unlimited")
    parser.add_argument("--space-confirm", action="store_true", help="Use manual arming")
    connection = parser.add_mutually_exclusive_group()
    connection.add_argument('--port', help='Bluetooth outgoing COM port, e.g. COM8. Omit for vision-only mode.')
    connection.add_argument('--choose-port', action='store_true', help='Prompt for an outgoing Bluetooth port')
    args = parser.parse_args()
    if args.choose_port:
        args.port = choose_port()
        if args.port is None:
            return
    if args.width <= 0 or args.height <= 0:
        parser.error("--width and --height must be positive")
    classifier = load_classifier()
    cap = None
    last_timestamp = -1
    count = 0
    predictions = 0
    title = "Gesture Recognition - Q / Esc to quit"
    controller = None
    try:
        # 复用现有的 Tasks 初始化：内部用 model_asset_buffer 加载模型，兼容中文路径。
        with create_landmarker(confidence=0.75) as landmarker:
            cap = open_camera(args.camera, args.width, args.height)
            cv2.namedWindow(title, cv2.WINDOW_NORMAL)
            cap.set(cv2.CAP_PROP_FPS, 30)
            cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
            controller = (SerialController if args.space_confirm else GestureController)(args.port)
            fps_start = time.monotonic()
            fps_frames = fps = 0
            print("Gesture recognition ready: FIST / OPEN / V_SIGN", flush=True)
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
                    predictions += int(name in LABELS.values() or name == "V_SIGN")
                    # 多只手分别标注，标签放在各自手腕附近。
                    height, width = frame.shape[:2]
                    x = max(5, min(width - 175, int(hand[0].x * width)))
                    y = max(65, min(height - 10, int(hand[0].y * height) + 30))
                    cv2.putText(frame, name, (x, y), cv2.FONT_HERSHEY_SIMPLEX,
                                0.75, (0, 255, 255), 2, cv2.LINE_AA)
                # 没有手时立刻清除上一次结果，不保留旧标签。
                status = " / ".join(names) if names else "NO HAND"
                now = time.monotonic()
                fps_frames += 1
                if now - fps_start >= 0.5:
                    fps = fps_frames / (now - fps_start)
                    fps_start, fps_frames = now, 0
                if args.space_confirm:
                    controller.update(names)
                    stable = f"{controller.streak}/5"
                else:
                    pose = palm_pose(result.hand_landmarks[0]) if len(names) == 1 else None
                    controller.observe(names, pose, now)
                    stable = f"{controller.held:.2f}s"
                cv2.putText(frame, f"Gesture: {status}", (10, 30), cv2.FONT_HERSHEY_SIMPLEX,
                            0.8, (0, 255, 255), 2, cv2.LINE_AA)
                # Command 显示最近成功写入串口的指令，不把未发送的候选结果当成已发送。
                command_text = controller.last_command or "--"
                serial_status = "CONNECTED" if controller.connection is not None else "OFFLINE"
                cv2.putText(frame, f"Command: {command_text} | {serial_status} | Stable: {stable} | FPS: {fps:.1f}",
                            (10, 57), cv2.FONT_HERSHEY_SIMPLEX, 0.55,
                            (0, 255, 255), 1, cv2.LINE_AA)
                cv2.putText(frame, f"Next turn: {controller.direction}", (10, 84),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.65,
                            (0, 255, 255), 2, cv2.LINE_AA)
                hint = "LOCKED: OPEN + SPACE" if args.space_confirm else "LOCKED: hold OPEN 0.5s"
                if controller.turning:
                    hint = "Hold FIST to continue | release to STOP"
                elif time.monotonic() < controller.armed_until:
                    hint = f"ARMED {controller.armed_until-now:.1f}s: hold FIST"
                cv2.putText(frame, hint, (10, 113), cv2.FONT_HERSHEY_SIMPLEX,
                            0.65, (0, 255, 255), 2, cv2.LINE_AA)
                cv2.imshow(title, frame)
                count += 1
                key = cv2.waitKey(1) & 0xFF
                if args.space_confirm and key == 32:
                    controller.arm()
                if key in (ord("q"), ord("Q"), 27):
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
