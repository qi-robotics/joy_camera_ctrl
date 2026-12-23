# -*- coding: utf-8 -*-
"""生成 joy_camera_ctrl 项目讲解 PPT (.pptx) — 含云卓通信协议页"""
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

BG_DARK = RGBColor(0x1A,0x1A,0x2E); RED = RGBColor(0xE9,0x45,0x60)
BLUE = RGBColor(0x0F,0x34,0x60); LIGHT = RGBColor(0xEE,0xEE,0xEE)
GREY = RGBColor(0xAA,0xAA,0xAA); CYAN = RGBColor(0x66,0xCC,0xFF)
WHITE = RGBColor(0xFF,0xFF,0xFF)

prs = Presentation()
prs.slide_width = Inches(13.333); prs.slide_height = Inches(7.5)
BLANK = prs.slide_layouts[6]

def set_bg(s,c): s.background.fill.solid(); s.background.fill.fore_color.rgb=c
def box(s,l,t,w,h): return s.shapes.add_textbox(Inches(l),Inches(t),Inches(w),Inches(h))
def fill_rect(s,l,t,w,h,c,line=None):
    sp=s.shapes.add_shape(MSO_SHAPE.RECTANGLE,Inches(l),Inches(t),Inches(w),Inches(h))
    sp.fill.solid(); sp.fill.fore_color.rgb=c
    if line is None: sp.line.fill.background()
    else: sp.line.color.rgb=line
    sp.shadow.inherit=False; return sp
def add_text(s,l,t,w,h,lines,align=PP_ALIGN.LEFT,anchor=MSO_ANCHOR.TOP):
    tb=box(s,l,t,w,h); tf=tb.text_frame; tf.word_wrap=True; tf.vertical_anchor=anchor
    first=True
    for text,size,color,bold in lines:
        p=tf.paragraphs[0] if first else tf.add_paragraph(); first=False
        p.alignment=align; p.space_after=Pt(6)
        r=p.add_run(); r.text=text; r.font.size=Pt(size); r.font.color.rgb=color; r.font.bold=bold; r.font.name="Microsoft YaHei"
    return tb
def title_bar(s,num,title):
    fill_rect(s,0,0,0.18,7.5,RED)
    add_text(s,0.5,0.45,1.2,0.6,[(num,22,RED,True)])
    add_text(s,0.5,0.45,12.5,0.9,[(title,36,WHITE,True)],anchor=MSO_ANCHOR.MIDDLE)
    ln=s.shapes.add_connector(2,Inches(0.5),Inches(1.45),Inches(12.8),Inches(1.45))
    ln.line.color.rgb=RGBColor(0x44,0x44,0x66); ln.line.width=Pt(1)
def footer(s):
    add_text(s,9.5,7.0,3.8,0.4,[("joy_camera_ctrl 项目讲解",12,GREY,False)],align=PP_ALIGN.RIGHT)
def bullets(s,l,t,w,h,items,size=19,color=LIGHT):
    tb=box(s,l,t,w,h); tf=tb.text_frame; tf.word_wrap=True; first=True
    for it in items:
        lvl=0; txt=it
        if isinstance(it,tuple): txt,lvl=it
        p=tf.paragraphs[0] if first else tf.add_paragraph(); first=False
        p.level=lvl; p.space_after=Pt(7)
        r=p.add_run(); r.text=("•  " if lvl==0 else "–  ")+txt
        r.font.size=Pt(size if lvl==0 else size-2)
        r.font.color.rgb=color if lvl==0 else RGBColor(0xCC,0xCC,0xCC); r.font.name="Microsoft YaHei"
def card(s,l,t,w,h,title,items,bsize=19):
    fill_rect(s,l,t,w,h,RGBColor(0xFF,0xFF,0xFF),line=RGBColor(0x33,0x33,0x55))
    fill_rect(s,l,t,w,0.6,RGBColor(0x16,0x21,0x3E))
    add_text(s,l+0.25,t+0.08,w-0.4,0.5,[(title,20,RED,True)])
    bullets(s,l+0.25,t+0.7,w-0.5,h-0.8,items,size=bsize)
