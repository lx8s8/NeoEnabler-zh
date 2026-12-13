# NeoEnabler-zh

在 PS5 上为兼容的 PS4 游戏选择分辨率与帧率补丁，按游戏自动启用 PS4 Pro、8 GiB 和 120 Hz 模式。中文面板支持按游戏名、补丁名或 CUSA 编号搜索。

**[下载中文版 ZIP](https://github.com/lx8s8/NeoEnabler-zh/releases/latest/download/neo-manager-zh.zip)** · [单独下载 ELF](https://github.com/lx8s8/NeoEnabler-zh/releases/latest/download/neo-manager.elf) · [版本记录](https://github.com/lx8s8/NeoEnabler-zh/releases) · [中文补丁包](https://github.com/lx8s8/ps-patch-system-zh/releases/latest/download/patch1-zh.zip)

## 中文版新增适配

| 游戏 | 游戏 ID | 版本 | 分辨率选项 | 实机验证 |
| --- | --- | --- | --- | --- |
| [血源诅咒 · 整合版](xml-zh/Bloodborne_CUSA03023.xml) | CUSA03023 | 1.10 | 1440p、1620p、1800p、4K | 沿用 1.09 配置，四档已做截图对比。后两档需 8 GiB |
| [尼尔：机械纪元 · 港版](https://raw.githubusercontent.com/lx8s8/NeoEnabler-zh/main/xml-zh/CUSA06592.xml) | CUSA06592 | 1.04 | 1440p、1620p、1800p | 整合包三档已短测。支持界面显示 1.00、元数据为 1.04 的版本。标准版待实测 |
| [神秘海域：德雷克合集 · 亚洲版](https://raw.githubusercontent.com/lx8s8/NeoEnabler-zh/main/assets/CUSA01399.xml) | CUSA01399 | 1.02 | 每部有 1440p、1620p、1800p、4K、4K（8 GiB） | PS5 Pro 三部均已短测 1440p，第一部另测普通 4K。其余档位待验证 |

其他游戏随上游 XML 自动同步汉化。中文库每 6 小时检查一次更新，保留表中三个本地适配版本。新条目通过校验后会自动进入[中文全量包](https://github.com/lx8s8/ps-patch-system-zh/releases/latest/download/patch1-zh.zip)。

[完整中文游戏表](docs/GAMES-zh.md) · [上游实测记录](docs/COMPATIBILITY.md) · [中文 XML](xml-zh/) · [上游 XML](xml/)

[自动同步记录](../../actions/workflows/sync-xml.yml) · [维护与校对](docs/XML-SYNC.md)

## 使用

1. 先运行 [ps-patch-system-zh](https://github.com/lx8s8/ps-patch-system-zh)（端口 `23900`），再运行压缩包中的 `neo-manager.elf`。
2. 在同一局域网打开 `http://主机IP:8765`，搜索游戏 ID，核对版本。每次只选一个分辨率，切换后彻底退出并重启游戏。
3. 全局强制选项和 CPU/GPU 加速默认关闭。补丁标注的帧率是目标值，实际表现取决于场景和主机。

0.8.0-zh.3 的「更新补丁」读取本仓库的 [xml-zh](xml-zh/) 目录。GitHub API 不可用时会尝试同一仓库的备用索引。旧版 zh.2 仍访问原仓库，需重新加载新版 ELF。

离线更新请先备份，再从中文全量包复制 `patches/xml_orbis/` 下的游戏 XML 到 `/data/user/patches/xml_orbis/`，保留个人设置文件。只有游戏 ID 和版本均匹配时，面板才会显示对应选项。

基于 [gasb07/NeoEnabler](https://github.com/gasb07/NeoEnabler) · [原版说明与作者名单](README.upstream.md) · [GPL-3.0](LICENSE)
