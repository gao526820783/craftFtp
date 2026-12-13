# craftFtp ↔ Xftp 8 界面样式复刻规格（含尺寸 / 色号 / 三态）

> 日期：2026-12-06
> 对比基准：Xftp 8 (Free for Home/School)，本机 `C:\Program Files (x86)\NetSarang\Xftp 8\Xftp.exe`
> 被检对象：`d:\craftFtp`（原生 Win32 C++，源码 `craftFtp.cpp` / `layout_ui.inc` / `toolbar.inc` / `s09_tabs.inc`）
> 采集条件：同一台机器，两个窗口都调整为 **1400×900 @96dpi**（1:1，无缩放），逐像素测量
> 证据图：`.screenshots/style_20261206/`（`xftp_ref_1400x900.png`、`craftftp_now_1400x900.png` 为整窗原图，其余为放大裁剪）

---

## 0. 测量口径（先看这一节，后面所有数字都据此）

1. 所有坐标是**窗口坐标**（含标题栏），单位 px，96dpi 下 1px = 1pt/1.333。
2. 高度取自「同一行整行出现次数最多的颜色」变化点，边界误差 ±1px。
3. 色号取自 30×30 以上的纯色区域众数（不是单点采样），避免 ClearType 彩色边缘污染。
4. 字号用「文字墨迹高度 + 同串文字墨迹宽度」双重判定：
   - Xftp `文件(F)` 墨迹 **37×12px**；craftFtp 同串 **37×12px** → 两者字号等效。
   - Xftp 字体族由 `Xftp.exe` 对话框资源 `DS_SETFONT` 导出为 **Microsoft YaHei**；craftFtp 为 **Microsoft YaHei UI**。
5. 状态态（idle / hover / active-pressed）是把鼠标真实移到控件上、按下不放，再抓图得到的；工具栏三态用 `PrintWindow` 抓（不受窗口遮挡影响），其余用屏幕抓取。
6. 标 `（实测）` = 像素测出来的；标 `（源码）` = 取自 craftFtp 源码常量；标 `（推断）` = 由系统主题/字体度量推得，需复核。

### 0.1 证据图（先看图，再按表改码）

| 图 | 内容 |
|---|---|
| `xftp_ref_1400x900.png` / `craftftp_now_1400x900.png` | 两窗同尺寸整图，做整窗对照 |
| `xftp_toolbar_hover.png` / `xftp_toolbar_press.png` | Xftp 工具栏 hover / 按下（PrintWindow 抓，无遮挡） |
| `xftp_toolbar_hover_8x.png` | 8 倍放大：hover 灰底 #D8D8D8 边界 |
| `xftp_tabbar_4x.png` / `craftftp_tabbar_5x.png` | 标签栏：蓝线粗细、字号、关闭按钮 |
| `xftp_list_4x.png` / `craftftp_list_4x.png` | 列表：表头高、行高、图标与文字内边距 |
| `xftp_statusbar_4x.png` / `craftftp_statusbar_4x.png` | 状态栏与连接色带 |

![Xftp 基准整窗](.screenshots/style_20261206/xftp_ref_1400x900.png)

![craftFtp 当前整窗](.screenshots/style_20261206/craftftp_now_1400x900.png)

---

## 1. 全局设计令牌

### 1.1 字体

| 令牌 | Xftp 8（目标） | craftFtp 当前 | 差异 |
|---|---|---|---|
| font-family | `Microsoft YaHei`（实测/资源） | `Microsoft YaHei UI`（源码 `craftFtp.cpp:589`） | 字族不同，CJK 字形略细 |
| font-size（正文） | 9pt = **12px em**（实测墨迹 12px） | **11px em** = 8.25pt（源码 `craftFtp.cpp:585`） | 字号小 1px em，但 `文件(F)` 宽度都是 37px，实际等效 |
| font-weight | 400（Normal） | `FW_NORMAL` = 400（源码） | 一致 |
| 行高（正文） | ≈16px | 由控件决定（≈15px） | 差 1px |
| 抗锯齿 | ClearType | `CLEARTYPE_QUALITY` | 一致 |

