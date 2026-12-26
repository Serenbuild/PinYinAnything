# PinYinAnything

面向 macOS 的离线中文拼音输入法 · 0.1.0 开发预览

自研 C++17 拼音引擎，使用 Objective-C++ 接入 Apple InputMethodKit。没有第三方输入引擎、在线服务、用户词库或自动更新。目标平台为 macOS 13 及以上，优先验证 Apple Silicon。

## 在 Mac 上试用

需安装 Xcode Command Line Tools。建议先检查源码，再在项目根目录执行以下命令。

    make test
    make install

安装范围仅限当前账户。若使用预览 DMG，在访达中按 Shift + Command + G 打开
`~/Library/Input Methods/`，将 PinYinAnything.app 拖入该文件夹。首次安装可先创建目录。
安装后退出登录再登录，在系统设置 → 键盘 → 输入法 → 编辑 → ＋ 中搜索 PinYinAnything，查看简体中文分类。
建议保留系统输入法。预览包只做临时签名，未经 Apple 公证。如系统拦截，优先本地构建，请保留系统安全设置。

卸载时先切回系统输入法，从键盘设置移除 PinYinAnything，再把上述目录中的 PinYinAnything.app 移到废纸篓，退出登录后重新登录。

## 键盘操作

- 小写字母全拼。试试 nihao、woaibeijing、xi'an、yinhang、nvhai。ü 用 v。
- 词库内的词组支持首字母简拼，例如 nhsj 和 pysrf。
- 空格选本页首项，1 至 5 选词，减号和等号翻页。退格修改，Esc 取消，回车提交拼音原文。
- 常用标点自动转中文，组合过程中按标点会提交当前页首项并追加标点。无候选时可继续拼写、退格、回车或取消。
- 使用系统快捷键切换英文。当前组合上限为 64 个 ASCII 字符。切换输入源或失去激活时放弃未选内容。

## 隐私范围

应用只处理系统交给输入法的按键。自己的浮窗显示拼音和候选，向宿主请求光标矩形，选择后通过 insertText 提交。没有全局监听、剪贴板读取、输入历史、遥测、联网代码或账号。仅申请 App Sandbox 权限。不会主动保存输入，清空会话不代表系统内存中的每个副本被安全抹除。屏幕、操作系统、崩溃转储和接收文字的应用仍在信任范围内。请勿用真实口令验证预览版。

## 数据与限制

Data/hanzi.tsv 由 Unicode 15.1 Unihan 的 kMandarin、kTGHZ2013、kHanyuPinlu 字段筛选、去声调和调整权重生成，保留 Unicode 许可。Data/words.tsv 是手工整理的起步词表。整句按词组和字频组合，暂不支持模糊音、智能纠错或学习。不能保证长句首选准确。

本项目代码使用 Apache 2.0 许可证。数据许可见 [UNICODE-LICENSE.txt](Data/UNICODE-LICENSE.txt)。

## 验证方式

- `make test` 运行候选排序、会话隔离、翻页、取消、无效输入和固定随机按键测试，再检查词库格式与源码中列出的敏感 API。
- `make app` 在 Mac 上额外验证临时签名、签名后的沙盒权限白名单、应用内词库和输入控制器类。生成 DMG 用 `make dmg`。构建不下载第三方依赖。
- Linux CI 用 `bash Tests/trace.sh` 跟踪合成按键测试的套接字及文件操作，另跑 AddressSanitizer 和 UndefinedBehaviorSanitizer。只覆盖引擎测试执行的路径。
- 词表维护时可用 `python3 Tools/unihan.py Unihan_Readings.txt Unihan_Variants.txt` 从 Unicode 15.1 数据重新生成字表，无需在使用输入法时运行。
- 实机需单独验收。先断网，在文本编辑中输入 nihao，确认选择前正文不变，按空格应得到“你好”。再输入拼音并按 Esc，正文应保持原样。切到另一应用并按空格，确认没有残留候选。检查浏览器、全屏应用和多屏光标定位，确认系统快捷键正常。对照活动监视器观察该进程的网络流量和内存。源码扫描不构成安全证明。
