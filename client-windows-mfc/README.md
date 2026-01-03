# Windows + MFC 客户端（TCP 群聊 + 图片收发）

本目录提供一套 **“可拷入 MFC 工程”** 的客户端代码：

- 协议与服务器端完全一致：固定 12 字节头 + payload 长度，解决粘包/拆包
- 支持：登录（昵称）、发送文字、发送图片、接收并显示图片
- 网络线程：后台 `recv` 线程解析帧，通过 `PostMessage` 安全通知 UI 更新

> 提示：这里不直接提交完整 `.vcxproj/.sln/.rc`，是为了方便你在自己机器上用 VS 新建 MFC 工程后按步骤拷入即可（更符合实验环境差异）。

## 1. 准备：新建 MFC 对话框工程

在 Visual Studio（建议 2019/2022）：

- 新建项目 → **MFC App** → 选择 **Dialog based**
- 字符集建议：**Unicode**
- C++ 标准：C++17（默认即可）

## 2. 拷入代码文件

把 `client-windows-mfc/src/` 下的文件加入你的工程（Add → Existing Item）：

- `DnetClient.h/.cpp`
- `DnetProtocol.h`
- `Utf8Util.h`
- `ChatMessages.h`

## 3. UI 控件（推荐最小集合）

在对话框上拖控件并设置 ID（名字可不同，但你需要在代码里对应修改）：

- 服务器 IP 输入框：`IDC_EDIT_HOST`
- 端口输入框：`IDC_EDIT_PORT`
- 昵称输入框：`IDC_EDIT_NICK`
- “连接/断开”按钮：`IDC_BTN_CONNECT`
- 聊天记录（多行 Edit 或 ListBox 均可）：`IDC_EDIT_LOG`
- 文本输入框：`IDC_EDIT_INPUT`
- “发送文字”按钮：`IDC_BTN_SEND`
- “发送图片”按钮：`IDC_BTN_SEND_IMAGE`
- 图片显示 Static（Picture Control）：`IDC_STATIC_IMAGE`

## 4. 在对话框类里接入网络客户端

### 4.1 添加成员变量

在你的对话框类（例如 `CYourDlg`）中加入：

- `dnet::DnetClient m_client;`
- `CImage m_lastImage;`（用于显示）

并在 `OnInitDialog()` 里：

- `m_client.SetNotifyHwnd(m_hWnd);`

### 4.2 处理自定义消息（UI 线程安全更新）

`DnetClient` 会发两类消息：

- `WM_DNET_TEXT`：携带 `std::wstring*`（需要你 delete）
- `WM_DNET_IMAGE`：携带 `dnet::ImageEvent*`（需要你 delete）

你需要在对话框 `BEGIN_MESSAGE_MAP` 中添加：

- `ON_MESSAGE(WM_DNET_TEXT, &CYourDlg::OnDnetText)`
- `ON_MESSAGE(WM_DNET_IMAGE, &CYourDlg::OnDnetImage)`

并实现对应函数，更新聊天记录/显示图片。

你可以直接参考 `client-windows-mfc/src/MfcIntegrationSnippets.md` 的完整代码片段。

## 5. 运行演示

1. openEuler 上启动服务器：

```bash
./build/dnet_server --host 0.0.0.0 --port 9000
```

2. Windows 上启动两个客户端窗口（A/B）：

- 填服务器 IP、端口、昵称
- 连接后会自动发送 LOGIN
- A 发文字 → B 收到
- A 发图片 → B 收到并显示（同时保存到临时目录）

## 6. 注意事项

- 目前服务器按实验要求：**群聊广播转发给“其他”在线客户端**（不回显给发送者）
- 图片建议先用较小文件（例如 1~5MB），演示稳定