> 结论：正文字体**不需要再改字号**，把 family 从 `Microsoft YaHei UI` 改成 `Microsoft YaHei` 即可 1:1（中文笔画更接近 Xftp）。
> 但**标签栏文字**另算：Xftp 墨迹 12–13px，craftFtp 只有 9px（实测 `(274,162)-(297,170)`），标签栏要单独 +1px em。

### 1.2 主题色板（浅色）

| 用途 | Xftp 8（实测） | craftFtp 当前（源码 `craftFtp.cpp:400-404`） | 结论 |
|---|---|---|---|
| 窗口/工具栏/菜单底色 `bg` | **#F0F0F0** | #F0F0F0 | ✅ 一致 |
| 列表内容底色 `listBg` | #FFFFFF | #FFFFFF | ✅ |
| 强调蓝 `accent` | **#46A7ED**（选中标签、贯穿线） | `accent`=#2176D6，但标签用 #46A7ED | 标签 ✅，其余 accent ❌ |
| 地址栏底色 `addrBand` | **#F0F0F0** | #E5E8EF | ❌ 偏蓝灰 |
| 菜单栏底色 | **#F0F0F0** | **#FFFFFF** | ❌ |
| 提示条底色 | **#F0F0F0** | **#FAFAFA** | ❌ |
| 快速连接栏底色 | **#FFFFFF**（整条） | #F0F0F0 + 白输入框 | ❌ |
| 主文字 `text` | #1E1E1E（实测墨迹均值） | #1E1E1E | ✅ |
| 次要文字 `textDim` | #7A7A7A（实测） | #464646 | ❌ 偏深 |
| 分隔线 `sep` | #A0A6AA（队列上沿）/ #E5E5E5（表头内） | #DCDCDC / #E5E8EF | ❌ |
| 队列列表头底色 | **#E5E8EF** | 无（白） | ❌ 缺一条色带 |
| 状态栏 + 连接色带 | #F0F0F0 + 底部 **#037376** 8px | #F0F0F0，无连接色带 | ❌ 缺色带 |

### 1.3 纵向布局地图（窗口坐标，1400×900）

| 区域 | Xftp 8 起止 | 高 | craftFtp 起止 | 高 | 差 |
|---|---:|---:|---|---:|---:|---:|
| 标题栏 | 1–30 | 30 | 1–28 | 28 | -2 |
| 菜单栏 | 31–50 | **20** | 29–48 | 20 | 0 |
| 工具栏 | 51–89 | **39** | 49–78 | **30** | **-9** |
| 工具栏底分隔线 | — | 0 | 79 | 1 | 多一条线 |
| 快速连接栏 | 90–116 | **27** | 80–102 | **23** | **-4** |
| 提示条 | 117–145 | 29 | 103–131 | 29 | 0 |
| 空白过渡 | 146 | — | 132 + 填充 | 21 | — |
| 标签栏（含蓝线） | 147–184 | **38**（其中蓝线 4） | 150–180 | 31（其中蓝线 1） | 蓝线细 3px |
| 地址栏 | 185–210 | **26** | 181–203 | **23** | **-3** |
| 列头 | 211–228 | **18** | 204–225 | **22** | **+4** |
| 文件列表 | 229–575 | 347 | 226–596 | 371 | 行高 20 vs 22 |
| 列表水平滚动条 | 576–591 | 16 | 无独立带 | — | — |
| 队列上分隔线 | 592 | 1 | 无 | — | — |
| 队列标签栏 | 593–624 | 32 | 597–629 | 33 | +1 |
| 队列列头 | 625–648 | **24** | 无（并入队列 630+） | — | ❌ |
| 队列列表 | 649–868 | — | 630–866 | — | — |
| 状态栏 | 869–891 | **23** | 867–891 | **25** | +2 |
| 连接状态色带 | 892–899 | **8** | 无 | — | ❌ |

