**默认纯手势模式**。单手张掌 0.5 秒，看到 ARMED 后 5 秒内可选竖直举 V 字 0.4 秒切换方向（默认左，方向保持），再握拳 0.35 秒启动。保持握拳，张掌停止。再次启动需重新张掌。无手、多手、手腕跳变、异常骨架或帧间隔超过 250 ms 会取消授权。转向中丢失握拳或正常退出会尝试发送停止。画面冻结期间、蓝牙断开或程序崩溃无法保证停止，请安排队友现场看护电源。

先双击 preview-gesture.cmd 离线复测，核对控制台 TRIGGER 和 BLOCKED。确认物品不会误启动后再用 start-dog.cmd 选择出站串口。备用手动确认模式运行 start-dog.cmd space 或在命令后追加 --space-confirm，先选方向再张掌 5 帧按空格，3 秒内握拳 5 帧。

# 摄像头手势识别与控制

这是一个基于摄像头和 MediaPipe 手部关键点的手势项目，包含实时手部追踪、训练数据采集、手势分类模型训练，以及通过串口发送手势控制指令等功能。默认使用项目自带的 MediaPipe Tasks 模型，不需要运行时联网下载模型。

## 运行环境

- Windows、Python 3.11（项目当前使用的虚拟环境）
- 可用摄像头
- Python 环境需安装代码使用的 OpenCV、MediaPipe、NumPy、Pillow、pandas、scikit-learn、joblib 和 pyserial 等库
- 采集数据时使用 Windows 的 Segoe UI Emoji 字体显示菜单图标

在项目目录的 PowerShell 中运行。若虚拟环境尚未激活，可显式调用其解释器：

```powershell
.\venv\Scripts\python.exe hand_tracking.py
```

也可以先激活虚拟环境，再使用 `python`：

```powershell
.\venv\Scripts\Activate.ps1
python hand_tracking.py
```

## 各文件功能

| 文件 | 功能 |
| --- | --- |
| `hand_tracking.py` | 实时手部追踪示例。读取摄像头画面，最多检测两只手，显示每只手的 21 个关键点、编号及骨架连线；同时根据第一只手手腕到食指尖的距离，粗略打印食指伸直或弯曲状态。 |
| `collect_data.py` | 手势训练数据采集。按数字键选择手势，倒计时 3 秒后采集每类最多 500 条关键点记录，追加保存至 `gesture_data.csv`。支持握拳、张开手掌、竖拇指、指向左、指向右五类。 |
| `gesture_features.py` | 训练和预测共用的特征归一化函数。将每只手的手腕设为原点，并用食指根部到小指根部的距离缩放 21 个关键点的 63 维坐标，降低手在画面中的位置和大小对分类的影响。 |
| `train_model.py` | 从 `gesture_data.csv` 读取五类标注数据，按 80/20 分层划分训练集和测试集，训练包含归一化和 KNN 分类器（`k=5`）的流水线，并保存模型和评估报告。 |
| `gesture_predict.py` | 实时识别手势并通过蓝牙串口控制机器狗。握拳转向，张掌停止，V 字预选下一次转向的方向。 |
| `models/hand_landmarker.task` | MediaPipe Hand Landmarker 模型，供追踪、采集及预测程序使用。 |
| `gesture_data.csv` | 已采集的关键点训练数据；每行包括手势标签和 21 个关键点的 x、y、z 坐标。 |
| `gesture_model.pkl` | 训练生成的归一化 + KNN 分类流水线，供 `gesture_predict.py` 加载。 |
| `training_report.json` | 最近一次训练的样本数、准确率、混淆矩阵、分类指标、归一化配置及依赖版本等信息。 |
| `hand_tracking_legacy.py.bak`、`test_legacy.py.bak` | 旧实现的备份文件，不是当前运行入口。 |

## 运行流程

### 1. 实时查看手部关键点

```powershell
python hand_tracking.py
```

默认使用摄像头索引 `0`。可通过 `--camera` 选择其他摄像头，通过 `--frames` 设置处理帧数上限（`0` 表示不限帧数）：

```powershell
python hand_tracking.py --camera 1 --frames 150
```

按 `Q` 或 `Esc`，或关闭窗口退出。

### 2. 采集手势数据

```powershell
python collect_data.py
```

在窗口中按 `0` 至 `4` 选择要采集的手势：

| 按键/标签 | 手势 |
| --- | --- |
| `0` | 握拳 |
| `1` | 张开手掌 |
| `2` | 竖拇指 |
| `3` | 指向左 |
| `4` | 指向右 |

每类最多采集 500 条有效样本。采集过程中会显示倒计时和当前进度；再次启动时会向现有 CSV 追加数据。按 `Q` 或 `Esc` 退出，已写入的数据会保留。

### 3. 训练分类模型

```powershell
python train_model.py
```

训练要求五种手势都至少有两条有效样本。脚本将模型保存到 `gesture_model.pkl`，并将测试集评估结果写入 `training_report.json`。当前报告中的随机帧划分准确率为 100%；相邻视频帧可能高度相似，因此此结果不等同于真实使用准确率，建议另行录制数据验证。

### 4. 实时识别和蓝牙串口控制

不连接机器狗时，运行 `python gesture_predict.py` 查看识别效果。配对 HC-05 后，用实际的出站串口替换示例中的 `COM8`：

```powershell
python gesture_predict.py --port COM8
```

默认请求 1280×720，启动时打印摄像头实际返回的分辨率。可用 `--width 1920 --height 1080` 调整，也支持 `--camera` 和 `--frames`。串口使用 9600 波特率、8N1，每条指令发送一个原始字节，不加 CR/LF。

| 手势 | 行为 |
| --- | --- |
| 握拳 | 默认发送 `0x07` 左转，预选右转后发送 `0x08`。固件执行 5 个转向周期。 |
| 张掌 | 发送 `0x03`，由固件打断转向并切换到立正。 |
| V 字 | 只切换下一次握拳的方向，当前不发送字节。V 字由手部关键点几何规则识别。 |
| 其他手势、多手或无手 | 转向中触发停止。 |

启动与选向按持续时间判断。界面显示下一次转向和最近成功发送的字节。终端按启动后的秒数记录事件：`TX` 为写入串口成功，`TX FAILED` 为写入失败，离线时的 `TRIGGER` 只显示拟发送的字节。V 字日志显示预选方向，不发送字节。串口打开或写入失败后继续显示识别结果。当前固件在蓝牙断开后会执行完剩余转向周期，无需心跳。

按 Q 或 Esc，或关闭窗口退出。

蓝牙配对、联调步骤与实测结果见 [HC-05 实机联调记录](bluetooth-integration.md)。
