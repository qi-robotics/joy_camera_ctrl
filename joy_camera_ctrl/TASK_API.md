# 任务拍照接口文档

本文档定义 `joy_camera_ctrl` 程序接收外部平台（经由 SLAM 转发的 `platform_service`）任务拍照指令的 HTTP 接口。

程序收到请求后立即触发一次**可见光**拍照，并将图片上传至平台指定的媒体上传地址，
同时原样带回 `taskId` / `executionId` / `nodeId` 关联标识。

监听地址：`0.0.0.0:<http.port>`（`config.yaml` 中 `http.port`）。

---

## POST /api/task/take_photo

接收任务上下文并拍照。

### 请求

```
POST /api/task/take_photo
Content-Type: application/json
```

**请求体**

```json
{
  "platform_media_upload_url": "http://114.55.12.216:8001/api/media/upload",
  "platform_task_id": "wf_20260901_0004",
  "platform_execution_id": "exe_20260901_0012",
  "platform_node_id": "photo_1",
  "platform_upload_token": "可选，配置了 MEDIA_UPLOAD_TOKEN 时才下发"
}
```

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `platform_media_upload_url` | string | 是 | 媒体上传地址，拍照结果上传至该地址 |
| `platform_task_id` | string | 是 | 工作流任务 ID，上传时以 `taskId` 回传 |
| `platform_execution_id` | string | 是 | 执行实例 ID（全局唯一），上传时以 `executionId` 回传 |
| `platform_node_id` | string | 否 | 当前拍照节点 ID，上传时以 `nodeId` 回传 |
| `platform_upload_token` | string | 否 | 上传令牌，平台配置了 `MEDIA_UPLOAD_TOKEN` 时才下发 |

> 说明：程序**只解析**上述 `platform_` 系列字段。
> 请求体中其他字段（如 `savePath`、`prefix`、`base_url` 等）一律忽略，不参与处理。
> 图片统一保存到配置文件的 `photo_dir`，文件名前缀固定为 `vis`。

### 响应

HTTP 状态码恒为 `200`。

**成功**

```json
{
  "success": true,
  "task_id": "wf_20260901_0004",
  "execution_id": "exe_20260901_0012",
  "node_id": "photo_1"
}
```

**失败**

```json
{
  "success": false,
  "task_id": "wf_20260901_0004",
  "execution_id": "exe_20260901_0012",
  "node_id": "photo_1"
}
```

| 字段 | 说明 |
|------|------|
| `success` | 拍照是否成功，见下方「成败判定」 |
| `task_id` | 原样回填 `platform_task_id`，未传则为空字符串 |
| `execution_id` | 原样回填 `platform_execution_id`，未传则为空字符串 |
| `node_id` | 原样回填 `platform_node_id`，未传则为空字符串 |

### 成败判定

| `success` | 条件 |
|-----------|------|
| `true` | 可见光截帧成功：`ffmpeg` 执行完成且图片文件已生成 |
| `false` | 缺 `platform_task_id` / `platform_execution_id` / `platform_media_upload_url` |
| `false` | 可见光 RTSP 地址（`camera.rtsp_url`）未配置 |
| `false` | `ffmpeg` 截帧失败或图片文件未生成 |
| `false` | 保存目录不可写且回退 `photo_dir` 后仍无法创建 |

> 上传至 `platform_media_upload_url` 为异步执行，其成败**不影响** `success`，仅记录日志。

### 处理流程

1. 解析请求体，取 `platform_media_upload_url`、`platform_task_id`、`platform_execution_id`、`platform_node_id`、`platform_upload_token`。
2. 校验必填字段，缺失则直接返回 `success: false`。
3. 检查 `camera.rtsp_url` 是否配置，未配置则返回 `success: false`。
4. 调用 `ffmpeg` 从可见光 RTSP 流截帧（同步，需等待执行完成）：
   ```
   ffmpeg -rtsp_transport tcp -fflags nobuffer -skip_frame nokey \
     -i '<camera.rtsp_url>' -frames:v 1 -y '<图片路径>'
   ```
   - `gimbal.mount_mode` 为 `invert` / `reverse` 时追加 `-vf vflip` 做垂直翻转。
   - 图片保存至 `photo_dir/<YYYYMMDD>/vis_<YYYYMMDD>_<HHMMSS>_<毫秒>.jpg`。
   - 目录创建使用 `error_code` 重载，无权限时记录日志并回退，不会抛异常。
5. 截帧成功则异步上传图片，失败则返回 `success: false`。
6. 返回响应。

---

## 图片上传约定

截帧成功后，程序向 `platform_media_upload_url` 发起上传，字段遵循对接文档 3.1，仅携带必填与建议项：

```
POST <platform_media_upload_url>
Content-Type: multipart/form-data
X-Media-Token: <platform_upload_token>     # 仅当请求携带该字段时
```

| 表单字段 | 必填 | 来源 | 说明 |
|----------|------|------|------|
| `file` | 是 | — | 截图文件（`image/jpeg`） |
| `taskId` | 建议 | `platform_task_id` | 原样带回 |
| `executionId` | 建议 | `platform_execution_id` | 原样带回 |
| `nodeId` | 建议 | `platform_node_id` | 原样带回 |

> 说明：
> - 请求体使用 `platform_` + 下划线命名，上传表单使用**驼峰命名**（`taskId` / `executionId` / `nodeId`），
>   与平台接口一致。
> - 令牌通过请求头 `X-Media-Token` 携带，未配置 `platform_upload_token` 时不发送该头。
> - `deviceName`、`scene`、`autoRecognize` 等非必填项一律不传；识别由平台自动触发。

### curl 示例

```bash
curl -X POST http://<host>:8080/api/task/take_photo \
  -H "Content-Type: application/json" \
  -d '{
    "platform_media_upload_url": "http://114.55.12.216:8001/api/media/upload",
    "platform_task_id": "wf_20260901_0004",
    "platform_execution_id": "exe_20260901_0012",
    "platform_node_id": "photo_1"
  }'
```

带令牌：

```bash
curl -X POST http://<host>:8080/api/task/take_photo \
  -H "Content-Type: application/json" \
  -d '{
    "platform_media_upload_url": "http://114.55.12.216:8001/api/media/upload",
    "platform_task_id": "wf_20260901_0004",
    "platform_execution_id": "exe_20260901_0012",
    "platform_node_id": "photo_1",
    "platform_upload_token": "<TOKEN>"
  }'
```

### 实测响应示例

```json
{"success":true,"task_id":"wf_20260901_0004","execution_id":"exe_20260901_0012","node_id":"photo_1"}
```