> 注：Xftp 的菜单栏与工具栏同为 #F0F0F0、中间无分隔线，两者边界只能按菜单文字墨迹（38–49）反推；因此「工具栏 39px」包含了两者之间的过渡内边距。按钮槽位本身实测为 **24px 高（y61–83）**，以此为准改造更稳。


### 1.4 横向基线

| 项 | Xftp 8 | craftFtp | 差值 |
|---|---:|---:|---:|
| 会话栏宽度 | **225px**（0–225，分隔条 226–229） | **198px**（源码 `sessW` 200） | **+27** |
| 列表左内边距（图标起始 x） | 237 | 236 | 0 |
| 会话栏标题文字 x | 8 | 8 | 0 |
| 菜单首项文字 x | **28** | **15** | **+13**（Xftp 菜单项左右内边距更大） |
| 工具栏首图标 x | 32 | 14 | +18 |
| 状态栏文字 x | 8 | 8 | 0 |

---

## 2. 逐组件规格

### 2.1 菜单栏（顶层项：文件/编辑/查看/命令/工具/窗口/帮助）

| 属性 | Xftp 8（目标） | craftFtp 当前 | 处理 |
|---|---|---|---|
| font-family | Microsoft YaHei | Microsoft YaHei UI | 改族 |
| font-size | 12px em（9pt） | 11px em | 等效，不改 |
| font-weight | 400 | 400 | ✅ |
| font-color（idle） | #1E1E1E | #1E1E1E | ✅ |
| background-color | **#F0F0F0** | **#FFFFFF** | **必改** |
| height | 20px | 20px | ✅ |
| 首项 padding-left | **20px**（文字 x=28） | 7px（文字 x=15） | **必改** |
| 项间间距（文字右→下一文字左） | 17px | 16px | +1 |
| border-bottom | 无（与工具栏同色无缝） | 无 | ✅ |
| hover（菜单未展开） | 无变化 | 无变化 | ✅ |
| active（展开后） | 系统高亮：背景 #E5F1FB / 文本 #1E1E1E（Win11 系统菜单） | 系统菜单（未自绘） | 一致，可不改 |
| disabled 文本色 | #A0A0A0（系统灰度） | 同系统 | ✅ |

> 改法：`SetMenu` 的菜单栏默认刷 `COLOR_MENU`（当前被主题成白色）；在 `WM_CTLCOLOR` / 自绘标题区里把菜单带刷 #F0F0F0，并把菜单项 padding 从 7 改为 20（或改用 `MFT_OWNERDRAW` 统一控高）。

### 2.2 工具栏

证据图：`xftp_toolbar_hover_8x.png`、`xftp_toolbar_press.png`、`../tb_compare_final.png`（整排 1:1 对照）

> 2026-12-06 用户截图复核：工具栏**整排 17 个按钮 + 6 条分隔线**，旧表按 18 个按钮/彩色多色图标的描述已过时，以本节为准。

| 属性 | Xftp 8（目标，实图） | craftFtp 当前（源码 `toolbar.inc`） | 处理 |
|---|---|---|---|
| background-color | **#F0F0F0** | `ThemeCol().bg` = #F0F0F0 | ✅ |
| 整条 height | **39px** | 30px | 保留（不影响图标观感） |
| 按钮数量 | **17 个**（含 2 个彩色） | 17 个（重排后） | ✅ |
| 按钮顺序 | 方框+加号、文件夹+下拉、断链、链环、方框+锁+下拉、播放+下拉、←、→、重叠方框、折角方框+加号、列表+下拉、地球+下拉、**彩色×2**、齿轮、?、气泡 | 同左（彩色两枚保留 craftFtp 自有样式，用户明确要求不同） | ✅ |
| 槽位宽 | 普通 24 / 带下拉 34 / 分隔线 8 | 同左（`TB_BTN_W/TB_BTN_DROP_W/TB_SEP_W`） | ✅ |
| 槽位高 | 24 | 24（`TB_BTN_H`） | ✅ |
| 首图标 x | 23（窗口坐标；craftFtp 含 8px 窗口边框，客户区同为 23） | `TB_ICON_X=20` + `TB_ICON_OFF=3` | ✅ |
| 图标 size | 16×16（墨迹 14–15） | 16×16（`DPI(16)`） | ✅ |
| 图标风格 | 1px 黑灰细线：近黑 RGB(21,24,30)、深灰 RGB(139,142,150)、浅灰 RGB(176,176,176) | 15 个 `TBG_*` GDI 自绘 + 2 个自有彩色 HICON | ✅（原彩色多色图标已替换） |
| 分隔线 | 1px #B8B8B8，上下各留 3px | 1px #B8B8B8，上下各留 3px | ✅ |
| 下拉箭头 | 6×4 三角、深灰 | 6×4 三角 RGB(64,64,64) | ✅ |
| **hover 背景** | **#D8D8D8 实心**，无边框 | #D8D8D8 实心，无边框 | ✅ |
| **active/pressed 背景** | **#D8D8D8**（与 hover 同色） | #D8D8D8 + 1px #A0A6AA 内凹边 | ✅ |
| 选中/开关态 | #C8C8C8 + 1px #A0A6AA 内凹 | 同左 | ✅ |

