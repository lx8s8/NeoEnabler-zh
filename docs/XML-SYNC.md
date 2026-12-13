# 中文补丁库的自动同步

同步范围是 [上游 xml/](https://github.com/gasb07/NeoEnabler/tree/main/xml) 的游戏 XML。程序源码和 ELF 版本由维护者单独发布。每 6 小时一轮，三个任务使用各自仓库的权限，均可在 Actions 里手动运行。

| 北京时间 | 任务 | 产物 |
| --- | --- | --- |
| 01:07、07:07、13:07、19:07 | [准备新词条](https://github.com/lx8s8/ps-patch-system-zh/actions/workflows/translate-neo.yml) | 复用现有词典和翻译服务，更新公开的 `translations/neo.json` |
| 01:33、07:33、13:33、19:33 | [同步英文 XML 并生成中文库](../../actions/workflows/sync-xml.yml) | 更新 `xml/`、`xml-zh/`、增量词典、[支持清单](GAMES-zh.md)和备用索引 |
| 02:00、08:00、14:00、20:00 | [检查并发布全量包](https://github.com/lx8s8/ps-patch-system-zh/actions/workflows/sync-and-release.yml) | 中文目录改变后重新生成 `patch1-zh.zip` 和独立 XML |

任务延迟或依赖的词条尚未就绪时，后续轮次会继续处理。中文库通过校验后才提交。已发布 ID 消失、ID 重复、XML 格式异常或翻译不完整时，请先查看失败任务。确认上游移除游戏确有必要后，人工核对并同时更新英文和中文目录。

## 地区适配

以下文件是人工维护的适配来源，自动同步会从上游地区列表中排除对应 ID，避免覆盖已经实测的版本。

| 游戏 | 人工维护的文件 |
| --- | --- |
| 血源诅咒 · CUSA03023 | [Bloodborne_CUSA03023.xml](../xml-zh/Bloodborne_CUSA03023.xml) |
| 尼尔：机械纪元 · CUSA06592 | [CUSA06592.xml](../xml-zh/CUSA06592.xml) |
| 神秘海域：德雷克合集 · CUSA01399 | [CUSA01399.xml](../assets/CUSA01399.xml) |

当《德雷克合集》的其他地区与亚洲版内容相同时，中文索引共用一份配置。如果上游修改了其他地区的补丁，生成器会为亚洲版保留单独的 XML。

## 校对和验证

标题沿用 `tools/titles-zh.json`，补丁文字沿用 `src/patch_text_zh.h`。新增词条会保存到 `tools/auto-zh.json`。需要修订已经收录的自动译文时，在这里校对并运行以下命令。请避免修改已使用的选项名和游戏标题，以免原有开关失效。

```sh
python3 tools/localize_xml.py
python3 tools/localize_xml.py --check
python3 -m unittest discover -s tests -p 'test_localize_xml.py' -v
```

需要手动导入时，先取得英文 XML 和完成翻译的词典，再在仓库根目录运行。

```sh
python3 tools/localize_xml.py --sync ../NeoEnabler/xml --dictionary ../ps-patch-system-zh/translations/neo.json
```
