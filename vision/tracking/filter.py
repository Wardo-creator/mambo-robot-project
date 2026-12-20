from prepare import *
bad="v3_0221 v3_0296 v3_0412 v4_0309 v4_0345 v4_0911 v5_0001 v5_0086 v6_0358 v6_0414 v6_0592".split()
for split in ["train","val"]:
 names=sorted(f.stem for f in (R/"images"/split).glob("*.jpg") if f.stem not in bad)
 (R/(split+".txt")).write_text("".join(f"./images/{split}/{n}.jpg\n" for n in names))
 print(split,len(names))
(R/"data.yaml").write_text(f"path: {R.as_posix()}\ntrain: train.txt\nval: val.txt\nnames: [person]\n")
