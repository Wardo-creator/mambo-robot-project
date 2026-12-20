"""Webcam hand tracking using MediaPipe Tasks (Esc/Q to quit)."""
# 读取命令行参数，比如选择摄像头、设置运行帧数。
import argparse
from pathlib import Path
import time
import cv2
import mediapipe as mp
import math

# 从当前脚本所在文件夹找模型，不受终端所在目录影响。
MODEL_PATH = Path(__file__).resolve().parent / "models" / "hand_landmarker.task"
# 每一对数字代表要连起来的两个关键点：0 是手腕，其余点分布在五根手指上。
CONNECTIONS = (
    (0, 1), (1, 2), (2, 3), (3, 4),
    (0, 5), (5, 6), (6, 7), (7, 8),
    (5, 9), (9, 10), (10, 11), (11, 12),
    (9, 13), (13, 14), (14, 15), (15, 16),
    (13, 17), (0, 17), (17, 18), (18, 19), (19, 20),
)

# 根据两个点的 x、y、z 算距离；这里不是厘米，也不是真实物理距离。
def distance(a, b):
    return math.sqrt(
        (a.x-b.x)**2 +
        (a.y-b.y)**2 +
        (a.z-b.z)**2
    )
# 创建手部识别器，后面每帧画面都交给它处理。
def create_landmarker(confidence=0.5):
    # 先用 Python 读取模型内容，避开底层读取中文路径的问题。
    options = mp.tasks.vision.HandLandmarkerOptions(
        # 按视频逐帧处理，利用前后帧的信息追踪手。
        base_options=mp.tasks.BaseOptions(model_asset_buffer=MODEL_PATH.read_bytes()),
        # 最多同时识别两只手。
        running_mode=mp.tasks.vision.RunningMode.VIDEO,
        # 找手时的最低置信度；调高会更严格，也可能漏掉手。
        num_hands=2,
        # 判断这片区域里是否确实有手的最低置信度。
        min_hand_detection_confidence=confidence,
        # 追踪的最低要求；追踪不可靠时会重新找手。
        min_hand_presence_confidence=confidence,
        # 打开指定编号的摄像头，0 通常是默认摄像头。
        min_tracking_confidence=confidence,
    )
    return mp.tasks.vision.HandLandmarker.create_from_options(options)


# 依次尝试不同摄像头接口，前一种不行就换下一种。
def open_camera(index, width=None, height=None):
    # 实际读一帧，确认摄像头能传回画面。
    for backend in (cv2.CAP_DSHOW, cv2.CAP_MSMF, cv2.CAP_ANY):
        cap = cv2.VideoCapture(index, backend)
        if cap.isOpened():
            if width is not None and height is not None:
                cap.set(cv2.CAP_PROP_FRAME_WIDTH, width)
                cap.set(cv2.CAP_PROP_FRAME_HEIGHT, height)
            ok, frame = cap.read()
            if ok:
                requested = f" (requested {width}x{height})" if width is not None else ""
                print(f"Camera {index} opened: {frame.shape[1]}x{frame.shape[0]}{requested}", flush=True)
                return cap
        # 把识别到的点和连线画到画面上。
        cap.release()
    raise RuntimeError(f"Cannot read camera {index}. Close other camera apps, check Windows camera permissions, or try --camera 1.")


# 把模型给出的相对坐标乘以画面宽高，转换成像素位置。
def draw_landmarks(frame, result):
    height, width = frame.shape[:2]
    for landmarks in result.hand_landmarks:
        # 按上面的连接表画绿色线条。
        points = [(int(p.x * width), int(p.y * height)) for p in landmarks]
        # 画出每个关键点，并标上 0 到 20 的编号。
        for start, end in CONNECTIONS:
            cv2.line(frame, points[start], points[end], (0, 220, 0), 2, cv2.LINE_AA)
        # 主流程：读参数、加载模型、打开摄像头，然后不断识别并显示。
        for index, point in enumerate(points):
            cv2.circle(frame, point, 4, (0, 80, 255), -1, cv2.LINE_AA)
            cv2.putText(frame, str(index), (point[0] + 5, point[1] - 5),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.35, (255, 255, 255), 1, cv2.LINE_AA)


