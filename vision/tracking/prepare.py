from pathlib import Path
import numpy as np, cv2, zipfile, json
from ultralytics import YOLO
workspace=Path(__file__).resolve().parents[3]
R=workspace/"person-seg-data"/"retrain"
V=workspace/"person-seg-data"/"videos"
clips=[V/f"WIN_202612{t}_Pro.mp4" for t in ("20_23_30_05","20_23_31_16","20_23_31_58","20_23_33_23","20_23_34_33","21_00_10_36")]
base=R.parents[1]/"yolo26n-seg.pt"
if __name__=="__main__":
 for split in ("train","val"):
    for d in ("images","labels"): (R/d/split).mkdir(parents=True,exist_ok=True)
 with zipfile.ZipFile(R.parent/"mambo-person-seg-train.zip") as z:
    for n in z.namelist():
        if n.startswith(("images/train/","labels/train/")) and n.endswith((".jpg",".txt")):
            (R/n).write_bytes(z.read(n))
 model=YOLO(base)
 info=[]
 for i,k in enumerate([0,20,18,25,12,15]):
    if not k: continue
    split="train" if i<=3 else "val"
    cap=cv2.VideoCapture(str(clips[i]))
    previews=[]
    for idx in np.linspace(4,int(cap.get(7))-6,k,dtype=int):
        cap.set(1,int(idx)-3)
        def sharp(im):
            return cv2.Laplacian(cv2.resize(im,(480,270))[:,:,1],cv2.CV_32F).var()
        frames=[cap.read()[1] for j in range(7)]
        j=max(range(7),key=lambda j:sharp(frames[j]))
        im=frames[j]
        name=f"v{i+1}_{idx-3+j:04d}"
        res=model(im,device=0,imgsz=960,classes=[0],conf=.28,verbose=False,retina_masks=True)[0]
        lines=[]
        small=cv2.resize(im,(224,126))
        if res.masks is not None:
            for p in res.masks.xyn:
                p=p.clip(0,1)
                if len(p)<3 or cv2.contourArea(p)<.0008: continue
                lines.append("0 "+" ".join("%.6f"%v for v in p.ravel()))
                cv2.polylines(small,[(p*[224,126]).astype(np.int32)],True,(0,255,0),1)
        cv2.putText(small,name,(4,16),0,.45,(0,255,255),1)
        previews.append(small)
        info.append([name,split,len(lines)])
        if not lines: continue
        cv2.imwrite(str(R/"images"/split/(name+".jpg")),im)
        (R/"labels"/split/(name+".txt")).write_text("\n".join(lines)+"\n")
    cap.release()
    while len(previews)%5: previews.append(np.zeros_like(small))
    cv2.imwrite(str(R/f"review{i+1}.jpg"),np.vstack([np.hstack(previews[j:j+5]) for j in range(0,len(previews),5)]))
    print(i+1,info[-k:],flush=True)
 (R/"manifest.json").write_text(json.dumps(info))
 (R/"data.yaml").write_text(f"path: {R.as_posix()}\ntrain: images/train\nval: images/val\nnames: [person]\n")