def code_box(s,l,t,w,h,code,size=12):
    fill_rect(s,l,t,w,h,RGBColor(0x10,0x10,0x1A),line=RGBColor(0x33,0x33,0x55))
    tb=box(s,l+0.15,t+0.12,w-0.3,h-0.2); tf=tb.text_frame; tf.word_wrap=True
    first=True
    for line in code.split("\n"):
        p=tf.paragraphs[0] if first else tf.add_paragraph(); first=False
        p.space_after=Pt(1); p.space_before=Pt(1)
        r=p.add_run(); r.text=line if line else " "
        r.font.size=Pt(size); r.font.color.rgb=RGBColor(0x9E,0xFF,0xB0); r.font.name="Consolas"
    return tb
def table_slide(s,l,t,w,h,headers,rows,col_w,fsize=14):
    tbl=s.shapes.add_table(len(rows)+1,len(headers),Inches(l),Inches(t),Inches(w),Inches(h)).table
    for i,cw in enumerate(col_w): tbl.columns[i].width=Inches(cw)
    for ci,htext in enumerate(headers):
        c=tbl.cell(0,ci); c.text=htext; c.fill.solid(); c.fill.fore_color.rgb=RED
        r=c.text_frame.paragraphs[0].runs[0]; r.font.size=Pt(fsize); r.font.bold=True; r.font.color.rgb=WHITE; r.font.name="Microsoft YaHei"
        c.text_frame.paragraphs[0].alignment=PP_ALIGN.CENTER
    for ri,row in enumerate(rows):
        for ci,val in enumerate(row):
            c=tbl.cell(ri+1,ci); c.text=val; c.fill.solid()
            c.fill.fore_color.rgb=RGBColor(0x22,0x22,0x3E) if ri%2 else RGBColor(0x18,0x18,0x30)
            r=c.text_frame.paragraphs[0].runs[0]; r.font.size=Pt(fsize); r.font.color.rgb=LIGHT; r.font.name="Microsoft YaHei"
            c.text_frame.paragraphs[0].alignment=PP_ALIGN.CENTER if ci==0 else PP_ALIGN.LEFT

# 1 封面
s=prs.slides.add_slide(BLANK); set_bg(s,BLUE)
fill_rect(s,0,3.0,13.333,0.06,RED)
add_text(s,0,2.0,13.333,1.0,[("joy_camera_ctrl",60,RED,True)],align=PP_ALIGN.CENTER)
add_text(s,0,3.2,13.333,0.7,[("手柄控制云台相机系统",30,LIGHT,False)],align=PP_ALIGN.CENTER)
add_text(s,0,4.6,13.333,1.2,[("基于 DDS 订阅 · UDP 控制 · HTTP API 的云台相机控制器",18,GREY,False),
    ("讲解对象：学生 / 课程演示    项目路径：~/workspace/joy_camera_ctrl",16,GREY,False)],align=PP_ALIGN.CENTER)

# 2 大纲
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"00","本次讲解大纲")
card(s,0.6,1.8,5.9,2.4,"一、项目是什么",["系统定位与功能","整体架构"])
card(s,6.8,1.8,5.9,2.4,"二、核心组件",["控制器 / UDP / HTTP","多线程模型"])
card(s,0.6,4.4,5.9,2.4,"二·补、云卓通信协议",["UDP:5000 文本帧","帧结构 / 校验 / 常用命令"])
card(s,6.8,4.4,5.9,2.4,"三、工程与部署",["数据流 / 依赖","编译 / 部署 / 自启"])
footer(s)

# 3 项目是什么
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"01","项目是什么")
fill_rect(s,0.6,1.7,12.1,1.1,BLUE)
add_text(s,0.85,1.85,11.6,0.9,[("一句话定位：订阅手柄发来的 DDS 消息，转换成云卓云台相机的 UDP 控制命令，并提供 HTTP 接口供外部调用。",20,CYAN,True)],anchor=MSO_ANCHOR.MIDDLE)
card(s,0.6,3.0,5.9,3.6,"它能做什么",["接收远端手柄的摇杆 / 按键","控制云台俯仰、航向、变焦","可见光 / 热成像拍照","提供 REST API 供 UI 调用","图片上传、推流、姿态上报"])
card(s,6.8,3.0,5.9,3.6,"设计要点",["本机只做 接收+控制，手柄在另一台机器发布","通信三层：DDS(输入)→UDP(设备)→HTTP(对外)","跨机靠 DDS domain_id 对齐","配置文件驱动，几乎无硬编码"])
footer(s)

