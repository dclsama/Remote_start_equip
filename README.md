# 远程开机装置

基于 ESP8266 + MG90S 舵机的网络遥控开机装置，通过局域网 HTTP 请求驱动舵机按压笔记本电源键。

## 硬件需求

- ESP8266 D1 Mini ×1
- MG90S 舵机 ×1
- 5V/2A USB 充电头 + MicroUSB 线 ×1
- 100μF~470μF 电解电容 ×1
- 母对母杜邦线 ×3
- 3D 打印支架（固定舵机于笔记本侧面）

## 接线

| MG90S | ESP8266 D1 Mini |
|-------|-----------------|
| 棕 GND | GND |
| 红 VCC | 5V |
| 橙 信号 | D2 (GPIO4) |

电容并联在 5V 和 GND 之间（长正短负）。详见 [hardware/wiring.md](hardware/wiring.md)。

## 固件烧录

1. 安装 [Arduino IDE](https://www.arduino.cc/en/software)
2. 在 Arduino IDE 中安装 ESP8266 开发板支持：
   - 文件 → 首选项 → 附加开发板管理器网址：`http://arduino.esp8266.com/stable/package_esp8266com_index.json`
   - 工具 → 开发板 → 开发板管理器 → 搜索 `esp8266` → 安装
3. 打开 `esp8266/power_button.ino`
4. 修改代码顶部 `WIFI_SSID` 和 `WIFI_PASSWORD` 为你的 WiFi 账号密码
5. 选择开发板：`LOLIN(WEMOS) D1 R2 & mini`
6. 编译并上传

## 角度校准

烧录后先不装到笔记本上，通过串口监视器（115200 波特率）确认 WiFi 已连接，然后：

1. 浏览器访问 `http://powerbutton.local/` → 看到控制页面
2. 访问 `http://powerbutton.local/press` → 观察舵机动作
3. 修改代码中 `REST_ANGLE` 和 `PRESS_ANGLE` 使舵机臂行程匹配电源键位置
4. 重新上传，再次测试直到确认行程合适

## 使用方式

### 浏览器

```
http://powerbutton.local/
```
点击页面按钮触发按压。

> 如果 `.local` 域名不生效，可改用 ESP8266 的实际 IP 地址（串口监视器启动时会打印）。

### 命令行 (curl)

```bash
# 按压
curl http://powerbutton.local/press

# 查看状态
curl http://powerbutton.local/status
```

### Python 脚本

```bash
# 按压
python client/press.py powerbutton.local

# 查看状态
python client/press.py powerbutton.local status

# 持续监控
python client/press.py powerbutton.local watch
```

## API 参考

| 路由 | 方法 | 说明 | 返回示例 |
|------|------|------|----------|
| `/` | GET | 控制网页 | HTML |
| `/press` | GET | 触发按压 | `{"success":true,"message":"Button pressed"}` |
| `/status` | GET | 查询状态 | `{"ready":true,"cooldown_remaining":0,"rssi":-45}` |

## 安全机制

- 两次按压间强制 5 秒冷却，防止误连按导致笔记本强制关机
- 按压完成后舵机立即归位并释放（detach），避免持续压在按键上
- 请求超时保护，不阻塞主循环

## 文件结构

```
Remote_start_equip/
├── esp8266/
│   └── power_button.ino   # ESP8266 固件
├── client/
│   └── press.py           # Python 控制客户端
├── hardware/
│   └── wiring.md          # 接线说明
└── README.md              # 本文件
```
