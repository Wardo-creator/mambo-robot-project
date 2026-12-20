from prepare import *
if __name__=="__main__":
 YOLO(base).train(data=str(R/"data.yaml"),project=str(R),name="seg",device=0,epochs=30,patience=8,batch=8,imgsz=640,workers=0,amp=False,freeze=10,optimizer="AdamW",lr0=.0002,mosaic=0,plots=True,seed=42)