# 4 整体架构
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"01","整体架构")
def fb(l,t,w,h,title,body):
    fill_rect(s,l,t,w,h,RGBColor(0x16,0x21,0x3E)); add_text(s,l,t+0.1,w,0.5,[(title,17,RED,True)],align=PP_ALIGN.CENTER)
    add_text(s,l+0.1,t+0.55,w-0.2,h-0.6,[(body,15,LIGHT,False)],align=PP_ALIGN.CENTER)
def ar(l,t):
    a=s.shapes.add_shape(1,Inches(l),Inches(t),Inches(0.5),Inches(0.4)); a.fill.solid(); a.fill.fore_color.rgb=RED; a.line.fill.background(); a.shadow.inherit=False
fb(0.6,1.9,2.6,1.3,"手柄(机器B)","摇杆 / 按键"); ar(3.3,2.35)
fb(3.9,1.9,4.0,1.3,"joy_camera_ctrl(枢纽)","DDS订阅→UDP控制\nHTTP对外服务"); ar(8.0,2.35)
fb(8.6,1.9,4.1,1.3,"云台相机","RTSP流 / UDP命令\n拍照 / 变焦")
add_text(s,0.6,3.4,12.1,1.0,[("跨机通信：手柄通过 DDS（domain 50, topic rt/joy）发到本机；本机解析后封装云卓协议，经 UDP :5000 发给相机；",17,LIGHT,False),
    ("对外：HTTP :8080 供 Qt5 UI / 外部客户端调用；RTSP 流经 ffmpeg 截帧后上传 / 推流。",17,LIGHT,False)])
fill_rect(s,0.6,4.7,12.1,1.6,RGBColor(0xFF,0xFF,0xFF))
add_text(s,0.85,4.85,11.6,1.4,[("关键角色：本程序是枢纽 —— 左手接手柄 (DDS)，右手控相机 (UDP)，对外开 API (HTTP)。",18,RED,True),
    ("配置驱动：相机 IP、端口、推流地址等全部写在 config.yaml，改环境无需改代码。",16,RGBColor(0x33,0x33,0x33),False)])
footer(s)

# 5 核心组件
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"02","核心组件（代码结构）")
card(s,0.6,1.7,5.9,1.9,"joy_camera_controller.h",["核心控制器(~1000行)","DDS订阅/HTTP服务/云台控制/拍照调度"])
card(s,6.8,1.7,5.9,1.9,"yunzhuo_protocol.h",["云卓协议封装","帧头/地址/数据/校验，PTZ控制、速度命令"])
card(s,0.6,3.8,5.9,1.9,"camera_udp_client.h",["UDP通信","自动绑网卡、接收线程解析GAC姿态响应"])
card(s,6.8,3.8,5.9,1.9,"httplib.h / idl/",["cpp-httplib 提供HTTP服务","idl 定义 Joy/Header/Time 消息"])
fill_rect(s,0.6,5.9,12.1,0.9,BLUE)
add_text(s,0.85,6.0,11.6,0.7,[("入口：src/main.cpp 解析 --config → 加载 config.yaml → 启动控制器；cyclonedds.xml 管 DDS 网络。",17,LIGHT,False)],anchor=MSO_ANCHOR.MIDDLE)
footer(s)

# 6 通信协议
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"02+","云卓云台相机通信协议")
fill_rect(s,0.6,1.7,12.1,1.0,BLUE)
add_text(s,0.85,1.82,11.6,0.9,[("UDP :5000 文本帧；本项目实现见 include/yunzhuo_protocol.h（V1.1.6）",18,CYAN,True)],anchor=MSO_ANCHOR.MIDDLE)
card(s,0.6,2.9,5.9,2.0,"帧结构",["帧头(3: #TP/#tp)","地址(2) 长度(1) 控制(1: r/w)","标识(3) + Data + 校验(2)"])
card(s,6.8,2.9,5.9,2.0,"校验算法",["帧头到校验前所有字节累加","结果 & 0xFF → ASCII HEX","高位在前，2 字符"])
add_text(s,0.6,5.1,12.1,0.4,[("本项目常用命令（地址 U→G 云台 / U→D 系统）",18,RED,True)])
table_slide(s,0.6,5.5,12.1,1.6,["功能","命令帧","代码"],
    [["航向速度","#TPUG2wGSY X0X1 RR","gimbalYawSpeed()"],
     ["俯仰速度","#TPUG2wGSP X0X1 RR","gimbalPitchSpeed()"],
     ["拍照","#TPUD2wCAP01 XX","takePhoto()"],
     ["回中","#TPUG2wPTZ05 XX","PTZ::CENTER"]],
    [3.0,5.0,4.1],fsize=14)
