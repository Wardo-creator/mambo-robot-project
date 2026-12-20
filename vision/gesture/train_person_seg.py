"""Small local pilot. Run from workspace with the 22-frame CVAT training ZIP."""
from pathlib import Path
from zipfile import ZipFile
from ultralytics import YOLO


def main():
    root = Path("person-seg-data").resolve()
    data = root / "pilot22"
    with ZipFile(root / "mambo-person-seg-train.zip") as z:
        names = sorted(n for n in z.namelist() if n.startswith("images/train/") and n.endswith(".jpg"))
        if len(names) != 22:
            raise ValueError("Expected the original 22-frame export")
        for i, name in enumerate(names):
            split = "train" if i < 18 else "val"
            for folder, ext in (("images", ".jpg"), ("labels", ".txt")):
                dest = data / folder / split / Path(name).with_suffix(ext).name
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(z.read(f"{folder}/train/{dest.name}"))
    config = data / "data.yaml"
    config.write_text(f"path: {data.as_posix()}\ntrain: images/train\nval: images/val\nnames: [person]\n", encoding="utf8")
    model = YOLO("yolo26n-seg.pt")
    model.train(data=str(config), project=str(root / "runs"), name="pilot", device=0,
                epochs=5, imgsz=640, batch=4, workers=0, amp=False, freeze=10,
                optimizer="AdamW", lr0=0.0002, warmup_epochs=0, mosaic=0, plots=True)


if __name__ == "__main__":
    main()
