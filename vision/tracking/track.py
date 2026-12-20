from pathlib import Path
import argparse, csv, json, sys, time
from datetime import datetime
from collections import Counter, deque
import cv2
import numpy as np
from ultralytics import YOLO

ROOT = Path(__file__).resolve().parent
DATA = ROOT.parents[2] / "person-seg-data"
V2 = DATA / "v2"
sys.path.insert(0, str(ROOT.parent / "gesture"))
from target_tracking import tracked_people, draw_target, pick_person, WINDOW


def features(im, people):
    lab = cv2.cvtColor(im, cv2.COLOR_BGR2LAB)
    out = {}
    for tid, (_, mask) in people.items():
        m = mask.cpu().numpy().astype("uint8")
        pixels = lab[::4, ::4][m[::4, ::4] > 0].astype(float) / 255
        if len(pixels) < 45:
            continue
        desc = np.r_[pixels.mean(0), np.percentile(pixels, [25,75], axis=0).flatten()]
        hist = cv2.calcHist([lab], [0,1,2], m, [8,8,8], [0,256]*3).ravel()
        out[tid] = desc, np.sqrt(hist / hist.sum())
    return out


class Matcher:
    def __init__(self):
        with np.load(V2 / "association.npz") as p:
            self.w, self.bias = p["w"], float(p["bias"])
        self.tid = self.pending = None
        self.count = self.missed = self.good = 0
        self.samples = deque(maxlen=5)
        self.others = Counter()

    def similarity(self, a, b):
        z = self.bias - np.abs(a[0]-b[0]) @ self.w
        return float(.6 / (1+np.exp(-z)) + .4 * (a[1] @ b[1]))

    def step(self, obs, chosen=None):
        if chosen is not None:
            self.tid = chosen
            self.anchor = obs[chosen]
            self.others.clear()
            self.samples.clear()
            self.pending = None
            self.count = self.missed = self.good = 0
            return "select", 1.
        if self.tid is None:
            return "waiting", 0.
        def score(x):
            fixed = self.similarity(self.anchor, x)
            return .55*fixed + .45*max([fixed]+[self.similarity(s,x) for s in self.samples])
        scores = {i:score(x) for i,x in obs.items()}
        self.scores = scores
        current = scores.get(self.tid, 0)
        if not self.missed and current >= .53:
            self.others.update(i for i,v in scores.items() if i != self.tid and v < .53)
            self.good += 1
            if current > .84 and self.good % 12 == 0 and len(obs)==1:
                self.samples.append(obs[self.tid])
            return "track", current
        self.missed += 1
        self.good = 0
        ranked = sorted(((v,i) for i,v in scores.items() ), reverse=True)
        best, candidate = ranked[0] if ranked else (0,None)
        rival = max((v for i,v in scores.items() if i != candidate), default=0)
        # ByteTrack may assign a former distractor ID to the returning target.
        reused = self.others[candidate] >= 6
        threshold = .90 if reused else (.66 if candidate == self.tid else .79)
        required = 10 if reused else (3 if candidate == self.tid else 6)
        if best < threshold or best-rival < (.20 if reused else .10):
            candidate = None
        self.count = (self.count+1 if candidate == self.pending else 1) if candidate else 0
        self.pending = candidate
        if candidate and self.count >= required:
            event = "resume" if candidate == self.tid else "rebind"
            self.others.pop(candidate, None)
            self.tid = candidate
            self.pending = None
            self.count = self.missed = 0
            return event, best
        return ("lost" if self.missed==1 else "search"), best


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--video", type=Path)
    p.add_argument("--camera", type=int, default=0)
    p.add_argument("--record", action="store_true")
    args = p.parse_args()
    live = not args.video
    model = YOLO(V2 / "seg/weights/best.pt")
    matcher = Matcher()
    folder = DATA / "v3" / "logs" / datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    folder.mkdir(parents=True)
    print(folder, flush=True)
    cap = cv2.VideoCapture(args.camera if live else str(args.video))
    counts = Counter()
    writer = None
    frames = 0
    try:
        if not cap.isOpened():
            raise RuntimeError("Camera/video unavailable")
        if live:
            cap.set(3,1280)
            cap.set(4,720)
            cv2.namedWindow(WINDOW, cv2.WINDOW_NORMAL)
        fps = cap.get(5) or 30
        if not live or args.record:
            writer = cv2.VideoWriter(str(folder/"demo.mp4"), cv2.VideoWriter_fourcc(*"mp4v"),fps,(960,540))
            if not writer.isOpened():
                raise RuntimeError("Video output unavailable")
        with (folder/"frames.csv").open("w",newline="",buffering=1) as file:
            log = csv.writer(file)
            log.writerow("frame,seconds,event,id,previous_id,visible,score,candidate,streak,cx,cy,fps,scores".split(","))
            start = time.monotonic()
            while True:
                ok, im = cap.read()
                if not ok:
                    if live or not frames: raise RuntimeError("Cannot read frame")
                    break
                im = cv2.resize(im,(960,540))
                result = model.track(im,device=0,tracker="bytetrack.yaml",persist=True,classes=[0],imgsz=640,retina_masks=True,verbose=False)[0]
                people = tracked_people(result)
                obs = features(im,people)
                old = matcher.tid
                chosen = None
                if old is None and obs:
                    valid = {k:people[k] for k in obs}
                    chosen = pick_person(im,valid) if live else max(valid,key=lambda i:valid[i][1].sum().item())
                    if chosen is None: break
                event, score = matcher.step(obs,chosen)
                visible = event in ("select","track","resume","rebind")
                target = people[matcher.tid] if visible else None
                cx = cy = ""
                if visible:
                    x,y,u,v = target[0]
                    cx,cy = round((x+u)/1920,4), round((y+v)/1080,4)
                elapsed = time.monotonic()-start
                rate = round((frames+1)/elapsed,2)
                sec = round(elapsed if live else frames/fps,3)
                frames += 1
                counts[event] += 1
                log.writerow([frames,sec,event,matcher.tid,old,int(visible),round(score,4),matcher.pending,matcher.count,cx,cy,rate,json.dumps({i:round(v,3) for i,v in getattr(matcher,'scores',{}).items()})])
                if event not in ("track","search","waiting"):
                    print(sec,event,old,matcher.tid,flush=True)
                draw_target(im,matcher.tid,target)
                cv2.putText(im,f"{event}  score {score:.2f}   {rate:.1f} fps   R: reselect   Q: exit",(10,524),0,.6,(0,230,255),2)
                if writer: writer.write(im)
                if live:
                    cv2.imshow(WINDOW,im)
                    key = cv2.waitKey(1)&255
                    if key in (27,81,113) or cv2.getWindowProperty(WINDOW,cv2.WND_PROP_VISIBLE)<1: break
                    if key in (82,114): matcher = Matcher()
    finally:
        cap.release()
        if writer: writer.release()
        cv2.destroyAllWindows()
        summary = dict(frames=frames,events=counts,visible=sum(counts[e] for e in ("select","track","resume","rebind")))
        (folder/"summary.json").write_text(json.dumps(summary,indent=2))
        print(summary)

if __name__ == "__main__":
    main()