> 代码锚点：`toolbar.inc:tbBuildSlots()`（17 槽位定义）、`tbDrawGlyph()`（15 种细线图标）、`tbLayout()`（尺寸/起点）、`tbPaint()`（三态与下拉三角）。

### 2.3 快速连接栏

| 属性 | Xftp 8（目标） | craftFtp 当前 | 处理 |
|---|---|---|---|
| 整条 background | **#FFFFFF**（90–116 行 100% 白） | **#F0F0F0**（输入框白） | **必改** |
| 整条 height | **27px** | **23px** | +4 |
| 输入框 background | #FFFFFF | #FFFFFF | ✅ |
| 输入框 border | **无可见边框，仅字段间 1px #E5E5E5 竖线** | 1px #E5E8EF 全框 | 去外框 |
| 输入框 height | 26px（占满整条） | 20px | +6 |
| padding-left（文字 x） | 30（图标 17 + 8） | 8 | +22 |
| font-size | 12px | 12px | ✅ |
| font-color（有内容） | #1E1E1E | #1E1E1E | ✅ |
| placeholder 色 | #7A7A7A | #7A7A7A（推断） | 复核 |
| hover / focus | focus 时无外发光，仅光标 + 底部 1px #A0A6AA | focus 画 1px #46A7ED 框 | **必改**（Xftp 无蓝框） |

### 2.4 提示条（"要添加当前会话，点击左侧的箭头按钮。"）

| 属性 | Xftp 8 | craftFtp 当前 | 处理 |
|---|---|---|---|
| background-color | **#F0F0F0** | **#FAFAFA** | **必改** |
| height | 29px | 29px | ✅ |
| font-size | 12px（墨迹 12px @ y131–142） | 13px（墨迹 13px @ y113–125） | **-1px** |
| font-color | **#909090**（实图采样 144,144,144；2026-12-06 用户截图修正，旧记录 #1E1E1E 有误） | #1E1E1E | **改浅** |
| padding-left | 10（图标 x=10，文字 x=28） | 12 / 文字 x=40 | **-12** |
| 图标 | **黑线细描「方框 + 加号」16×16（实图 21,24,30 描边）**，旧记录"蓝色信息圆点"有误 | 16×16 蓝色圆点 | **必改** |
| border | 无 | 上下 1px #D9D9D9 | 去掉上边框 |
| hover | 无 | 无 | ✅ |

### 2.5 会话标签栏

证据图：`xftp_tabbar_4x.png` / `craftftp_tabbar_5x.png`

