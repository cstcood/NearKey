# NearKey · 近钥

用已配对的 Android 手机解锁 Windows 11 电脑。支持电脑亮屏后自动验证，也可以在登录界面按 **Enter** 手动验证。无需特定品牌的电脑，手机通过蓝牙与电脑直接通信。

[下载预发布版](https://github.com/cstcood/NearKey/releases/tag/v0.5.2) · [安装与使用](src/使用说明.md) · [从源码构建](src/BUILD.md) · [反馈问题](https://github.com/cstcood/NearKey/issues)

> [!WARNING]
> 这是实验性 Windows 登录组件，尚未经过独立安全审计。安装会添加系统服务和凭据提供程序。设置时需要账户密码，程序用本机 DPAPI 加密保存，管理员或取得完整配置的本机程序仍可能恢复密码。请先确认原有 PIN 或密码可用，保留卸载脚本，优先在测试设备上试用。

![近钥 Windows 管理界面，设备名称和状态为示例](docs/windows.png)

## 下载

| 文件 | 适用环境 | 用途 |
| --- | --- | --- |
| [Windows 0.5 安装包](https://github.com/cstcood/NearKey/releases/download/v0.5.2/NearKey-Windows-x64.zip) | Windows 11 x64 | 包含安装、更新和卸载脚本及离线人脸模型 |
| [Android 0.5.2 APK](https://github.com/cstcood/NearKey/releases/download/v0.5.2/NearKey.apk) | Android 9 及以上 | 手机蓝牙钥匙 |
| [SHA-256 校验值](https://github.com/cstcood/NearKey/releases/download/v0.5.2/SHA256SUMS.txt) | 两端 | 用于核对下载文件是否完整 |

Windows 端未做商业代码签名。可在 PowerShell 中运行以下命令，将输出与校验文件对照。

```powershell
Get-FileHash -Algorithm SHA256 .\NearKey-Windows-x64.zip, .\NearKey.apk
```

## 首次使用

1. 在系统蓝牙设置中配对手机与电脑。安装 APK，授予附近设备和通知权限，选择自己的电脑，点击 **开启 / 更新蓝牙钥匙**。
2. 将 Windows 安装包完整解压，运行 **Install.cmd**。已经安装旧版的用户请关闭管理窗口后运行 **Update.cmd**。
3. 在电脑端选择手机，点击 **绑定并测试**。核对两端显示的密钥指纹，完全一致后再确认。
4. 点击 **保存设置**，只在电脑上输入当前 Windows 账户密码。无密码账户或仅允许 Windows Hello 的环境可能不兼容。
5. 按 **Win + L** 锁屏。进入近钥登录界面后留空按 **Enter**。若显示其他登录方式，先在登录选项里选择 **N**。建议在手机停止响应、遮住摄像头的情况下分别验证拒绝行为。

在小米或 Redmi 手机上，建议为近钥开启自启动，并将应用省电策略设为“无限制”。手机重启后需要正常解锁一次。低延迟模式默认启用，可在手机端关闭以减少后台耗电。

## 工作方式与安全边界

- **手机验证**　Windows 服务提前建立加密蓝牙连接。每次验证使用新的随机挑战，手机通过 Android Keystore 中的 P-256 密钥签名。电脑使用绑定的公钥验证。保活包不产生登录授权。
- **可选人脸验证**　通过 OpenCV、YuNet、SFace 在电脑本地比对多帧人脸。普通摄像头可能被照片或视频欺骗。两项同时开启时，任一项通过就能请求登录。
- **距离与锁屏**　蓝牙可以穿墙。手机在附近时，其他人也可能唤醒电脑。可在手机上勾选“仅在手机已解锁时响应”。
- **适用范围**　仅用于已经登录后锁定的本机控制台会话。重启后首次登录、远程桌面、UAC 和磁盘解密不支持。

## 停用与卸载

在电脑上点击 **清除绑定**，在手机上点击 **停止响应**。卸载时关闭电脑配置窗口，在解压目录中运行 **Uninstall.cmd**。Windows 自带登录方式会保留。升级手机端时尽量使用同签名的覆盖安装，卸载会清除手机密钥。

## 开发

[构建说明](src/BUILD.md) 列出了 Windows C++、Android Java、模型和工具链依赖。源码目录中的 **manage.ps1** 是模板，需打包后才可安装。第三方许可见 [third-party](third-party/)。

提交问题时请注明两端版本、复现步骤和错误码。不要上传密码、PIN、设备标识、签名私钥、注册表导出或人脸数据。
