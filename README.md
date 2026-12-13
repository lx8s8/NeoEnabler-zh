# NeoEnabler-zh

在 PS5 上为兼容的 PS4 游戏选择分辨率与帧率补丁，按游戏自动启用 PS4 Pro、8 GiB 和 120 Hz 模式。中文面板支持按游戏名、补丁名或 CUSA 编号搜索。

**[下载中文版 ZIP](https://github.com/lx8s8/NeoEnabler-zh/releases/latest/download/neo-manager-zh.zip)** · [单独下载 ELF](https://github.com/lx8s8/NeoEnabler-zh/releases/latest/download/neo-manager.elf) · [版本记录](https://github.com/lx8s8/NeoEnabler-zh/releases) · [中文补丁包](https://github.com/lx8s8/ps-patch-system-zh/releases/latest/download/patch1-zh.zip)

[港版《尼尔》1.04 独立 XML](https://raw.githubusercontent.com/lx8s8/NeoEnabler-zh/main/xml-zh/CUSA06592.xml) · [全部中文 XML](xml-zh/) · [英文原版](xml/)

## 游戏适配

| 游戏 | 游戏 ID | 版本 | 分辨率选项 | 验证情况 |
| --- | --- | --- | --- | --- |
| 血源诅咒 | CUSA03023 | 1.09 | 1440p、1620p、1800p、4K | 上游支持，后两档需 8 GiB |
| 血源诅咒 · 整合版 | CUSA03023 | 1.10 | 同上 | 实验适配，沿用 1.09 配置，四档均已启动并对比截图 |
| 教团：1886 | CUSA00100 | 1.02 | 4K、4K 最高 60 帧 | 组合档已匹配并进入游戏，PS5 输出需设为 2160p |
| 荒野大镖客 2 | CUSA08519 | 1.32 | 4K | 已匹配并进入游戏，需 8 GiB |
| 尼尔：机械纪元 | CUSA04480、CUSA04551 | 1.06、1.07 | 1440p、1620p、1800p | 上游已验证 1.06，1.07 仅验证 1440p 进入游戏 |
| [尼尔：机械纪元 · 港版标准版](xml-zh/CUSA06592.xml) | CUSA06592 | 1.04 | 1440p、1620p、1800p | 版本匹配已验证，标准版待实机测试 |
| [尼尔：机械纪元 · 港版整合包](xml-zh/CUSA06592.xml) | CUSA06592 | 1.04 | 1440p、1620p、1800p | 界面可显示 1.00，元数据为 1.04。三档均已在 PS5 Pro 空间站短测 |

[完整中文游戏表](docs/GAMES-zh.md) · [上游实测记录](docs/COMPATIBILITY.md) · [固件与 8 GiB 兼容性](docs/8GB-NO-HV-1360.md)

## 使用

1. 先运行 [ps-patch-system-zh](https://github.com/lx8s8/ps-patch-system-zh)（端口 `23900`），再运行压缩包中的 `neo-manager.elf`。
2. 在同一局域网打开 `http://主机IP:8765`，搜索游戏 ID，核对版本。每次只选一个分辨率，切换后彻底退出并重启游戏。
3. 全局强制选项和 CPU/GPU 加速默认关闭。补丁标注的帧率是目标值，实际表现取决于场景和主机。

0.8.0-zh.3 的「更新补丁」读取本仓库的 [xml-zh](xml-zh/) 目录。GitHub API 不可用时会尝试同一仓库的备用索引。旧版 zh.2 仍访问原仓库，需重新加载新版 ELF。

离线更新请先备份，再从中文全量包复制 `patches/xml_orbis/` 下的游戏 XML 到 `/data/user/patches/xml_orbis/`，保留个人设置文件。只有游戏 ID 和版本均匹配时，面板才会显示对应选项。

基于 [gasb07/NeoEnabler](https://github.com/gasb07/NeoEnabler) · [原版说明与作者名单](README.upstream.md) · [GPL-3.0](LICENSE)
