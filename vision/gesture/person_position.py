"""Show the normalized position of exactly one detected person."""
import argparse
from pathlib import Path

import cv2
from ultralytics import YOLO


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", type=Path, required=True, help="Local detection weights")
    parser.add_argument("--camera", type=int, default=0)
    parser.add_argument('--no-mirror', action='store_true', help='Use the original camera orientation')
    args = parser.parse_args()
    if not args.model.is_file():
        parser.error(f"Model file does not exist: {args.model}")

    model = YOLO(str(args.model))
    camera = cv2.VideoCapture(args.camera, cv2.CAP_DSHOW)
    try:
        camera.set(cv2.CAP_PROP_FRAME_WIDTH, 1280)
        camera.set(cv2.CAP_PROP_FRAME_HEIGHT, 720)
        while True:
            ok, frame = camera.read()
            if not ok:
                raise RuntimeError("Cannot read camera. Close other camera apps and retry.")
            if not args.no_mirror:
                frame = cv2.flip(frame, 1)
            height, width = frame.shape[:2]
            result = model.predict(frame, classes=[0], imgsz=640, device="cpu", verbose=False)[0]
            boxes = result.boxes
            status = f"No valid position ({len(boxes)} people)"
            if len(boxes) == 1:
                x1, y1, x2, y2 = boxes.xyxy[0].tolist()
                cx = (x1 + x2) / (2 * width)
                cy = (y1 + y2) / (2 * height)
                status = f"Position: ({cx:.3f}, {cy:.3f})"
                cv2.circle(frame, (round(cx * width), round(cy * height)), 5, (0, 255, 255), -1)
            preview = result.plot(img=frame)
            cv2.putText(preview, status, (15, 32), cv2.FONT_HERSHEY_SIMPLEX,
                        0.8, (0, 255, 255), 2, cv2.LINE_AA)
            cv2.imshow("Person position - Q / Esc", preview)
            if cv2.waitKey(1) & 0xFF in (ord("q"), 27):
                break
            if cv2.getWindowProperty("Person position - Q / Esc", cv2.WND_PROP_VISIBLE) < 1:
                break
    finally:
        camera.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
