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
| `gesture_predict.py` | 实时手势分类与串口控制。加载 `gesture_model.pkl`，识别五种手势，在画面上显示结果；手势稳定 5 帧后，向串口发送对应控制字符。识别到单只张开手掌时，还根据手掌在画面中的大小估算低、中、高速度并发送速度字符。 |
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

### 4. 实时识别和串口控制

```powershell
python gesture_predict.py
```

同样支持 `--camera` 和 `--frames` 参数。默认串口为 `COM8`、波特率为 `9600`。指令映射如下：

| 识别结果 | 发送字符 |
| --- | --- |
| `OPEN`（张开手掌） | `F` |
| `FIST`（握拳） | `S` |
| `THUMB_UP`（竖拇指） | `B` |
| `POINT_LEFT`（指向左） | `L` |
| `POINT_RIGHT`（指向右） | `R` |
| 张开手掌时的低 / 中 / 高速度 | `2` / `4` / `6` |

手势控制指令只在单只手的识别结果连续稳定 5 帧且指令发生变化时发送；多只手或无有效手势时不会选择某一只手控制。速度根据食指根部与小指根部之间的画面距离估算，阈值为 `0.14` 和 `0.22`。串口打开或发送失败时程序会提示并继续以仅视觉识别模式运行。需要使用其他串口时，请修改 `gesture_predict.py` 中的 `SERIAL_PORT`。

按 `Q` 或 `Esc`，或关闭窗口退出。
