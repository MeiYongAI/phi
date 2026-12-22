# Changelog

## 2.1.0 — 2026-12-22

- 重排悬浮控制面板为「实时功能 / 批量成绩 / 存档工具」三个分区，主体改用可滚动容器，适配横屏小高度屏幕。
- 新增**批量成绩调整**：支持按任意难度组合（EZ / HD / IN / AT / 其他 / 全部）批量写入 φ / 蓝V / V / S / A / B / C / F / 清零，并自动调用 `UpdateRankingScore()` 刷新 RKS。
- 新增**收集品 100%**：通过游戏原生接口解锁 `originalCollectionItems`、`avatars` 与 `IllustrationInfo`（按快照遍历避免列表在 `Get()` 中缩短触发越界）。
- 一次性存档操作通过 `Canvas.SendWillRenderCanvases` 在 Unity 主线程执行，并增加二次确认弹窗与结果 Toast。

## 2.0.1 — 2026-12-22

- 移除 `AndroidManifest.xml` 中未使用的 `io.github.libxposed.service.XposedProvider` 声明，以及 `app/build.gradle.kts` 中多余的 `compileOnly(libs.libxposed.service)` 依赖和 `libs.versions.toml` 中未使用的 `jna` 项。
- 修复模块进程启动时因缺少 `XposedProvider` 类触发 `ClassNotFoundException`、导致弹出“phi 屡次停止运行”的问题（#2 / #3）。
- 核对并实测兼容 Phigros 4.2.0（versionCode 163，arm64-v8a），全部 10 个原生方法运行时绑定正常，无需修改游戏绑定代码。

## 2.0.0 — 2026-10-27

- 使用 C++ 原生核心和 LSPosed Native Hook API 替代固定 RVA、ARM64 指令补丁与 JNA。
- 在 IL2CPP 初始化后按当前元数据解析类、精确方法签名和字段，保留自动打歌、一键通关及零元购。
- 修正普通模式 ACTION 加载后的判定线闪现和白屏；课题模式依次显示三首曲目的加载卡片并进入总成绩页。
- 将课题遮罩保留与下一曲卡片创建配对，修正首曲之后画面停留；结算时停止播放状态，避免调度已经释放的音频。
- 使用 IL2CPP 托管对象写屏障更新价格引用，处理 Unity 对同一原生库的重复加载通知。
- 删除零元购下方的运行状态说明、悬浮球透明度调节及相关配置，保留功能开关和截屏/录屏忽略浮窗。
- 当前在 Phigros 4.0.1.2（versionCode 160，arm64-v8a）验证；未来版本若更改接口或流程仍需适配。

## 1.2.0 — 2026-10-27

- 适配手机当前安装的 Phigros 4.0.1.2（versionCode 160，arm64-v8a），更新三项功能的全部 20 个原生地址。
- 修正 Hold 自动判定的 ARM64 指令：将清零目标从 `scale` 的 `0x60` 改为 `missed` 的 `0x8D`。
- 确认一键通关支持普通模式及课题模式；课题模式使用游戏原生的三曲切换与总成绩结算。
- 同步设置页、浮窗、Xposed 模块描述和 LSPosed 仓库的目标版本说明。
- 增加针对实际安装包的离线指令、分支目标和成绩字段验证。

## 1.1.0 — 2026-10-21

- 增加一键通关与满分结算。
- 增加功能开关、浮窗透明度及截屏设置的持久化。

## 1.0.0 — 2026-10-17

- 首次发布 Phigros 4.0.1 自动打歌、零元购及悬浮控制面板。