# 例如 --camera 1 表示使用编号为 1 的摄像头。
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    # 例如 --frames 150 表示处理 150 帧后退出；默认 0 表示一直运行。
    parser.add_argument("--camera", type=int, default=0)
    # 准备状态变量：摄像头、已处理帧数、最多看到几只手和上一帧时间。
    parser.add_argument("--frames", type=int, default=0, help="Exit after N frames (0: unlimited)")
    args = parser.parse_args()
    # 退出这个代码块时，会自动关闭识别器。
    cap = None
    count = 0
    max_hands = 0
    last_timestamp = -1
    title = "Hand Tracking - Esc / Q to quit"
    try:
        # 创建可以调整大小的显示窗口。
        with create_landmarker() as landmarker:
            print("MediaPipe Tasks initialized.", flush=True)
            cap = open_camera(args.camera)
            # 每循环一次，就读取并处理一张摄像头画面。
            cv2.namedWindow(title, cv2.WINDOW_NORMAL)
            # 左右翻转，让画面看起来像照镜子。
            while True:
                ok, frame = cap.read()
                if not ok:
                    raise RuntimeError("Camera stopped returning frames.")
                # OpenCV 使用 BGR 颜色顺序，MediaPipe 需要 RGB，所以先转换。
                frame = cv2.flip(frame, 1)
                # 给每帧一个递增的毫秒时间，避免时间重复导致接口报错。
                rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
                # 把当前画面送进模型，取得手部关键点等结果。
                timestamp = max(last_timestamp + 1, time.monotonic_ns() // 1_000_000)
                last_timestamp = timestamp
                # 只拿第一只手做食指判断；画面仍会画出所有识别到的手。
                result = landmarker.detect_for_video(
                    mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb), timestamp)
                # 用第一只手的手腕到食指尖距离，简单判断食指是否伸直。
                if result.hand_landmarks:
                    # 0 号点是手腕，8 号点是食指尖。
                    hand = result.hand_landmarks[0]
                    # 算出手腕到食指尖的距离，用于下面的简单判断。
                    wrist = hand[0]
                    index_tip = hand[8]
                    # 用 0.3 粗略区分伸直和弯曲；手离镜头远近也会影响距离，判断不一定准确。
                    d = distance(
                        wrist,
                        index_tip
                    )
                    # 把本帧所有手的关键点画到画面上。
                    if d > 0.3:
                        print("食指伸直")
                    else:
                        print("食指弯曲")
                # 记住本次运行最多同时看到了几只手。
                draw_landmarks(frame, result)
                hands = len(result.hand_landmarks)
                # 有手时，每隔 30 帧打印一次点数。
                max_hands = max(max_hands, hands)
                # 在画面左上角显示手的数量和退出提示。
                if hands and count % 30 == 0:
                    print(f"Detected {hands} hand(s), points per hand: {[len(h) for h in result.hand_landmarks]}", flush=True)
                # 把画好关键点的画面显示出来。
                cv2.putText(frame, f"Hands: {hands} | 21 points/hand | Esc/Q: quit", (10, 25),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 255), 2, cv2.LINE_AA)
                # 处理窗口事件；按 Esc 或小写 q 就退出。
                cv2.imshow(title, frame)
                count += 1
                # 点击窗口关闭按钮时，也退出循环。
                if cv2.waitKey(1) & 0xFF in (27, ord("q")):
                    break
                # 如果设置了帧数上限，到达上限就停止。
                if cv2.getWindowProperty(title, cv2.WND_PROP_VISIBLE) < 1:
                    break
                # 不管正常退出还是报错，最后都释放摄像头并关闭窗口。
                if args.frames > 0 and count >= args.frames:
                    break
    # 释放摄像头，避免继续占用设备。
    finally:
        if cap is not None:
            cap.release()
        cv2.destroyAllWindows()
        print(f"Processed {count} frames; maximum hands detected: {max_hands}.", flush=True)


# 直接运行本文件才启动；被其他文件导入时不会自动启动摄像头。
if __name__ == "__main__":
    main()
