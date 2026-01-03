# openEuler 服务器端（TCP 群聊 + 图片转发）

## 1. 功能

- 多客户端 TCP 连接
- 客户端登录（昵称）
- **群聊广播转发**：任意客户端发文本，服务器转发给所有其他在线客户端
- **图片文件转发**：客户端发图片（二进制），服务器转发给所有其他在线客户端

## 2. 环境与依赖

- openEuler（20.03/22.03/24.xx 均可）
- `gcc-c++` / `cmake` / `make`

安装（root 或 sudo）：

```bash
sudo dnf install -y gcc-c++ cmake make
```

## 3. 编译

```bash
cd server-openEuler
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

产物：`build/dnet_server`

也可以用脚本一键编译（推荐）：

```bash
chmod +x build.sh
./build.sh
```

## 4. 运行

默认监听 `0.0.0.0:9000`：

```bash
./build/dnet_server --host 0.0.0.0 --port 9000
```

也可以用脚本一键运行：

```bash
chmod +x run.sh
./run.sh 0.0.0.0 9000
```

可选参数：

- `--host <ip>`：绑定地址（建议 `0.0.0.0`）
- `--port <port>`：端口（例如 `9000`）

## 5. 防火墙（如需）

若启用防火墙，需要放行端口（以 9000 为例）：

```bash
sudo firewall-cmd --permanent --add-port=9000/tcp
sudo firewall-cmd --reload
```

## 6. 演示建议

- 服务器 openEuler：运行 `dnet_server`
- Windows 客户端 A/B/C：分别填写服务器 IP、端口、昵称，连接后互发文字与图片

## 7. 协议简述（严谨：解决粘包/拆包）

TCP 是字节流，必须做**消息边界**。本项目使用固定头 + payload 长度的 framing：

- Header（12 字节）：
  - magic：`'D''N''E''T'`
  - version：1
  - type：消息类型（LOGIN/TEXT/IMAGE/NOTICE）
  - reserved：0
  - payload_len：payload 长度（网络字节序）
- payload：按类型的二进制结构（长度前缀 + UTF-8 字符串 + 文件字节）

这样可稳定处理粘包/拆包与大文件传输。


