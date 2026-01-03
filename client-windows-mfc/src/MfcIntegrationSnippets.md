# MFC 对话框接入示例（代码片段）

下面以对话框类 `CChatDlg` 为例说明如何接入 `dnet::DnetClient`。

## 1) 头文件中添加成员与消息处理函数声明

```cpp
#include "DnetClient.h"
#include <atlimage.h>  // CImage

class CChatDlg : public CDialogEx {
  // ...
  dnet::DnetClient m_client;
  CImage m_lastImage;

  afx_msg LRESULT OnDnetText(WPARAM, LPARAM lParam);
  afx_msg LRESULT OnDnetImage(WPARAM, LPARAM lParam);
};
```

## 2) OnInitDialog() 设置通知窗口句柄

```cpp
BOOL CChatDlg::OnInitDialog() {
  CDialogEx::OnInitDialog();
  m_client.SetNotifyHwnd(m_hWnd);
  return TRUE;
}
```

## 3) MessageMap 添加自定义消息

```cpp
#include "ChatMessages.h"

BEGIN_MESSAGE_MAP(CChatDlg, CDialogEx)
  ON_MESSAGE(WM_DNET_TEXT, &CChatDlg::OnDnetText)
  ON_MESSAGE(WM_DNET_IMAGE, &CChatDlg::OnDnetImage)
END_MESSAGE_MAP()
```

## 4) UI 线程更新聊天记录/图片显示

```cpp
LRESULT CChatDlg::OnDnetText(WPARAM, LPARAM lParam) {
  std::unique_ptr<std::wstring> line(reinterpret_cast<std::wstring*>(lParam));

  // 示例：把 line 追加到多行 Edit（IDC_EDIT_LOG）
  CString cur, add(line->c_str());
  GetDlgItemText(IDC_EDIT_LOG, cur);
  cur += add + L"\r\n";
  SetDlgItemText(IDC_EDIT_LOG, cur);
  return 0;
}

LRESULT CChatDlg::OnDnetImage(WPARAM, LPARAM lParam) {
  std::unique_ptr<dnet::ImageEvent> ev(reinterpret_cast<dnet::ImageEvent*>(lParam));

  // 示例：日志提示
  CString tip;
  tip.Format(L"[图片] %s -> %s", ev->from.c_str(), ev->saved_path.c_str());
  // 你也可以复用 OnDnetText 的追加逻辑

  // 用 CImage 加载并显示到 Picture Control（IDC_STATIC_IMAGE）
  if (!ev->saved_path.empty()) {
    m_lastImage.Destroy();
    if (SUCCEEDED(m_lastImage.Load(ev->saved_path.c_str()))) {
      CStatic* pic = (CStatic*)GetDlgItem(IDC_STATIC_IMAGE);
      if (pic) pic->SetBitmap((HBITMAP)m_lastImage.Detach());
    }
  }
  return 0;
}
```

## 5) 连接/发送按钮点击逻辑（示例）

```cpp
void CChatDlg::OnBnClickedConnect() {
  CString hostS, portS, nickS;
  GetDlgItemText(IDC_EDIT_HOST, hostS);
  GetDlgItemText(IDC_EDIT_PORT, portS);
  GetDlgItemText(IDC_EDIT_NICK, nickS);

  std::string host = dnet::wide_to_utf8((LPCWSTR)hostS);
  int port = _wtoi(portS);
  std::string nick = dnet::wide_to_utf8((LPCWSTR)nickS);

  if (m_client.Connect(host, (uint16_t)port)) {
    m_client.SendLoginUtf8(nick);
  }
}

void CChatDlg::OnBnClickedSend() {
  CString textS;
  GetDlgItemText(IDC_EDIT_INPUT, textS);
  m_client.SendTextUtf8(dnet::wide_to_utf8((LPCWSTR)textS));
}

void CChatDlg::OnBnClickedSendImage() {
  CFileDialog dlg(TRUE, NULL, NULL, OFN_FILEMUSTEXIST, L"Images|*.png;*.jpg;*.jpeg;*.bmp;*.gif|All|*.*||");
  if (dlg.DoModal() == IDOK) {
    m_client.SendImageFile(dlg.GetPathName().GetString());
  }
}
```


