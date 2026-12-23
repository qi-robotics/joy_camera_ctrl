# -*- coding: utf-8 -*-
"""
生成《相机开发指南》PPT —— 面向学生 / 课程演示。

特点：
  - 不深入代码细节，只讲「这是什么 / 怎么装 / 怎么跑 / 怎么用」
  - 学生看完即可照着命令把项目跑起来并用起来
  - 生成脚本保留在本文件中，随时可重新生成

运行：  python3 generate_usage_ppt.py
产出：  文档/相机开发指南.pptx
"""
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE
import os

# ---------- 配色 ----------
BG_DARK = RGBColor(0x1A, 0x1A, 0x2E)
RED     = RGBColor(0xE9, 0x45, 0x60)
BLUE    = RGBColor(0x0F, 0x34, 0x60)
LIGHT   = RGBColor(0xEE, 0xEE, 0xEE)
GREY    = RGBColor(0xAA, 0xAA, 0xAA)
CYAN    = RGBColor(0x66, 0xCC, 0xFF)
WHITE   = RGBColor(0xFF, 0xFF, 0xFF)
CARD_BG = RGBColor(0x16, 0x21, 0x3E)
CODE_BG = RGBColor(0x10, 0x10, 0x1A)
CODE_FG = RGBColor(0x9E, 0xFF, 0xB0)

prs = Presentation()
prs.slide_width = Inches(13.333)
prs.slide_height = Inches(7.5)
BLANK = prs.slide_layouts[6]

# ---------- 基础组件 ----------
def set_bg(s, c):
    s.background.fill.solid(); s.background.fill.fore_color.rgb = c

def add_text(s, l, t, w, h, lines, align=PP_ALIGN.LEFT, anchor=MSO_ANCHOR.TOP):
    tb = s.shapes.add_textbox(Inches(l), Inches(t), Inches(w), Inches(h))
    tf = tb.text_frame; tf.word_wrap = True; tf.vertical_anchor = anchor
    first = True
    for text, size, color, bold in lines:
        p = tf.paragraphs[0] if first else tf.add_paragraph(); first = False
        p.alignment = align; p.space_after = Pt(6)
        r = p.add_run(); r.text = text
        r.font.size = Pt(size); r.font.color.rgb = color; r.font.bold = bold
        r.font.name = "Microsoft YaHei"
    return tb

def fill_rect(s, l, t, w, h, c, line=None):
    sp = s.shapes.add_shape(MSO_SHAPE.RECTANGLE, Inches(l), Inches(t), Inches(w), Inches(h))
    sp.fill.solid(); sp.fill.fore_color.rgb = c
    if line is None: sp.line.fill.background()
    else: sp.line.color.rgb = line
    sp.shadow.inherit = False
    return sp

def title_bar(s, num, title):
    fill_rect(s, 0, 0, 0.18, 7.5, RED)
    # 序号与标题放入同一文本框、同一行，左对齐并统一垂直居中，保证基线对齐
    tb = s.shapes.add_textbox(Inches(0.5), Inches(0.45), Inches(12.5), Inches(0.9))
    tf = tb.text_frame; tf.word_wrap = True
    tf.vertical_anchor = MSO_ANCHOR.MIDDLE
    p = tf.paragraphs[0]; p.alignment = PP_ALIGN.LEFT
    r1 = p.add_run(); r1.text = num + "  "
    r1.font.size = Pt(36); r1.font.color.rgb = RED; r1.font.bold = True; r1.font.name = "Microsoft YaHei"
    r2 = p.add_run(); r2.text = title
    r2.font.size = Pt(36); r2.font.color.rgb = WHITE; r2.font.bold = True; r2.font.name = "Microsoft YaHei"
    ln = s.shapes.add_connector(2, Inches(0.5), Inches(1.45), Inches(12.8), Inches(1.45))
    ln.line.color.rgb = RGBColor(0x44, 0x44, 0x66); ln.line.width = Pt(1)

def footer(s):
    add_text(s, 9.5, 7.0, 3.8, 0.4,
             [("相机开发指南", 12, GREY, False)], align=PP_ALIGN.RIGHT)