| 属性 | Xftp 8（目标） | craftFtp 当前（源码 `s09_tabs.inc`） | 处理 |
|---|---|---|---|
| 标签栏 height | **26px** + 底部贯穿线 4px | 26px + 4px（`tabBarHeight()`/`botRuleH`） | ✅ 代码对 |
| **底部贯穿蓝线** | **4px 实心 #46A7ED，横贯整个标签区（实测 y181–184, x242–811）** | **1px #46A7ED**（实测 y180），只有标签正下方有 7px | **必改（最显眼的差异）** |
| 标签栏 background | #F0F0F0 | #F0F0F0 | ✅ |
| 标签 w×h | 116×24（"应用 (D:)"实测 x244–359） | 68×26（"桌面"实测 x310–377） | 由文字宽度决定，OK |
| 标签 left | 244（会话栏 225 + 19） | 310 | 随会话栏宽度变化，OK |
| 标签间距 | 0（相邻标签贴边） | 2px（`x += w + DPI(2)`） | **-2** |
| **active background** | **#46A7ED** | #46A7ED | ✅ |
| **active font-color** | **#FFFFFF** | #FFFFFF | ✅ |
| active font-size | **12–13px**（墨迹 13px） | **9px**（墨迹 9px） | **+1px em，必改** |
| active font-weight | 400 | 400 | ✅ |
| active padding-left | 12（图标 8 + 4） | 14（`labelOff`） | 微调 |
| 状态圆点 | 8×8，未连接 #D9D9D9，已连接 #4CD07A | 同左（源码 78–84 行） | ✅ |
| **idle background** | **#F0F0F0（与栏底同色，无边框）** | #F0F0F0 | ✅ |
| idle font-color | #7A7A7A | `th.text`=#1E1E1E | **改浅** |
| idle font-size | 12px | 9px | **+1px em** |
| hover（未选中标签） | **无背景变化（实测两态零差异）** | 无背景变化（仅关闭按钮 hover） | ✅ |
| active 上边框 | 无 | 无 | ✅ |
| 关闭按钮 × | 12×12，色 #D9D9D9（选中）/ #7A7A7A（未选中） | 16×16，同色 | 尺寸 -4 |

### 2.6 地址栏

| 属性 | Xftp 8 | craftFtp 当前 | 处理 |
|---|---|---|---|
| background-color | **#F0F0F0**（与窗口同色） | **#E5E8EF** | **必改** |
| height | **26px** | **23px** | +3 |
| 上边框 | 1px #7A7A7A（实测 y186） | 1px #868C95 | 微调 |
| 路径框 background | #FFFFFF | #FFFFFF | ✅ |
| 路径框 border | 1px #B4B4B4 | 1px #D6DAE0 | 加深 |
| 路径框 height | 20px | 18px | +2 |
| font-size / color | 12px / #1E1E1E | 12px / #1E1E1E | ✅ |
| 路径文字 padding-left | 26（图标 16 + 6） | 22 | +4 |
| 工具按钮（后退/前进/历史） | 18×18，hover #D8D8D8 | 26×24，hover #D8D8D8 | **缩小** |
| 按钮 hover / active | hover #D8D8D8，pressed #C8C8C8 | hover #D8D8D8，pressed #C8C8C8 | ✅ |

### 2.7 文件列表

证据图：`xftp_list_4x.png` / `craftftp_list_4x.png`

#### 表头

| 属性 | Xftp 8 | craftFtp 当前 | 处理 |
|---|---|---|---|
| height | **18px**（211–228） | **22px**（204–225） | **-4** |
| background-color | **#FFFFFF** | #FFFFFF | ✅ |
| font-family / size | Microsoft YaHei / 12px（墨迹 11px） | Microsoft YaHei UI / 11px（墨迹 10px） | +1 |
| font-weight | 400 | 400 | ✅ |
| font-color | #1E1E1E | #1E1E1E | ✅ |
| 文字左 padding（首列） | 18（文字 x=248，面板 x=230） | 8（文字 x=318 相对面板 x=310） | +10 |
| 列分隔线 | 1px **#E5E5E5**，上下各留 4px | 1px #CDCDCD，通高 | 改色+缩短 |
| 底边框 | 1px #D4D5D5 | 1px #D6DAE0 | 微调 |
| 排序箭头 | 4×4，色 #7A7A7A，"名称"右侧 4px | 无自绘（系统） | 补 |
| hover | 无 | 无 | ✅ |
| pressed | 系统凹陷（#E5E5E5 底） | 系统 | 一致 |