footer(s)

# 7 多线程模型
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"02","多线程模型")
card(s,0.6,1.7,5.9,3.0,"常驻线程（启动时创建）",["主线程：每10ms读取 DDS Joy","HTTP Server线程：监听 :8080","UDP接收线程：解析姿态GAC响应"])
card(s,6.8,1.7,5.9,3.0,"临时线程（detach按需）",["拍照线程：ffmpeg截帧","图像上传线程 → :8111","通知线程 → :9001","报告线程 → :8001","姿态上传线程 → :9000"])
fill_rect(s,0.6,5.0,12.1,1.4,RGBColor(0xFF,0xFF,0xFF))
add_text(s,0.85,5.15,11.6,1.2,[("设计思想：耗时操作（截帧、网络上传）全部异步 detach，主循环不被阻塞，保证手柄响应实时性。",18,RED,True),
    ("代价：detach 线程无法 join，需注意资源与日志竞争。",15,RGBColor(0x33,0x33,0x33),False)])
footer(s)

# 8 手柄控制流
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"03","手柄控制数据流")
fill_rect(s,0.6,1.7,12.1,1.2,BLUE)
add_text(s,0.85,1.85,11.6,1.0,[("DDS Reader 每10ms take() Joy → processJoy() 死区处理+速度缩放 → 按键映射 → 协议封装 → UDP发送 → 云台",18,LIGHT,True)],anchor=MSO_ANCHOR.MIDDLE)
table_slide(s,0.6,3.2,12.1,2.6,["按键","功能","按键","功能"],
    [["D-Pad ↑↓","俯仰速度","A","可见光拍照+位姿上报"],
     ["D-Pad ←→","航向速度","Y","热成像拍照"],
     ["LB / RB","变焦 − / +","B","云台回中"]],
    [3.0,3.1,3.0,3.0],fsize=16)
footer(s)

# 9 拍照流程
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"03","拍照与上传流程")
fill_rect(s,0.6,1.7,12.1,2.4,BLUE)
add_text(s,0.85,1.85,11.6,2.2,[
    ("A / Y 键 或 POST /gimbal/capture",18,CYAN,True),
    ("↓",16,LIGHT,False),
    ("ffmpeg 从 RTSP 截一帧（倒装自动 vflip）",18,LIGHT,False),
    ("↓",16,LIGHT,False),
    ("截帧成功 → 并发：通知(:9001) + 上传(:8111) + 报告(:8001)",18,LIGHT,False),
    ("↓",16,LIGHT,False),
    ("图片存 photos/YYYYMMDD/，HTTP 可访问 /files/capture/*",18,LIGHT,False)])
fill_rect(s,0.6,4.3,12.1,1.8,RGBColor(0xFF,0xFF,0xFF))
add_text(s,0.85,4.45,11.6,1.6,[("⚠ 注意：ffmpeg 是外部依赖，必须在目标机安装，否则拍照返回 500。",18,RED,True),
    ("系统库统一由 install_sys_libs.sh 安装（含 ffmpeg）；目标机若共存 ROS2，需通过 LD_LIBRARY_PATH 规避旧版 CycloneDDS 库冲突。",15,RGBColor(0x33,0x33,0x33),False)])
footer(s)

# 10 HTTP API
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"03","HTTP API 一览")
table_slide(s,0.6,1.8,8.5,3.4,["端点","方法","说明"],
    [["/gimbal/move","POST","云台姿态控制 (yaw/pitch)"],
     ["/gimbal/center","POST","云台回中"],
     ["/gimbal/capture","POST","拍照 (visible/infrared)"],
     ["/gimbal/pose","GET","获取当前位姿"],
     ["/files/capture/*","GET","访问拍照图片"]],
    [3.4,1.5,3.6],fsize=15)
fill_rect(s,9.4,1.8,3.3,3.4,RGBColor(0x16,0x21,0x3E))
add_text(s,9.6,2.0,2.9,3.1,[("示例",18,RED,True),("curl -X POST :8080/gimbal/capture -d '{\"camera_type\":\"visible\"}'",14,CYAN,False)])
footer(s)

