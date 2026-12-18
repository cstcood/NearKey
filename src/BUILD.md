# 构建近钥

在空目录解压源代码，以下路径均相对该目录。配套 Windows 包中已有运行库、模型和授权文件。Windows 需 Visual Studio 2022 Community、C++ x64 工具和 Windows SDK，安卓脚本需 PowerShell 7、JDK 21、Android SDK 36 及 Build Tools 36.0.0。build.cmd 和 android.ps1 的工具路径按开发机环境设置，可在本机调整。

1. 将 Windows 包中的 bin 文件夹复制到构建根目录。也可以自行准备 OpenCV 4.12.0 的 opencv_world4120.dll、VC143 x64 运行库、YuNet 2023mar 和 SFace 2021dec ONNX 模型以及许可文件。清单在 src/pack.ps1。
2. 从 [OpenCV 4.12 官方发布](https://github.com/opencv/opencv/releases/tag/4.12.0) 获取 opencv-4.12.0-windows.exe，提取 opencv/build/include 和 opencv/build/x64/vc16/lib/opencv_world4120.lib。原下载文件 SHA-256 为 B753B14D880B9BC8D89D6ACD3B665C040BAEC0211078435432FCAE117DB707AF。
3. 在 PowerShell 中从构建根目录运行以下命令。Check.java 生成一次性模拟签名供自检，使用的测试公钥与手机实际密钥无关。provider 测试只打包虚构凭据，不向系统发起登录。

```powershell
javac -encoding UTF-8 -d testjava src/android/Wire.java src/android/Check.java
java -cp testjava local.nearkey.pc.Check
cmd.exe /c src\build.cmd
$p = Start-Process .\bin\NearKey.exe -ArgumentList '/selftest' -WindowStyle Hidden -PassThru -Wait
$p.ExitCode
.\src\pack.ps1
.\src\android.ps1
```

自检预期返回 0。release 文件夹是 Windows 发布版，NearKey.apk 是安卓包。从 0.4 开始，安卓脚本在构建目录的 private-android 中创建签名密钥并使用 Windows 当前用户 DPAPI 保护密码。保留该目录并在原 Windows 用户下构建，才可沿用相同签名。源码不包含私钥，换签名重装需重新绑定。不要分发构建中间目录或密钥文件。

## 组件

- main.cpp 与 ui.rc 负责账户验证、设备绑定、录入和本地自检。
- phone.h 与 android/Wire.java 使用同一帧格式。36 字节请求包含 NK01 和 32 字节随机数，成功响应含状态 1、64 字节 P-256 公钥 XY 及 64 字节签名 r 和 s。每个分量均按大端序定长编码。
- face.h 使用 DirectShow、YuNet 和 SFace，比较三份归一化特征。使用的余弦相似度 0.56 和姿态变化阈值均为实验值，未基于实机数据校准。
- service.h 在控制台锁定且屏幕点亮或手动请求时启动验证进程。访问蓝牙和摄像头受 Windows 服务会话及驱动限制。
- provider.cpp 实现 V2 凭据提供程序。没有有效授权时不会返回凭据。仅注册自己的 CLSID，不安装系统凭据过滤器。
- manage.ps1 是模板。使用 pack.ps1 生成带校验值的版本，切勿直接用模板安装。

尚未做真人、生物特征误识率、系统安装与恢复或实际锁屏集成测试。请保留系统自带登录方式。


## 低延迟版本

- warm.h 中的后台线程负责蓝牙重连及请求，服务通过事件获取结果。配置变更、取消、超时和请求序号变更都会使旧结果失效。人脸仍在独立进程执行。
- 持久连接以 NK05 加 32 字节保留位协商，手机返回 5 代表长连接，6 代表单向保活，7 代表双向保活。协商 6 或 7 后使用单字节 0x06，模式 7 下手机原样返回这一字节。有效签名仍然只针对 NK01 加独立的 32 字节随机数。手机收到直接以 NK01 开头的请求时兼容旧版单次连接。
- Windows 双向通知通过 RegNotifyChangeKeyValue 和自动重置事件完成。注册表中的状态和请求须另外核实，事件自身无验证作用。
- testwarm.cpp 可在 VC x64 开发环境中另行编译。它在当前用户的 Software 下创建唯一临时测试项，测试后删除，使用独立的两个观察者验证 100 次变更。它不会提交登录或读取真实绑定。
