"""Select one person in a video and display only that track."""
import argparse
from pathlib import Path

import cv2
from ultralytics import YOLO

WINDOW = "Selected person - Q / Esc"


def tracked_people(result):
    if result.boxes.id is None or result.masks is None:
        return {}
    track_ids = result.boxes.id.int().tolist()
    return {
        track_id: (box, mask)
        for track_id, box, mask in zip(
            track_ids, result.boxes.xyxy.tolist(), result.masks.data, strict=True
        )
    }


def pick_person(frame, people):
    selected = None

    def on_click(event, x, y, flags, param):
        nonlocal selected
        if event == cv2.EVENT_LBUTTONDOWN:
            candidates = [
                (float(box[2] - box[0]) * (box[3] - box[1]), track_id)
                for track_id, (box, _) in people.items()
                if box[0] <= x <= box[2] and box[1] <= y <= box[3]
            ]
            if candidates:
                selected = min(candidates)[1]

    preview = frame.copy()
    for box, _ in people.values():
        x1, y1, x2, y2 = map(round, box)
        cv2.rectangle(preview, (x1, y1), (x2, y2), (255, 190, 30), 2)
    cv2.putText(preview, "Click the person to track", (16, 34),
                cv2.FONT_HERSHEY_SIMPLEX, 0.85, (0, 255, 255), 2)
    cv2.setMouseCallback(WINDOW, on_click)
    cv2.imshow(WINDOW, preview)
    while selected is None:
        if should_exit(30):
            break
    return selected


def should_exit(delay):
    return (cv2.waitKey(delay) & 0xFF in (ord("q"), 27)
            or cv2.getWindowProperty(WINDOW, cv2.WND_PROP_VISIBLE) < 1)


def draw_target(frame, track_id, target):
    message = "Waiting for a person" if track_id is None else f"Target lost (ID {track_id})"
    if target is not None:
        box, mask = target
        x1, y1, x2, y2 = box
        h, w = frame.shape[:2]
        cx, cy = (x1 + x2) / (2 * w), (y1 + y2) / (2 * h)
        pixels = mask.cpu().numpy().astype(bool)
        frame[pixels] = frame[pixels] * 0.6 + (0, 100, 40)
        cv2.circle(frame, (round(cx * w), round(cy * h)), 6, (0, 255, 255), -1)
        message = f"Target ID {track_id} | Position: ({cx:.3f}, {cy:.3f})"
    cv2.rectangle(frame, (0, 0), (frame.shape[1], 47), (0, 0, 0), -1)
    cv2.putText(frame, message, (16, 32),
                cv2.FONT_HERSHEY_SIMPLEX, 0.8, (0, 255, 255), 2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", type=Path, required=True)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--video", type=Path)
    source.add_argument("--camera", type=int)
    parser.add_argument("--device", default="cpu")
    parser.add_argument("--select-left", action="store_true",
                        help="Pick the leftmost track in the first frame with tracked people")
    parser.add_argument("--output", type=Path, help="Save annotated MP4 without opening a window")
    args = parser.parse_args()
    if not args.model.is_file() or (args.video and not args.video.is_file()):
        parser.error("Both --model and --video must be existing local files.")
    if args.output and (not args.video or not args.select_left or args.output.suffix.lower() != ".mp4"
                        or args.output.exists()):
        parser.error("--output requires --select-left and a new .mp4 path.")

    model = YOLO(str(args.model))
    camera = cv2.VideoCapture(str(args.video) if args.video else args.camera)
    if not args.video:
        camera.set(cv2.CAP_PROP_FRAME_WIDTH, 1280)
        camera.set(cv2.CAP_PROP_FRAME_HEIGHT, 720)
    writer = None
    track_id = None
    seen = missing = frame_count = 0
    was_visible = False
    try:
        fps = camera.get(cv2.CAP_PROP_FPS)
        if not camera.isOpened() or (args.video and fps <= 0):
            raise RuntimeError("Cannot open video or determine its frame rate.")
        if not args.output:
            cv2.namedWindow(WINDOW, cv2.WINDOW_AUTOSIZE)
        while True:
            ok, frame = camera.read()
            if not ok:
                break
            frame_count += 1
            result = model.track(frame, persist=True, tracker="bytetrack.yaml",
                                 classes=[0], imgsz=640, device=args.device,
                                 retina_masks=True, verbose=False)[0]
            people = tracked_people(result)
            if track_id is None and people:
                if args.select_left:
                    track_id = min(people, key=lambda i: people[i][0][0] + people[i][0][2])
                else:
                    track_id = pick_person(frame, people)
                    if track_id is None:
                        break
                print(f"Selected ID {track_id} at frame {frame_count}", flush=True)

            target = people.get(track_id)
            if track_id is not None:
                visible = target is not None
                seen += int(visible)
                missing += int(not visible)
                if visible != was_visible:
                    print(f"Frame {frame_count}: target {'visible' if visible else 'lost'}", flush=True)
                was_visible = visible
            draw_target(frame, track_id, target)
            if args.output:
                if writer is None:
                    writer = cv2.VideoWriter(str(args.output), cv2.VideoWriter_fourcc(*"mp4v"),
                                             fps, frame.shape[1::-1])
                    if not writer.isOpened():
                        raise RuntimeError(f"Cannot write {args.output}")
                writer.write(frame)
            else:
                cv2.imshow(WINDOW, frame)
                if should_exit(1):
                    break
    finally:
        camera.release()
        if writer is not None:
            writer.release()
        cv2.destroyAllWindows()
    print(f"Processed {frame_count} frames; target visible: {seen}, lost: {missing}.")


if __name__ == "__main__":
    main()
