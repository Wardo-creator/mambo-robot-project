[第三版指定人物追踪、训练结果与实测报告](../tracking/README.md) · 当前入口为 tracking/start-v3.cmd。

**默认纯手势模式**。单手张掌 0.5 秒，看到 ARMED 后 5 秒内可选竖直举 V 字 0.4 秒切换方向（默认左，方向保持），再握拳 0.35 秒启动。保持握拳，张掌停止。再次启动需重新张掌。无手、多手、手腕跳变、异常骨架或帧间隔超过 250 ms 会取消授权。转向中丢失握拳或正常退出会尝试发送停止。画面冻结期间、蓝牙断开或程序崩溃无法保证停止，请安排队友现场看护电源。

先双击 preview-gesture.cmd 离线复测，核对控制台 TRIGGER 和 BLOCKED。确认物品不会误启动后再用 start-dog.cmd 选择出站串口。备用手动确认模式运行 start-dog.cmd space 或在命令后追加 --space-confirm，先选方向再张掌 5 帧按空格，3 秒内握拳 5 帧。

## 二次联调速查（本机）

先上电、确认 HC-05 当前出站端口、关闭串口助手和相机，留出转动空间，安排队友看护电源。双击同目录 start-dog.cmd，或在任意 PowerShell 中运行以下命令。启动时手放在画面外。每次启动均列出可用端口，请按 Windows 蓝牙设置中的 HC-05 出站编号输入数字或 COM 加数字，按回车确认。空回车刷新，Q 取消。程序仅检查端口是否存在，无法判断是否选对设备。

```powershell
& 'D:\manboDog\.camera-venv\Scripts\python.exe' 'D:\manboDog\mambo-team\vision\gesture\gesture_predict.py' --choose-port
```

确认 CONNECTED 后先张掌检查 TX 0x03，再按顶部新版步骤测试。每次换手势保持约一秒。结束前张掌，确认停稳后按 Q 或 Esc，再断蓝牙。离线时由队友现场安全停机。

## 旧版追踪（pilot 权重）

退出手势程序释放摄像头。双击同目录 start-tracking.cmd，两人入镜后点击目标框，观察绿色掩膜和坐标。交叉换位，再让目标完全出画，检查 Target lost 和另一人是否被误选。按小写 q 或 Esc 退出。跟踪依赖 ByteTrack ID，遮挡可能引起身份错换，需重新选人时重启。

两个启动文件按本机仓库与虚拟环境并列的目录布局编写。在 D:\manboDog 下复现训练和实时演示可分别运行以下命令。复现训练需本地原始 ZIP 和 yolo26n-seg.pt，重复训练会创建新目录，启动文件固定使用首次 pilot 权重。

```powershell
Set-Location D:\manboDog
.\.gpu-venv\Scripts\python.exe mambo-team/vision/gesture/train_person_seg.py
.\.gpu-venv\Scripts\python.exe mambo-team/vision/gesture/target_tracking.py --model person-seg-data/runs/pilot/weights/best.pt --camera 0 --device 0
```

使用 Ultralytics 8.4.228、PyTorch 2.10.0+cu128。单人视频前 18 帧样本训练，最后 4 张内部检查，微调 5 轮。同源检查不能代表泛化效果。另一段双人视频首帧选左侧人物，290 帧均返回目标 ID，抽查换位前后仍为同一人。该统计不代表逐帧身份准确率。
