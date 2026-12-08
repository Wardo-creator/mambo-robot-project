# 视觉部分

负责摄像头图像采集、手势识别、人员检测与目标追踪，以及向 STM32 发送控制指令。

## 单人定位

在独立 Python 环境中安装 Ultralytics，并准备本地 YOLO26n 检测权重。关闭其他正在使用摄像头的程序，然后运行：

```powershell
python vision/gesture/person_position.py --model D:/manboDog/yolo26n.pt
```

程序请求 1280×720，默认显示镜像预览。恰好检测到一人时输出归一化框中心，坐标从画面左上角起算。无人或多人时清空位置。可用 --camera 选择摄像头，用 --no-mirror 恢复原始方向。按 Q 或 Esc 退出。