def bullets(s, l, t, w, h, items, size=19):
    tb = s.shapes.add_textbox(Inches(l), Inches(t), Inches(w), Inches(h))
    tf = tb.text_frame; tf.word_wrap = True; first = True
    for it in items:
        lvl, txt = (0, it) if not isinstance(it, tuple) else it
        p = tf.paragraphs[0] if first else tf.add_paragraph(); first = False
        p.level = lvl; p.space_after = Pt(7)
        r = p.add_run(); r.text = ("•  " if lvl == 0 else "–  ") + txt
        r.font.size = Pt(size if lvl == 0 else size - 2)
        r.font.color.rgb = LIGHT if lvl == 0 else RGBColor(0xCC, 0xCC, 0xCC)
        r.font.name = "Microsoft YaHei"

def card(s, l, t, w, h, title, items, bsize=18):
    fill_rect(s, l, t, w, h, CARD_BG, line=RGBColor(0x33, 0x33, 0x55))
    fill_rect(s, l, t, w, 0.6, RGBColor(0x16, 0x21, 0x3E))
    add_text(s, l + 0.25, t + 0.08, w - 0.4, 0.5, [(title, 20, RED, True)])
    bullets(s, l + 0.25, t + 0.7, w - 0.5, h - 0.8, items, size=bsize)

def code_box(s, l, t, w, h, code, size=13):
    fill_rect(s, l, t, w, h, CODE_BG, line=RGBColor(0x33, 0x33, 0x55))
    tb = s.shapes.add_textbox(Inches(l + 0.15), Inches(t + 0.12), Inches(w - 0.3), Inches(h - 0.2))
    tf = tb.text_frame; tf.word_wrap = True; first = True
    for line in code.split("\n"):
        p = tf.paragraphs[0] if first else tf.add_paragraph(); first = False
        p.space_after = Pt(2); p.space_before = Pt(2)
        r = p.add_run(); r.text = line if line else " "
        r.font.size = Pt(size); r.font.color.rgb = CODE_FG; r.font.name = "Consolas"
    return tb

# =====================================================================
# 1. 封面
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BLUE)
add_text(s, 0, 2.0, 13.333, 1.0, [("joy_camera_ctrl", 60, RED, True)], align=PP_ALIGN.CENTER)
add_text(s, 0, 3.2, 13.333, 0.7, [("手柄控制云台相机 · 相机开发指南", 30, LIGHT, False)], align=PP_ALIGN.CENTER)
add_text(s, 0, 4.6, 13.333, 1.2,
         [("项目路径：~/workspace/joy_camera_ctrl", 16, GREY, False)],
         align=PP_ALIGN.CENTER)

# =====================================================================
# 2. 这个系统能做什么（一句话 + 三件事）
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "01", "这个系统能做什么")
fill_rect(s, 0.6, 1.7, 12.1, 1.1, BLUE)
add_text(s, 0.85, 1.85, 11.6, 0.9,
         [("一句话：用手柄远程控制云台相机 —— 转云台、变焦、拍照，并把照片传出去。",20, CYAN, True)],
         anchor=MSO_ANCHOR.MIDDLE)
card(s, 0.6, 3.0, 3.9, 3.6, "接收手柄", ["另一台机器发来手柄摇杆 / 按键", "本机通过 DDS 实时接收"])
card(s, 4.7, 3.0, 3.9, 3.6, "控制相机", ["云台左右 / 上下转", "焦距放大缩小", "可见光 / 热成像拍照"])
card(s, 8.8, 3.0, 3.9, 3.6, "对外服务", ["HTTP 接口供界面调用", "拍照图片可上传 / 访问"])
footer(s)

# =====================================================================
# 2.5 系统架构图：手柄(B) → ROS → DDS → 本程序(A) → 相机
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "02", "消息如何流转")
add_text(s, 0.6, 1.5, 12.1, 0.5,
         [("手柄插在电脑 B，B 启动 ROS；本程序在电脑 A 调用 CycloneDDS 接收手柄消息，并转发给相机。", 16, CYAN, True)])
IMG = "/home/ubuntu/workspace/joy_camera_ctrl迁移/docs/架构示意图.png"
if os.path.exists(IMG):
    s.shapes.add_picture(IMG, Inches(0.3), Inches(1.55), width=Inches(12.7))
else:
    add_text(s, 0.6, 3.6, 12.1, 3.0,
             [("（架构示意图缺失：docs/架构示意图.png 未生成，请先导出 PNG）", 16, RED, True)])
footer(s)