#### 数据行

| 属性 | Xftp 8 | craftFtp 当前 | 处理 |
|---|---|---|---|
| **行高** | **20px** | **22px** | **-2** |
| font-family / size | Microsoft YaHei / 12px（CJK 墨迹 11px，ASCII 9px） | Microsoft YaHei UI / 11px | +1 |
| font-color | #1E1E1E | #1E1E1E | ✅ |
| 图标 | 16×16，x=237，图标→文字 4px | 16×16，x=236，间距 4px | ✅ |
| 文字左 padding（名称列） | 26（237+16+4 = 257? 实测文字 x=264） | 文字 x≈250 | +14 |
| 交替行妆 | 无（纯白） | 浅色主题无交替（`listAlt` 仅深色用） | ✅ |
| **选中行 background** | 系统选中蓝（本轮截图未复现选中态，**待补测**） | #CDE8FF（`listSel`） | 待复核 |
| 选中行 font-color | #1E1E1E（推断） | #1E1E1E | 待复核 |
| **hover 行 background** | **#EBF4FE（实测，整行）** | **无**（ListView 默认无悬停） | 补 |
| 竖向网格线 | 无 | 无 | ✅ |
| 行分隔线 | 无 | 无 | ✅ |

### 2.8 会话栏

| 属性 | Xftp 8 | craftFtp 当前 | 处理 |
|---|---|---|---|
| 面板宽度 | **225px** | **198px**（源码 `sessW=200`） | **+27** |
| 标题行「Session Manager」height | 26px | 26px | ✅ |
| 标题 font-size / color | 12px / #1E1E1E | 12px / #1E1E1E | ✅ |
| 标题左右按钮（图钉/×） | 16×16，hover #D8D8D8 | 16×16，hover #D8D8D8 | ✅ |
| 搜索行 height | 24px | 24px（`sessSearchH=24`） | ✅ |
| 搜索框 | 纯白无边框 + 右侧 18px 放大镜按钮 | 纯白 EDIT 无边框（无放大镜） | 补按钮 |
| 树行高 | 20px | 20px | ✅ |
| 树行 font-size / color | 12px / #1E1E1E | 12px / #1E1E1E | ✅ |
| 树行选中 | #CDE8FF 底 + #1E1E1E 字 | 同（TreeView 系统色） | ✅ |
| 树行 hover | 无 | 无 | ✅ |
| 属性表行高 | 20px | 20px | ✅ |
| 属性表列宽 | 键 58 / 值自适应 | 键 58 / 值自适应 | ✅ |

### 2.9 底部队列

| 属性 | Xftp 8 | craftFtp 当前 | 处理 |
|---|---|---|---|
| 上分隔线 | **1px #A0A6AA**（y592） | 无 | 补 |
| 标签栏 height | **32px** | 33px | -1 |
| 标签「传输/日志」active | 白底 #FFFFFF + 1px #A0A6AA 上框 + 深字 | 白底 + 深字 | 微调框线 |
| 标签 idle | #F0F0F0 底 + #7A7A7A 字 | #F0F0F0 + #5A5A5A | 改浅 |
| 标签 font-size | 12px | 12px | ✅ |
| 标签 padding-x | 10 | 10 | ✅ |
| **队列列头** | **24px，#E5E8EF 底，底边框 #D3DCE6，字 12px #1E1E1E** | 直接借用 ListView 表头（白底 22px） | **必改** |
| 队列行高 | 20px | 22px | -2 |

### 2.10 状态栏

证据图：`xftp_statusbar_4x.png` / `craftftp_statusbar_4x.png`

