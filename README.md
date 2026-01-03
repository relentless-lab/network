# 实验二：TCP 套接字群聊（服务器 openEuler + 客户端 Windows/MFC）

本仓库提供一套**可演示、可扩展**的点对点/群聊基础实现：

- **服务器端**：运行在 openEuler 上，C++17 + POSIX Socket，支持多客户端连接、**群聊广播转发**、**图片文件转发**。
- **客户端**：Windows + MFC（对话框程序），C++，支持连接/断开、发送文本、选择并发送图片、接收并展示图片。

目录：

- `server-openEuler/`：服务器代码与部署说明
- `client-windows-mfc/`：MFC 客户端“可拷入工程”的代码与从 0 搭建步骤

建议流程：

1. 先按 `server-openEuler/README.md` 在 openEuler 上编译运行服务器
2. 再按 `client-windows-mfc/README.md` 在 Windows 上创建 MFC 工程并拷入代码运行


