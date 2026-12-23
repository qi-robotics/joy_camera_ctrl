# 温度表图片回传服务 — SDK 对接文档

> **BaseURL:** `http://192.168.168.63:8080`
> **WiFi:** `dogdev`
> **Swagger:** `http://192.168.168.63:8080/docs`

---

## 统一响应格式

所有接口返回 JSON，结构固定为：

```json
{
  "status": 200,
  "data": { ... },
  "msg": "success"
}
```

| 字段 | 类型 | 说明 |
|------|------|------|
| status | int | 与 HTTP 状态码一致，200=成功，400=请求错误 |
| data | object / null | 成功时返回数据，失败时为 null |
| msg | string | 提示信息 |

---

## 1. 健康检查

```
GET /api/health
```

**响应**

```json
{
  "status": 200,
  "data": {
    "service": "thermometer-api",
    "timestamp": 1781576638.36
  },
  "msg": "success"
}
```

---

## 2. 上传图片

```
POST /api/upload
Content-Type: multipart/form-data
```

### 请求参数

| 参数 | 类型 | 必填 | 默认值 | 说明 |
|------|------|------|--------|------|
| file | file | **是** | - | 图片文件，支持 jpg / png / bmp |
| meter_type | string | 否 | auto | 表类型：`lcd` / `pointer` / `auto` |
| device_id | string | 否 | null | 设备标识 |
| remark | string | 否 | null | 备注信息 |

SDK 侧只需要传 `file` 即可，其他参数可不传。

### 成功响应

```json
{
  "status": 200,
  "data": {
    "task_id": "a1b2c3d4e5f6",
    "saved_path": "/home/ubuntu/ljh/thermometer-api/uploads/20260616/a1b2c3d4e5f6.jpg",
    "elapsed_seconds": 0.02
  },
  "msg": "图片已接收"
}
```

### 失败响应

格式不支持：
```json
{
  "status": 400,
  "data": null,
  "msg": "不支持的图片格式: .gif，支持: .jpg, .jpeg, .png, .bmp"
}
```

内容无效（扩展名对但不是真实图片）：
```json
{
  "status": 400,
  "data": null,
  "msg": "文件内容不是有效的图片，请检查"
}
```

文件过大：
```json
{
  "status": 400,
  "data": null,
  "msg": "文件过大: 15728640 bytes，上限 10485760 bytes"
}
```

### 响应字段说明

| 字段 | 类型 | 说明 |
|------|------|------|
| task_id | string | 本次上传任务 ID，可用于后续关联识别结果 |
| saved_path | string | 图片在服务端的存储路径 |
| elapsed_seconds | float | 处理耗时（秒） |

---

## 3. 调用示例

### cURL

```bash
curl -X POST http://192.168.168.63:8080/api/upload \
  -F "file=@photo.jpg"
```

### Python

```python
import requests

url = "http://192.168.168.63:8080/api/upload"

with open("photo.jpg", "rb") as f:
    resp = requests.post(url, files={"file": f})

result = resp.json()
if result["status"] == 200:
    print(f"上传成功, task_id: {result['data']['task_id']}")
else:
    print(f"失败: {result['msg']}")
```

### JavaScript / Node.js

```javascript
const formData = new FormData();
formData.append("file", fileBlob, "photo.jpg");

const resp = await fetch("http://192.168.168.63:8080/api/upload", {
  method: "POST",
  body: formData,
});
const result = await resp.json();
if (result.status === 200) {
  console.log(`task_id: ${result.data.task_id}`);
}
```

---

## 4. 注意事项

1. 图片大小上限 10MB，超出返回 400
2. 只需要传图片，其他参数均可不传
3. 连接 WiFi `dogdev` 后访问 BaseURL
4. 接口只负责接收存储图片，识别由后台异步处理