| 属性 | Xftp 8 | craftFtp 当前 | 处理 |
|---|---|---|---|
| height | **23px** | **25px**（`statH=DPI(23)` 但实测 25） | -2 |
| background-color | #F0F0F0 | #F0F0F0 | ✅ |
| 顶部边框 | 1px #D9D9D9 | 1px #D7D7D7 | ✅ |
| font-size | 12px | 12px | ✅ |
| font-color | #1E1E1E | #1E1E1E | ✅ |
| 文字 padding-left | 8 | 8 | ✅ |
| 分段 | 左：连接/路径；右：`文件:x 文件夹:y` + `1.16MB` | 3 段：W/2、3W/4、-1 | 分段位置不同 |
| **连接状态色带** | **底部 8px 实心 #037376（已连接）/#8B8B8B（未连接）** | **无** | **必改** |
| 尺寸手柄 | 无（右下角无三角） | `SBARS_SIZEGRIP` → 有 | 去掉 |

### 2.11 右键 / 下拉菜单项

| 属性 | Xftp 8 | craftFtp 当前 | 处理 |
|---|---|---|---|
| 菜单底色 | #FFFFFF | #FFFFFF | ✅ |
| 边框 | 1px #A0A6AA | 1px #A0A6AA（系统） | ✅ |
| 项高 | 22px | 22px | ✅ |
| 左图标列宽 | 24px | 无图标列 | 补（或用 24px 缩进） |
| 项 padding-left（文字） | 30 | 8 | +22 |
| font-size / color | 12px / #1E1E1E | 12px / #1E1E1E | ✅ |
| hover background | 系统高亮 #E5F1FB（Win11） | 系统高亮 | ✅ |
| active（按下） | #CCE4F7 | 同系统 | ✅ |
| disabled color | #A0A0A0 | 系统灰 | ✅ |
| 分隔线 | 1px #E5E5E5，上下各 3px | 系统 | 一致 |
| 快捷键列 | 右对齐，色 #7A7A7A | 系统 | 一致 |

---

## 3. 差异总表（按修复收益排序）

| # | 项 | 现状 | 目标 | 影响面 |
|---|---|---|---|---|
| 1 | 标签栏贯穿蓝线 | 1px | **4px #46A7ED 横贯** | 全窗最显眼 |
| 2 | 工具栏高度 | 30px | **39px** | 顶部整体节奏 |
| 3 | 工具栏三态色 | 蓝 #E2EDFB / #C4D8F4 | **灰 #D8D8D8 实心（hover=press）** | 手感 |
| 4 | 菜单栏底色 | #FFFFFF | **#F0F0F0** | 顶部整块 |
| 5 | 地址栏底色 | #E5E8EF | **#F0F0F0** | 中部 |
| 6 | 快速连接栏底色 | #F0F0F0 | **#FFFFFF** | 中部 |
| 7 | 提示条底色 | #FAFAFA | **#F0F0F0** | 中部 |
| 8 | 队列列头 | 白 22px | **#E5E8EF 24px** | 底部 |
| 9 | 状态栏连接色带 | 无 | **#037376 8px** | 底部 |
| 10 | 列头高度 | 22px | **18px** | 列表 |
| 11 | 行高 | 22px | **20px** | 列表 |
| 12 | 会话栏宽度 | 198 | **225** | 横向 |
| 13 | 标签文字 9px | 9px | **12px** | 标签可读性 |
| 14 | 次要文字色 #464646 | #464646 | **#7A7A7A** | 全局 |
| 15 | 菜单项左内边距 7 | 7 | **20** | 菜单 |
| 16 | 行悬停底色 | 无 | **#EBF4FE** | 列表 |
| 17 | 状态栏尺寸手柄 | 有 | 无 | 细节 |

---

## 4. 落地常量（可直接改的代码位置）