# =====================================================================
# 3. 你需要准备哪些"零件"
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "03", "你需要准备的“零件”")
card(s, 0.6, 1.7, 5.9, 2.6, "硬件 / 设备", [
    "一台能跑 Linux 的电脑（目标机）",
    "云台相机（提供 RTSP 视频流）",
    "游戏手柄（接在另一台机器上发布）",
])
card(s, 6.8, 1.7, 5.9, 2.6, "软件 / 服务", [
    "ffmpeg（截视频帧，必须装）",
    "CycloneDDS（DDS 通信，编译安装）",
    "cmake / g++ / make / yaml-cpp",
])
fill_rect(s, 0.6, 4.6, 12.1, 1.8, RGBColor(0xFF, 0xFF, 0xFF))
add_text(s, 0.85, 4.75, 11.6, 1.6,
         [("关键配置分散在多处，换环境都要核对：",17, RED, True),
          ("• config.yaml —— 相机 IP/端口、DDS 域号、HTTP 端口、上传地址等",15, RGBColor(0x33,0x33,0x33), False),
          ("• cyclonedds.xml —— DDS 网卡（NetworkInterface，如 eth1），决定走哪块网卡",15, RGBColor(0x33,0x33,0x33), False),
          ("• build.sh / start_all.sh 中的 LD_LIBRARY_PATH —— CycloneDDS 库路径（~/Programs）",15, RGBColor(0x33,0x33,0x33), False)])
footer(s)

# =====================================================================
# 4. 第一步：安装运行环境
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "04", "第一步 · 安装运行环境")
add_text(s, 0.6, 1.55, 12.1, 0.5,
         [("在新机器上，用迁移包（joy_camera_ctrl迁移/）里的两个脚本即可快速装好环境。", 18, CYAN, True)])
card(s, 0.6, 2.2, 5.9, 4.0, "install_sys_libs.sh —— 装系统库", [
    "sudo 安装：cmake / g++ / make",
    "libyaml-cpp-dev（配置解析）",
    "ffmpeg（RTSP 截帧，必装）",
    "自动校验上述依赖是否到位",
    "CycloneDDS 由 deploy.sh 归位，不走 apt",
])
card(s, 6.8, 2.2, 5.9, 3.0, "deploy.sh —— 依赖编译并归位", [
    "编译 2 个库源码并安装到 ~/Programs/",
    "cyclonedds（先）",
    "cyclonedds-cxx（后，依赖前者）",
    "项目归位到 ~/workspace/joy_camera_ctrl",
    "安装 systemd 用户服务（开机自启）",
])
fill_rect(s, 0.6, 6.4, 12.1, 0.55, BLUE)
add_text(s, 0.85, 6.42, 11.6, 0.45,
         [("推荐顺序：先 install_sys_libs.sh 装系统库 → 再 deploy.sh 编译并归位依赖 → build.sh 编译。",14, LIGHT, False)],
         anchor=MSO_ANCHOR.MIDDLE)
add_text(s, 0.6, 7.05, 12.1, 0.5,
         [("装环境前先检查相机网口灯是否亮：灯亮代表网线已连、链路物理联通，再进行后续网络配置。", 14, GREY, False)])
footer(s)

# =====================================================================
# 5. 第二步：编译程序
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "05", "第二步 · 编译程序")
add_text(s, 0.6, 1.55, 12.1, 0.5,
         [("一行命令完成编译，build.sh 已帮你设好库路径。", 18, CYAN, True)])
BUILD = (
"# 进入项目目录\n"
"cd ~/workspace/joy_camera_ctrl\n"
"\n"
"# 方式一：用脚本（推荐）\n"
"bash build.sh\n"
"\n"
"# 编译产物\n"
"./build/joy_camera_ctrl      # 主程序\n"
)
code_box(s, 0.6, 2.2, 12.1, 3.6, BUILD, size=14)
add_text(s, 0.6, 6.0, 12.1, 0.6,
         [("提示：若提示找不到 ddsc / idlc，先确认上一步 CycloneDDS 已装好。", 15, GREY, False)])
footer(s)

# =====================================================================
# 6.5 第二步与第三步之间：修改网口与配置 domain id / 网络
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "06", "第三步 · 配置网口 / domain id / 网络")
add_text(s, 0.6, 1.5, 12.1, 0.9,
         [("相机走 UDP、手柄走 DDS，二者在不同网口。启动前必须让本机网口与对端同网段，", 17, CYAN, True),
          ("并核对 config.yaml 与 cyclonedds.xml 的 domain_id 一致、DDS 绑对网口。", 17, CYAN, True)])