# 11 依赖与环境
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"04","依赖与环境")
card(s,0.6,1.7,5.9,2.9,"C++ 依赖",["CycloneDDS 0.10.5 (DDS通信)","CycloneDDS-CXX (C++封装)","yaml-cpp (配置解析)","cpp-httplib (HTTP服务)","pthread"])
card(s,6.8,1.7,5.9,2.9,"外部工具 / 服务",["ffmpeg (RTSP截帧, 必装)","ZLMediaKit (RTMP推流, 可选)","相机 RTSP 流","手柄发布器 (另一台机器)"])
fill_rect(s,0.6,4.8,12.1,1.6,RGBColor(0xFF,0xFF,0xFF))
add_text(s,0.85,4.95,11.6,1.4,[("库部署约定：第三方库归位到 $HOME/Programs/cyclonedds 与 cyclonedds-cxx；运行时动态库放 lib/，由 LD_LIBRARY_PATH 加载。",16,RGBColor(0x33,0x33,0x33),True),
    ("系统库统一由 install_sys_libs.sh 安装（含 ffmpeg）。",16,RED,True)])
footer(s)

# 12 编译与部署
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"04","编译与部署")
card(s,0.6,1.7,5.9,2.7,"开发 / 手动运行",["bash build.sh 编译","./start_all.sh 启动","./stop_all.sh 停止"])
card(s,6.8,1.7,5.9,2.7,"迁移包部署（推荐）",["bash install_sys_libs.sh 装系统库","bash deploy.sh 归位依赖","systemctl --user enable --now joy-camera-ctrl"])
fill_rect(s,0.6,4.6,12.1,1.8,RGBColor(0x16,0x21,0x3E))
add_text(s,0.85,4.75,11.6,1.6,[("systemd 自启：服务文件用 %h 表示家目录（如 %h/workspace/joy_camera_ctrl），开机自启、崩溃自动重启 (Restart=always)，无需按用户名改路径。",17,LIGHT,True),
    ("（注：%h/%u 等是 systemd 占位符，启动时被自动替换为家目录/用户名。）",14,GREY,False)])
footer(s)

# 13 跑起来 · 第一步：安装运行环境
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"04","怎么把它跑起来 · 第一步：安装运行环境")
add_text(s,0.6,1.6,12.1,0.5,[("项目里自带一键安装脚本 build_on_target.sh，把下面内容保存成脚本直接运行即可装齐所有依赖。",18,CYAN,True)])
INSTALL_SCRIPT = (
"#!/bin/bash\n"
"set -euo pipefail\n"
"\n"
"echo \"=== 安装系统依赖 ===\"\n"
"sudo apt update\n"
"sudo apt install -y cmake g++ make libyaml-cpp-dev\n"
"sudo apt install -y ffmpeg git          # ffmpeg:RTSP截帧必装\n"
"\n"
"echo \"=== 检查 CycloneDDS ===\"\n"
"CYCLONE_DIR=\"\"; CYCLONE_CXX_DIR=\"\"\n"
"if [ -d \"/home/user/Programs/cyclonedds\" ]; then\n"
"    CYCLONE_DIR=\"/home/user/Programs/cyclonedds\"\n"
"    CYCLONE_CXX_DIR=\"/home/user/Programs/cyclonedds-cxx\"\n"
"elif [ -d \"/opt/cyclonedds\" ]; then\n"
"    CYCLONE_DIR=\"/opt/cyclonedds\"\n"
"    CYCLONE_CXX_DIR=\"/opt/cyclonedds-cxx\"\n"
"fi\n"
"\n"
"if [ -z \"$CYCLONE_DIR\" ] || [ ! -d \"$CYCLONE_DIR/include\" ]; then\n"
"    echo \"未找到 CycloneDDS, 开始编译安装 0.10.5 ...\"\n"
"    git clone -b 0.10.5 https://github.com/eclipse-cyclonedds/cyclonedds.git /tmp/cyclonedds\n"
"    cd /tmp/cyclonedds && mkdir build && cd build\n"
"    cmake -DCMAKE_INSTALL_PREFIX=/home/user/Programs/cyclonedds ..\n"
"    make -j$(nproc) && make install\n"
"    git clone -b 0.10.5 https://github.com/eclipse-cyclonedds/cyclonedds-cxx.git /tmp/cyclonedds-cxx\n"
"    cd /tmp/cyclonedds-cxx && mkdir build && cd build\n"
"    cmake -DCMAKE_INSTALL_PREFIX=/home/user/Programs/cyclonedds-cxx -DCycloneDDS_DIR=/home/user/Programs/cyclonedds ..\n"
"    make -j$(nproc) && make install\n"
"    echo \"CycloneDDS 编译安装完成!\"\n"
"fi\n"
"\n"
"echo \"运行环境安装完成: $CYCLONE_DIR\"\n"
)
code_box(s,0.6,2.2,12.1,4.3,INSTALL_SCRIPT,size=12)
add_text(s,0.6,6.7,12.1,0.4,[("说明：系统编译工具 + ffmpeg 走 apt；CycloneDDS 0.10.5 优先找已装目录，没有则自动编译安装到 ~/Programs。",14,GREY,False)])
footer(s)