```cpp
// ---- craftFtp.cpp: 全局字族 ----
g_hFont = CreateFontW(-(int)(11*g_dpiScale+0.5f) /* 正文 11px */, 0,0,0, FW_NORMAL, 0,0,0,
    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
    CLEARTYPE_QUALITY, DEFAULT_PITCH|FF_DONTCARE, L"Microsoft YaHei");   // 原 Microsoft YaHei UI
// 标签栏字体单独 +1px：-(int)(12*g_dpiScale+0.5f)

// ---- craftFtp.cpp:400 ThemePal 浅色 ----
bg        #F0F0F0
panelBg   #FCFCFC
listBg    #FFFFFF
listSel   #CDE8FF
text      #1E1E1E
textDim   #7A7A7A   // 原 #464646
accent    #46A7ED   // 原 #2176D6
sep       #A0A6AA   // 原 #DCDCDC
menuBg    #F0F0F0   // 原 #FFFFFF
addrBand  #F0F0F0   // 原 #E5E8EF
hintBg    #F0F0F0   // 新增（原 #FAFAFA）
qHeader   #E5E8EF   // 新增
qHeaderLine #D3DCE6 // 新增
statusBand #037376  // 新增（已连接）/ #8B8B8B（未连接）

// ---- layout_ui.inc:469-482 纵向常量 ----
tbH        = DPI(39);   // 原 27
qcH        = DPI(27);   // 原 26
hintH      = DPI(29);   // 不变
tabRowH    = DPI(26);   // 不变
tabRuleH   = DPI(4);    // 保持不变，但要在绘制层真正铺满整宽
pathH      = DPI(26);   // 原 20
sessW      = DPI(225);  // 原 200
statH      = DPI(23);   // 原 23（实测被拉成 25，需去掉 minheight 影响）

// ---- toolbar.inc ----
TB_BTN_W = 24; TB_BTN_H = 24; TB_GAP = 1; TB_SEP_W = 7;   // 原 24/20/1/7
tbLayout: int x = DPI(32); int y = DPI(10);                // 原 3 / 3
tbPaint:
  hover fill   RGB(0xD8,0xD8,0xD8)  // 原 RGB(226,237,251)
  hover border 无                   // 原 RGB(150,186,232)
  press fill   RGB(0xD8,0xD8,0xD8)  // 原 RGB(196,216,244)
  press border 1px RGB(0xA0,0xA6,0xAA) 内凹  // 原 BDR_SUNKENOUTER
  separator    RGB(0xC8,0xC8,0xC8)  // 原 RGB(196,201,217)

// ---- s09_tabs.inc ----
selBlue       = RGB(0x46,0xA7,0xED);   // 保持
botRuleH      = DPI(4);                // 保持，绘制时必须 x 从 0 到 rc.right
inactive text = RGB(0x7A,0x7A,0x7A);   // 原 th.text
label font    = 12px em                // 原 UiFont() 11px
```

---

## 5. 复核方法（改完必须重跑）

1. 两个窗口都设 1400×900 @96dpi，`Xftp` 与 `craftFtp` 并排各截一张 `PrintWindow` 图。
2. 用本文件的第 1.3 节纵向地图，逐行核对 y 边界，允许 ±1px。
3. 用第 1.2 节色号，对每个区域取 30×30 众数，必须完全相等。
4. 三态验收：鼠标停在按钮上截图 → 按下不放截图 → 释放截图，与 `xftp_toolbar_hover.png` / `xftp_toolbar_press.png` 比对色值。
5. 标签栏蓝线：`y=181..184` 四行整行必须是 `#46A7ED`。

---

## 6. 待复核项（本次没能 100% 定死）

| 项 | 现状 | 说明 |
|---|---|---|
| 列表行 hover #EBF4FE | 由差异图采样得到（63px） | Xftp 行悬停为极浅蓝，建议改完后再实测一次确认 |
| 列表行选中色 | 本轮截图未复现选中态 | 需在 Xftp 里点选一行后重新取色，当前按系统选中蓝实现 |
| 表头 hover | 未观察到变化 | 差异只在列分隔线附近，判定为「无悬停反馈」 |
| 菜单项 hover 色 | 取 Win11 系统菜单高亮 #E5F1FB | 两者都用系统菜单，未自绘，按系统默认即可 |
| Xftp 工具栏 hover 圆角 | 2px（由 #E4E4E4 边缘像素推断） | 视觉差异极小，可先做直角 |
| 队列列头文字基线 | 未单独测 | 与文件列表头同字体，套用表头参数即可 |
