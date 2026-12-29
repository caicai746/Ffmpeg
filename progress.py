from pathlib import Path
import re, sys, time

root = Path(__file__).resolve().parent
target = root / "README.md"
names = "PCM音频基础 WAV文件解析 RGB图像 YUV像素格式 FFmpeg入门 解封装 视频解码 音频解码 音频重采样 视频缩放与格式转换 视频编码 AAC音频编码 音视频封装 转码".split()
start, end = "<!-- progress -->", "<!-- /progress -->"
template = f"""# FFmpeg 学习记录

{start}
{end}

## 复习资料

- [WAV 结构与 PCM 提取](复习.md) · [WAV 内存布局](WAV_memory_layout.png)
- [RGB 转 YUV420P](RGB_to_YUV420P.png)
- [第 12 课 · 音频编码与 AAC](第12课_FFmpeg音频编码与AAC_源码复习笔记.md)

## 如何更新

在对应课程目录新建 DONE.md，写下验证结果或心得，即可标记为已掌握。删除该文件可取消标记。
新增课程沿用 lesson15_topic 的命名方式。统计区自动生成，请把学习日志写在下方。

在项目根目录运行 `python progress.py --watch` 可持续刷新本地进度，按 Ctrl+C 停止。
运行 `python progress.py` 可刷新一次。提交并推送后，GitHub 首页会显示新进度。
新克隆的仓库可运行 `git config core.hooksPath .githooks` 启用提交前刷新。

## 学习日志

"""
def update():
    old = target.read_text(encoding="utf-8") if target.exists() else template
    if old.count(start)!=1 or old.count(end)!=1 or old.index(start)>old.index(end):
        raise ValueError("请检查 README.md 中的进度区域标记")
    rows = []
    done = sources = 0
    for folder in sorted(root.glob("lesson*")):
        match = re.fullmatch(r"lesson(\d+)_(.+)", folder.name)
        if not match or not folder.is_dir():
            continue
        num, topic = match.groups()
        title = names[int(num)-1] if 1 <= int(num) <= len(names) else topic
        src = folder / "main.cpp"
        ok = (folder / "DONE.md").is_file()
        done += ok
        sources += src.is_file()
        link = f"[源码]({folder.name}/main.cpp)" if src.is_file() else "待添加"
        note = f" · [心得]({folder.name}/DONE.md)" if ok else ""
        rows.append(f"- [{'x' if ok else ' '}] [{num} {title}]({folder.name}/) · {link}{note}")
    block = f"\n\n**已掌握 {done}/{len(rows)} 课** · 已有源码 {sources} 课\n\n" + "\n".join(rows) + "\n\n"
    new = old.split(start)[0]+start+block+end+old.split(end)[1]
    if new != old or not target.exists():
        target.write_text(new, encoding="utf-8")
        print("README.md updated")

try:
    update()
    while "--watch" in sys.argv:
        time.sleep(2)
        update()
except KeyboardInterrupt:
    pass