# 左：config.yaml 要点
add_text(s, 0.6, 2.55, 5.9, 0.4, [("config.yaml（相机 + domain）", 15, CYAN, True)])
CFG = (
"camera:\n"
"  ip: \"192.168.144.108\"   # 相机 IP\n"
"  local_port: 6667\n"
"dds:\n"
"  domain_id: 50            # 与 xml 保持一致\n"
"  xml: \"cyclonedds.xml\"\n"
"# 本机网口需与相机同网段：\n"
"#   ip addr add 192.168.144.50/24 dev <相机口>\n"
)
code_box(s, 0.6, 2.95, 5.9, 3.0, CFG, size=12)
# 右：cyclonedds.xml 要点
add_text(s, 6.8, 2.55, 5.9, 0.4, [("cyclonedds.xml（DDS 网口）", 15, CYAN, True)])
XML = (
"<CycloneDDS>\n"
"  <Domain id=\"50\">\n"
"    <General>\n"
"      <Interfaces>\n"
"        <NetworkInterface name=\"eth1\"\n"
"             priority=\"default\"/>\n"
"      </Interfaces>\n"
"    </General>\n"
"  </Domain>\n"
"</CycloneDDS>\n"
"# DDS 走 eth1（手柄电脑所在口）\n"
"# 该口需配同网段静态 IP\n"
)
code_box(s, 6.8, 2.95, 5.9, 3.0, XML, size=12)
add_text(s, 0.6, 6.15, 12.1, 0.7,
         [("要点：①相机口配 192.168.144.x/24 与相机同网段  ②eth1 配手柄电脑同网段静态IP（不设网关）",
           14, GREY, False),
          ("③config.yaml 与 xml 的 domain_id 必须一致（当前均为 50）  ④改完重启服务生效。", 14, GREY, False)])
footer(s)

# =====================================================================
# 6. 第三步：启动 / 停止
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "07", "第四步 · 启动与停止")
add_text(s, 0.6, 1.55, 12.1, 0.5,
         [("用 systemd 用户服务管理进程，崩溃自动重启、开机自启。", 18, CYAN, True)])
RUN = (
"# 启动服务（并设为开机自启）\n"
"systemctl --user enable --now joy-camera-ctrl\n"
"\n"
"# 单次启动（不设置开机自启）\n"
"systemctl --user start joy-camera-ctrl\n"
"\n"
"# 停止服务\n"
"systemctl --user stop joy-camera-ctrl\n"
"\n"
"# 查看服务状态（是否启动 / 报错）\n"
"systemctl --user status joy-camera-ctrl\n"
"journalctl --user -u joy-camera-ctrl -n 50 --no-pager\n"
"\n"
"# 重启服务\n"
"systemctl --user restart joy-camera-ctrl\n"
)
code_box(s, 0.6, 2.2, 12.1, 3.6, RUN, size=14)
fill_rect(s, 0.6, 5.8, 12.1, 0.9, BLUE)
add_text(s, 0.85, 5.9, 11.6, 0.7,
         [("自启已由 deploy.sh 启用；新机器需开 lingering：loginctl enable-linger $USER，否则重启后用户未登录不启动。",15, LIGHT, False)],
         anchor=MSO_ANCHOR.MIDDLE)
footer(s)

# =====================================================================
# 7. 第四步：用手柄控制
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "08", "第五步 · 用手柄控制相机")
add_text(s, 0.6, 1.55, 12.1, 0.5,
         [("程序跑起来后，拿起另一台机器上的手柄即可操作：", 18, CYAN, True)])
card(s, 0.6, 2.2, 5.9, 4.3, "摇杆 / 方向键", [
    "D-Pad ↑ / ↓：云台上下（俯仰）",
    "D-Pad ← / →：云台左右（航向）",
    "LB / RB：焦距 − / +（变焦）",
])
card(s, 6.8, 2.2, 5.9, 4.3, "功能按键", [
    "A 键：可见光拍照 + 位姿上报",
    "Y 键：热成像拍照",
    "B 键：云台回中（回到初始姿态）",
])
footer(s)

# =====================================================================
# 8. 第五步：用 HTTP 接口控制（不接手柄也能用）
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "09", "第六步 · 用 HTTP 接口控制")
add_text(s, 0.6, 1.55, 12.1, 0.5,
         [("没有手柄也能用：程序自带 HTTP 服务（默认 :8080），发请求即可控制。", 18, CYAN, True)])
