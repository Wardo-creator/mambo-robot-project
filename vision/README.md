[第三版指定人物追踪、训练结果与实测报告](tracking/README.md) · 当前入口为 tracking/start-v3.cmd。

# 视觉部分

负责摄像头图像采集、手势识别、人员检测与目标追踪，以及向 STM32 发送控制指令。

## 单人定位

在独立 Python 环境中安装 Ultralytics，并准备本地 YOLO26n 检测权重。关闭其他正在使用摄像头的程序，然后运行：

```powershell
python vision/gesture/person_position.py --model D:/manboDog/yolo26n.pt
```

程序请求 1280×720，默认显示镜像预览。恰好检测到一人时输出归一化框中心，坐标从画面左上角起算。无人或多人时清空位置。可用 --camera 选择摄像头，用 --no-mirror 恢复原始方向。按 Q 或 Esc 退出。

## 指定目标追踪（早期版本）

使用安装了 Ultralytics 的环境、分割权重和本地视频。从仓库根目录运行：

```powershell
python .\vision\gesture\target_tracking.py --model 'D:\manboDog\yolo26n-seg.pt' --video 'D:\path\to\video.mp4'
```

在第一帧出现跟踪框时点击目标。之后只高亮该跟踪 ID 的掩膜和归一化框中心。原 ID 缺失时显示 Target lost 并清空位置，原 ID 再出现时恢复显示。按 Q 或 Esc 退出。ByteTrack 的 ID 是跨帧关联结果，遮挡时仍可能发生 ID 交换。

离线测试可加 --select-left --output result.mp4，自动选首个可跟踪画面中最左的人，并写入新视频。双人交叉样片实测选中粉色上衣目标 ID 1，290 帧均返回该 ID。抽查交叉前、中、后画面，高亮均跟随该目标。
