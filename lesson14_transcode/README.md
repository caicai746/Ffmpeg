# 第 14 课 · 转码

在本目录运行程序。将带有视频和音频轨道的 MP4 文件命名为 `test.mp4`，或在本目录用 PowerShell 复制第 5 课的样例（仅在没有输入文件时执行）。

```powershell
if (!(Test-Path .\test.mp4)) {
    Copy-Item ..\lesson05_ffmpeg\test.mp4 .\test.mp4
}
```

程序会将结果写入 `test_output.mp4`。输入和输出视频都保留在本地。