# 14 跑起来 · 第二步：编译程序
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"04","怎么把它跑起来 · 第二步：编译程序")
add_text(s,0.6,1.6,12.1,0.5,[("依赖装好后，一条命令编译（build.sh 已帮你设好 LD_LIBRARY_PATH，避免与 ROS2 旧版库冲突）。",18,CYAN,True)])
BUILD_SCRIPT = (
"# 方式一：用脚本（推荐）\n"
"bash build.sh\n"
"\n"
"# 方式二：手动编译\n"
"export LD_LIBRARY_PATH=\"$HOME/Programs/cyclonedds/lib:$HOME/Programs/cyclonedds-cxx/lib:${LD_LIBRARY_PATH:-}\"\n"
"mkdir -p build && cd build\n"
"cmake ..\n"
"make -j$(nproc)\n"
"\n"
"# 编译产物\n"
"./build/joy_camera_ctrl      # 主程序\n"
)
code_box(s,0.6,2.2,12.1,3.6,BUILD_SCRIPT,size=13)
add_text(s,0.6,6.0,12.1,0.8,[("提示：CMake 会自动调用 idlc 生成 DDS 消息代码；若提示找不到 ddsc/idlc，先确认 CycloneDDS 已装好。",15,GREY,False),
    ("编译完成后执行: ./build/joy_camera_ctrl --config config.yaml 即可运行（下一步讲启动/停止统一管理）。",15,LIGHT,False)])
footer(s)

# 15 跑起来 · 第三步：启动 / 停止程序
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"04","怎么把它跑起来 · 第三步：启动 / 停止程序")
add_text(s,0.6,1.6,12.1,0.5,[("用 start_all.sh / stop_all.sh 统一管理进程，停止用对应的停止命令即可。",18,CYAN,True)])
RUN_SCRIPT = (
"# 启动（后台运行, 记录 PID 到 .pids/）\n"
"./start_all.sh\n"
"\n"
"# 停止（按 PID 优雅退出, 残留进程自动清理）\n"
"./stop_all.sh\n"
"\n"
"# 也可直接前台运行看日志\n"
"./build/joy_camera_ctrl --config config.yaml\n"
"\n"
"# 进阶：开机自启（systemd --user）\n"
"systemctl --user enable --now joy-camera-ctrl\n"
)
code_box(s,0.6,2.2,12.1,4.0,RUN_SCRIPT,size=13)
add_text(s,0.6,6.3,12.1,0.6,[("相机的 IP、端口、DDS domain_id 等都写在 config.yaml，换环境改文件即可，不用改程序。",15,LIGHT,True)])
footer(s)

# 16 小结
s=prs.slides.add_slide(BLANK); set_bg(s,BG_DARK)
title_bar(s,"05","小结与扩展思考")
card(s,0.6,1.7,5.9,3.2,"核心收获",["一个程序串起 DDS/UDP/HTTP 三种通信范式","配置驱动 + 多线程异步，保证实时性与扩展性","部署分层：系统库、第三方库、项目、服务各归其位"])
card(s,6.8,1.7,5.9,3.2,"可思考 / 可改进",["手柄与控制器同机时如何简化？","拍照能否换硬解码 / GPU？","多处 HTTP 上报如何做失败重试与队列？","CycloneDDS 与 ROS2 共存如何规避库冲突？"])
footer(s)

prs.save("/home/ubuntu/workspace/joy_camera_ctrl/文档/项目讲解.pptx")
print("saved 文档/项目讲解.pptx, slides:", len(prs.slides._sldIdLst))
