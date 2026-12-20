# 第三版指定人物追踪

双击本目录的 start-v3.cmd，在画面中点击人物。绿色区域表示目标掩膜，坐标为检测框中心除以画面宽高。按 R 重新选择，按 Q 或 Esc 退出。追踪程序不发送机器狗指令。使用前退出其他摄像头程序。

## 实测记录

本次摄像头运行 104.423 秒，共处理 2085 帧，其中 1624 帧显示目标。累计平均 19.97 FPS，包括等待选人的时间。记录了两次选人、八次丢失、五次原 ID 恢复和两次跨 ID 恢复。操作者确认两次重新绑定均跟随原人物。

| 丢失至恢复（秒） | ID 变化 | 间隔 |
| --- | --- | --- |
| 12.621 至 18.982 | 1 → 20 | 6.361 秒 |
| 61.711 至 66.671 | 20 → 27 | 4.960 秒 |

间隔包含人物离开画面的时间。第 100.230 秒最后一次丢失，退出前未恢复。末帧两人匹配分数为 0.790 和 0.759，差距小于 0.10，程序维持丢失状态。相似衣着或光照变化可能导致误配或拒绝恢复。分数不代表身份概率。

[事件记录](events.csv) · [统计](summary.json) · [训练曲线](results.png) · [逐轮指标](results.csv)

## 模型与训练

YOLO26n-seg 微调单类 person。78 张训练图、22 张验证图，分属不同视频。初始 22 张由 CVAT 导出，新增轮廓为预训练模型生成并经预览筛选的伪标签。验证集同样使用伪标签，指标只反映与标注的一致性。最多 30 轮，第 23 轮提前停止，选择第 15 轮。该轮掩膜 mAP50 为 0.9752，mAP50-95 为 0.86064。

ByteTrack 提供候选 ID。关联模型根据固定机位的前后景位置构造 1303 对弱标注样本，学习掩膜内 Lab 颜色特征的距离权重。新机位需重新检查位置假设。第三版结合初始外观、历史样本和直方图，原 ID 恢复需连续 3 帧，新 ID 需 6 帧，曾被判断为干扰者的 ID 需 10 帧及更高分数。

## 本地布局和复现

仓库与 .gpu-venv、person-seg-data 位于同一父目录。实测环境为 Python 3.13、PyTorch 2.10.0+cu128、Ultralytics 8.4.228、OpenCV 5.1、lap，使用 CUDA 设备 0。运行依赖本地 person-seg-data/v2/seg/weights/best.pt 和 person-seg-data/v2/association.npz，校验值见 [weights.sha256](weights.sha256)。仓库不含私人视频、图片或权重。运行日志写入 person-seg-data/v3/logs 下独立目录。

复现实验需要父目录中的 yolo26n-seg.pt、person-seg-data/mambo-person-seg-train.zip 以及 person-seg-data/videos 中 prepare.py 所列第 2 至 6 段原视频。使用空的 retrain 目录，按顺序执行以下命令。filter.py 的剔除列表只适用于本次抽帧。输出位于 person-seg-data/retrain，启动器仍读取已验证的 v2 权重。

```powershell
# 从仓库根目录运行
$py = '..\.gpu-venv\Scripts\python.exe'
& $py vision/tracking/prepare.py
& $py vision/tracking/filter.py
& $py vision/tracking/train.py
& $py vision/tracking/associate.py
# 检查已部署的匹配逻辑
& $py vision/tracking/test_match.py
```