API = (
"# 拍照（可见光）\n"
"curl -X POST http://<本机IP>:8080/gimbal/capture \\\n"
"     -d '{\"camera_type\":\"visible\"}'\n"
"\n"
"# 云台回中\n"
"curl -X POST http://<本机IP>:8080/gimbal/center\n"
"\n"
"# 控制云台姿态（yaw/pitch 角度）\n"
"curl -X POST http://<本机IP>:8080/gimbal/move \\\n"
"     -d '{\"yaw\":30,\"pitch\":-10}'\n"
)
code_box(s, 0.6, 2.2, 7.1, 4.2, API, size=13)
card(s, 7.9, 2.2, 4.8, 4.2, "常用接口一览", [
    "POST /gimbal/move：姿态控制",
    "POST /gimbal/center：回中",
    "POST /gimbal/capture：拍照",
    "GET  /gimbal/pose：读位姿",
    "GET  /files/capture/*：看图",
])
footer(s)

# =====================================================================
# 9. 第六步：查看拍到的照片
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "10", "第七步 · 查看拍到的照片")
card(s, 0.6, 1.8, 5.9, 2.3, "本地文件", [
    "照片存于 photos/YYYYMMDD/",
    "按日期分目录，文件名带时间戳",
])
card(s, 6.8, 1.8, 5.9, 2.3, "网页访问", [
    "HTTP 提供 /files/capture/*",
    "浏览器直接打开图片 URL",
])
fill_rect(s, 0.6, 4.4, 12.1, 2.0, RGBColor(0xFF, 0xFF, 0xFF))
add_text(s, 0.85, 4.55, 11.6, 1.8,
         [("拍照流程：A / Y 键 或 调接口 → ffmpeg 从 RTSP 截一帧 → 并存图 + 通知 + 上传。",17, RED, True),
          ("⚠ 注意：ffmpeg 缺失会导致拍照失败（返回 500），请确认第一步已正确安装。",15, RGBColor(0x33,0x33,0x33), False),
          ("图片对外可访问地址形如 http://<本机IP>:8080/files/capture/20260810/vis_xxx.png",15, RGBColor(0x33,0x33,0x33), False)])
footer(s)

# =====================================================================
# 10. 常见问题速查
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "11", "第八步 · 常见问题速查")
card(s, 0.6, 1.7, 5.9, 4.8, "编译 / 启动", [
    "找不到 ddsc / idlc → 先装 CycloneDDS",
    "库冲突报错 → 检查 LD_LIBRARY_PATH",
    "启动没反应 → 看 config.yaml 的相机 IP",
    "手柄没反应 → 确认另一台机器在发 DDS",
])
card(s, 6.8, 1.7, 5.9, 4.8, "拍照 / 接口", [
    "拍照返回 500 → 多半 ffmpeg 没装",
    "接口连不上 → 确认 :8080 在监听",
    "照片打不开 → 看 /files/capture 路径",
    "换环境 → 核对 config.yaml + cyclonedds.xml",
])
footer(s)

# =====================================================================
# 11. 小结
# =====================================================================
s = prs.slides.add_slide(BLANK); set_bg(s, BG_DARK)
title_bar(s, "12", "第九步 · 小结 · 上手路线")
fill_rect(s, 0.6, 1.8, 12.1, 1.0, BLUE)
add_text(s, 0.85, 1.9, 11.6, 0.9,
         [("装环境 → 编译 → 启动 → 手柄/接口控制 → 看照片", 22, CYAN, True)],
         anchor=MSO_ANCHOR.MIDDLE)
card(s, 0.6, 3.0, 5.9, 3.4, "记住三句话", [
    "关键配置在 config.yaml + cyclonedds.xml",
    "启动 / 停止用 start_all.sh / stop_all.sh",
    "没有手柄也能用 HTTP 接口控制",
])
card(s, 6.8, 3.0, 5.9, 3.4, "建议", [
    "先照命令跑通，再理解原理",
    "改参数看效果，建立直觉",
    "出问题看日志和本指南速查",
])
footer(s)

# ---------- 保存 ----------
OUT = "/home/ubuntu/workspace/joy_camera_ctrl迁移/相机开发指南.pptx"
prs.save(OUT)
print("saved:", OUT, "slides:", len(prs.slides._sldIdLst))
