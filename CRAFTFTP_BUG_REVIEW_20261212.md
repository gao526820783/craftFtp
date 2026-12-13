# craftFtp 缺陷与风险审查报告

- 审查日期：2026-12-12
- 审查对象：当前工作区源码（包含未提交修改），以最后一次读取到的磁盘内容为准
- 审查方式：静态调用链审查 + 主翻译单元语法检查；未修改业务源码，未进行真实服务器网络复现
- 审查范围：`craftFtp.cpp`、`ftpengine.inc`、`ftps.inc`、`sftp.inc`、`webdav.inc`、`socks.inc`、`mastercrypto.inc`、`s09_tabs.inc`、`interact.inc` 及相关设置/队列代码
- 共记录 **27 项**。其中“确定缺陷”指存在明确代码触发路径；“条件性风险”指需要特定时序、服务器行为或环境配合，报告中单独注明。

> 行号对应当前工作区，后续修改后可能漂移。点击位置可直接跳转到相关代码。

---

## 一、严重：可能导致错误服务器操作、远端命令执行或内存生命周期问题

### BUG-01 [严重 / 确定] FTP 传输槽会被不同 Tab、账户和协议复用

**位置：**

- [craftFtp.cpp#L2277-L2294](file:///D:/craftFtp/craftFtp.cpp#L2277-L2294)
- [craftFtp.cpp#L2309-L2315](file:///D:/craftFtp/craftFtp.cpp#L2309-L2315)
- [craftFtp.cpp#L2329-L2343](file:///D:/craftFtp/craftFtp.cpp#L2329-L2343)

**问题：**

`g_xferFtp/g_xferConnUp` 仅按线程槽编号保存连接。`xferGetConn()` 只要看到槽内 `connected == true` 就直接复用，不检查该连接属于哪个 Tab、主机、端口、用户、协议或代理配置。

**触发与后果：**

1. 并发数大于 1。
2. Tab A 建立过 FTP 传输连接。
3. 随后同一空闲槽执行 Tab B 的传输任务。
4. Tab B 直接复用 A 的 FTP 控制连接。

结果可能是把 B 的本地文件上传到 A 的服务器/目录，或从 A 下载文件并写入 B 的任务路径。协议判断也存在交叉：`g_useSftp` 只影响是否新建连接，不能阻止已存在的 FTP 槽被其他协议任务间接使用。

**建议：**

为每个槽保存完整的连接身份快照：稳定 Tab ID、host、port、user、协议、TLS 模式及代理配置。身份不一致时先安全退出旧连接再重连；断开、修改会话、切换协议和删除 Tab 时使对应槽失效。更彻底的方案是让连接池归属于 TabCtx，而不是全局按槽共享。

---

### BUG-02 [严重 / 确定] 排队任务和重试任务只保存可变的 Tab 下标

**位置：**

- [craftFtp.cpp#L1083-L1084](file:///D:/craftFtp/craftFtp.cpp#L1083-L1084)
- [craftFtp.cpp#L1255-L1262](file:///D:/craftFtp/craftFtp.cpp#L1255-L1262)
- [s09_tabs.inc#L346-L367](file:///D:/craftFtp/s09_tabs.inc#L346-L367)
- [craftFtp.cpp#L2546-L2562](file:///D:/craftFtp/craftFtp.cpp#L2546-L2562)
- [interact.inc#L387-L402](file:///D:/craftFtp/interact.inc#L387-L402)

**问题：**

`Work::tabIdx` 和 `XferTask` 中的 Tab 信息都是当前向量下标，不是稳定 ID。`tabClose()` 只检查 `busyWorkers`，没有检查仍在 `g_q` 中排队的任务，也没有在删除/拖动 Tab 后重映射队列。

**触发与后果：**

- Tab A 的任务仍在队列中时关闭 A，后续 Tab 前移，旧下标可能指向 Tab B，导致任务在 B 的服务器上执行。
- 如果下标越界，工作线程直接丢弃 Work，且没有把对应任务更新为 `XS_ERROR`，队列行可能永久停在“排队中”。
- 拖动 Tab 改变顺序但不更新 `tabIdx`，也会造成同类串话。
- “重试失败任务”在 UI 线程调用 `enqueue()`，使用的是当前活动 Tab 和 `g_port`，不是任务原始会话。

**建议：**

引入进程内单调递增的 `TabId`，`Work`、`XferTask`、目录消息、重试和 FXP 全部保存该 ID。工作取出任务时解析为 `shared_ptr<TabCtx>` 或持有 Tab 生命周期引用；找不到 Tab 时显式将任务置为失败并说明“会话已关闭”。禁止仅靠下标重新绑定。

---

### BUG-03 [严重 / 条件性竞态] FXP 源 Tab 未计入忙碌保护，关闭源 Tab 可能产生 UAF 或连错服务器

**位置：**

- [craftFtp.cpp#L2738-L2770](file:///D:/craftFtp/craftFtp.cpp#L2738-L2770)
- [s09_tabs.inc#L350-L358](file:///D:/craftFtp/s09_tabs.inc#L350-L358)

**问题：**

FXP 工作线程只通过 `g_workerTab=w.tabIdx` 占用目标 Tab，却直接通过 `srcTab` 读取 `*g_tabs[srcTab]` 的主机、账号和密码。源 Tab 没有 `tabBusyEnter(srcTab)`，也没有独立的配置快照或强引用。

**触发与后果：**

当源 Tab 编号大于目标 Tab 时，关闭源 Tab 的检查可能不会被目标 Tab 的忙碌状态阻止。若在 `sc.host/sc.user/sc.pass` 仍被读取或用于连接时删除源 Tab，可能发生字符串 UAF、使用已失效配置，或连接到错误会话。

**建议：**

任务开始时在锁内复制源、目标的完整连接快照，并对两个稳定 Tab ID 都增加忙碌引用；或者让 FXP 持有两个 TabCtx 的 `shared_ptr`。关闭任一相关 Tab 时都必须等待或明确取消任务。

---

### BUG-04 [严重 / 确定] SFTP 远端目录名可注入 shell 命令

**位置：**

- [craftFtp.cpp#L2776-L2781](file:///D:/craftFtp/craftFtp.cpp#L2776-L2781)
- [craftFtp.cpp#L4062-L4066](file:///D:/craftFtp/craftFtp.cpp#L4062-L4066)
- 已有的安全引用函数：[sftp.inc#L98-L113](file:///D:/craftFtp/sftp.inc#L98-L113)

**问题：**

目录大小功能直接执行：

```text
du -sk <目录> 2>/dev/null | head -1
```

目录没有进行 shell 引用。文件夹同步扫描还把 `rootDir` 放进双引号中的 `cd`，但 `$()`、反引号、变量展开等在双引号内仍会执行。

**触发与后果：**

用户在一个含恶意目录名的 SFTP 服务器上执行“目录大小”或文件夹同步时，目录名中的 `;`、`$()`、反引号、`|` 等可改变脚本语义，以当前 SSH 账号权限执行额外命令。远端文件名过滤主要用于 Windows 本地路径，不能消除该风险。

**建议：**

- 所有插入 shell 脚本的路径统一使用 `sftpShellQuote()`，不要只依赖双引号。
- 更好的方案是取消 shell 方案：目录大小通过 SFTP 递归 stat 计算，同步扫描通过 SFTP opendir/readdir 完成。
- 为 `du` 的参数增加 `--`，并固定脚本参数边界；但这不能替代引用。

---

## 二、高：文件损坏、错误成功、覆盖策略失效或安全确认串话

### BUG-05 [高 / 确定] 用户选择“覆盖”后，SFTP 与部分下载路径仍可能续传/追加旧文件

**位置：**

- [craftFtp.cpp#L2204-L2221](file:///D:/craftFtp/craftFtp.cpp#L2204-L2221)
- [craftFtp.cpp#L2243-L2267](file:///D:/craftFtp/craftFtp.cpp#L2243-L2267)
- [sftp.inc#L568-L596](file:///D:/craftFtp/sftp.inc#L568-L596)
- [sftp.inc#L643-L667](file:///D:/craftFtp/sftp.inc#L643-L667)
- [ftpengine.inc#L660-L685](file:///D:/craftFtp/ftpengine.inc#L660-L685)

**问题：**

覆盖对话框的答案只影响是否跳过、改名，没有把“本次必须从零覆盖”传给传输函数。传输函数仅根据全局 `g_resume` 和文件大小自行决定偏移。

**触发与后果：**

- SFTP 上传：旧远端文件比本地文件小时，即使用户明确选择覆盖，仍可能设置 `offset=knownRemote`，从旧文件尾部继续写。
- SFTP/FTP 下载：只要本地已有文件且大小小于预期，就可能 `REST`/seek 到本地大小并以追加模式打开；明确选择覆盖也不会先截断。
- 如果旧文件来自另一版本或另一内容，最终文件会由“旧内容前缀 + 新内容”拼接而成。

**建议：**

把冲突决策转换为本次任务的明确模式：`OVERWRITE`、`RESUME`、`SKIP`、`RENAME`。只有用户选择“续传”且一致性校验通过时才允许 offset；`OVERWRITE` 必须使用 `TRUNC/CREAT`、`wb`、`STOR`，并忽略全局自动续传。

---

### BUG-06 [高 / 确定] FTP 上传续传因漏传 `remoteSize` 实际不会触发

**位置：**

- 已查询远端大小：[craftFtp.cpp#L2195-L2203](file:///D:/craftFtp/craftFtp.cpp#L2195-L2203)
- 调用 `stor()` 漏传参数：[craftFtp.cpp#L2218-L2221](file:///D:/craftFtp/craftFtp.cpp#L2218-L2221)
- 续传条件：[ftpengine.inc#L780-L811](file:///D:/craftFtp/ftpengine.inc#L780-L811)

**问题：**

`runUpload()` 已通过 `ftp->remoteSize(dest)` 得到 `remoteSize`，但调用 `ftp->stor()` 时没有传给最后的 `knownRemote` 形参，因此其值恒为 0。`g_resume && knownRemote > 0` 永远不成立。

**后果：**

所有 FTP 上传都使用 `STOR` 从零覆盖，而不是预期的 `REST + APPE`。大文件中断后重传会浪费时间和带宽，并可能覆盖用户本想保留的部分内容。

**建议：**

调用改为传入 `remoteSize`。同时仅在用户选择续传、远端大小小于本地大小且远端修改时间/唯一标识匹配时使用；显式覆盖不得走该分支。

---

### BUG-07 [高 / 确定] WebDAV 上传完全绕过现有远端覆盖确认和自动改名策略

**位置：**

- [craftFtp.cpp#L2195-L2221](file:///D:/craftFtp/craftFtp.cpp#L2195-L2221)
- [webdav.inc#L305-L358](file:///D:/craftFtp/webdav.inc#L305-L358)

**问题：**

只有 SFTP 会列目录检查远端同名文件；FTP 分支调用 `SIZE`。WebDAV 没有专门的 `HEAD/PROPFIND` 存在性检查，而 `webdav.put()` 直接发送 `PUT`。

**后果：**

无论用户配置“询问、跳过、自动改名”，WebDAV 上传都会直接覆盖已有资源。`runUpload()` 中误调用的 FTP `SIZE` 也不能提供可靠的 WebDAV 冲突判断。

**建议：**

为 WebDAV 实现 `HEAD` 或 `PROPFIND Depth:0`，取得存在性、长度和修改时间，并复用统一冲突处理。服务器若不允许 `HEAD`，应使用 `PROPFIND`；无法确认时默认询问而不是直接覆盖。

---

### BUG-08 [高 / 确定] 目录下载生成的子任务在 UI 入队时重新绑定“当前活动 Tab”

**位置：**

- [craftFtp.cpp#L2678-L2704](file:///D:/craftFtp/craftFtp.cpp#L2678-L2704)
- [craftFtp.cpp#L8415-L8420](file:///D:/craftFtp/craftFtp.cpp#L8415-L8420)

**问题：**

工作线程发送的 `WM_APP_ADDDL` 负载只有路径、大小和 `parentId`，没有原任务的 `tabIdx/TabId`。UI 处理消息时使用 `g_port`，而 `enqueue()` 又取当前活动 Tab。

**触发与后果：**

递归列目录期间用户切换到另一个 Tab，后续文件入队后会绑定新的活动会话。结果可能从错误服务器下载同名路径，或在新 Tab 的凭据下失败。

**建议：**

`DD` 和 `WM_APP_ADDDL` 携带稳定 `TabId`（以及原 `port`，但 port 不应作为身份），`queueAdd/enqueue` 提供显式 Tab 参数，不允许在异步 UI 回调中读取当前活动 Tab。

---

### BUG-09 [高 / 确定] SFTP 下载提前 EOF、本地写入/关闭错误和上传读盘错误可能被记为成功

**位置：**

- [sftp.inc#L568-L628](file:///D:/craftFtp/sftp.inc#L568-L628)
- [sftp.inc#L673-L703](file:///D:/craftFtp/sftp.inc#L673-L703)
- 调用方固定传入 `knownSize=0`：[craftFtp.cpp#L2264-L2267](file:///D:/craftFtp/craftFtp.cpp#L2264-L2267)

**问题：**

下载循环把所有 `libssh2_sftp_read() == 0` 都当作正常 EOF，没有将最终字节数与 stat 得到的 `tsize` 比较；`fwrite` 虽然检查返回值，但 `ferror/fclose` 未检查。上传循环在 `fread` 返回 0 后也不检查 `ferror(fp)`，并忽略 `libssh2_sftp_close_handle()` 的失败。

**后果：**

网络中途结束、服务器提前关闭、磁盘写入/关闭失败或本地源文件读取错误时，函数仍可能返回 true，队列显示 `XS_DONE`，留下残缺的远端或本地文件。

**建议：**

- 下载结束后校验 `tsize` 已知时 `done == tsize`，并校验写入偏移、`fflush/fclose` 和 `ferror`。
- 上传检查 `ferror`、实际发送字节数、关闭句柄及服务器最终状态。
- 失败时保留明确的 `XS_ERROR`，按策略保留续传部分或删除临时文件，不能显示完成。

---

### BUG-10 [高 / 确定] WebDAV 下载忽略写盘失败，且调用方没有提供预期长度

**位置：**

- [webdav.inc#L266-L303](file:///D:/craftFtp/webdav.inc#L266-L303)
- [craftFtp.cpp#L2264-L2267](file:///D:/craftFtp/craftFtp.cpp#L2264-L2267)

**问题：**

`fwrite()` 的返回值被忽略，也没有检查 `ferror(fp)` 或 `fclose(fp)`。长度判断只有 `knownSize && done < knownSize`，而 `runDownload()` 对 WebDAV 固定传 0，函数本身也没有查询 `Content-Length`。

**后果：**

磁盘满、文件被锁定或写入失败时仍可能记录“Downloaded”并返回 true；若响应提前结束且 WinHTTP 未报告 `readErr`，也缺少预期长度兜底，残缺文件可能显示完成。

**建议：**

检查每次 `fwrite`、`ferror`、`fflush/fclose`；从 `Content-Length` 或之前的 `PROPFIND` 取得预期大小并校验。失败时删除未完成目标或显式保留为 `.part`，但不能标记成功。

---

### BUG-11 [高 / 条件性竞态] 并发 SFTP 主机密钥确认共用一个请求和答案，可能把 B 的决定应用到 A

**位置：**

- [sftp.inc#L170-L189](file:///D:/craftFtp/sftp.inc#L170-L189)
- [craftFtp.cpp#L933-L949](file:///D:/craftFtp/craftFtp.cpp#L933-L949)
- [craftFtp.cpp#L2136-L2158](file:///D:/craftFtp/craftFtp.cpp#L2136-L2158)

**问题：**

所有连接共用 `g_hkReq`、`g_hkAns`、`g_hkReqReady` 和 `g_hkAnsReady`，没有请求 ID 或每请求独立事件。后一个工作线程可能覆盖前一个请求；一次回答会唤醒多个等待者，它们又读取同一个答案。

**后果：**

两个 Tab/线程同时遇到未知主机密钥时，UI 可能显示 B 的指纹，而用户的“接受并记住”被 A 的等待线程读取；也可能出现事件复位丢失、连接卡住。该问题会削弱 SSH 主机密钥验证的安全意义。

**建议：**

参照已有的冲突对话框实现，改为请求队列：每个请求包含唯一 ID、独立手动复位事件和独立答案；UI 逐项处理。等待期间检查退出标志，退出时拒绝所有未完成请求。保存 known_hosts 时绑定该请求自己的 `hostPort/fingerprint`。

---

### BUG-12 [高 / 条件性竞态] 退出超时后仍可能关闭工作线程正在使用的互斥量和临界区

**位置：**

- [craftFtp.cpp#L8622-L8635](file:///D:/craftFtp/craftFtp.cpp#L8622-L8635)
- [craftFtp.cpp#L9043-L9048](file:///D:/craftFtp/craftFtp.cpp#L9043-L9048)
- [craftFtp.cpp#L2363-L2395](file:///D:/craftFtp/craftFtp.cpp#L2363-L2395)

**问题：**

控制 worker 只等待 2 秒，超时后仍关闭句柄；主机密钥等待没有退出唤醒。传输池首次等待超时会选择“泄漏池以避免 UAF”，但 `WinMain` 随后再次调用关闭函数，并在之后无条件 `DeleteCriticalSection(&g_xferCs)`。

**触发与后果：**

遇到不可快速中断的网络调用、阻塞的主机密钥确认或冲突对话框时，窗口/消息循环可能先退出，而工作线程仍存活。之后 `g_qMutex/g_qWake` 被关闭或 `g_xferCs` 被删除，存活线程继续入队、更新任务或进入临界区，可能造成句柄误用、堆损坏或退出崩溃。

**建议：**

- 退出时设置统一取消事件，唤醒冲突、主机密钥、定时等待和网络操作。
- 等待所有线程真正退出后再销毁同步对象。
- 如果选择“超时后泄漏相关状态并终止进程”，就必须保留这些对象且不再执行后续销毁，随后尽快 `ExitProcess`；不能一边泄漏线程池一边删除其临界区。

---

### BUG-13 [高 / 确定] 目录任务的 `pendingChildren` 生命周期不完整，空目录永久排队，重试会重复扣减

**位置：**

- [craftFtp.cpp#L6281-L6300](file:///D:/craftFtp/craftFtp.cpp#L6281-L6300)
- [craftFtp.cpp#L8305-L8335](file:///D:/craftFtp/craftFtp.cpp#L8305-L8335)
- [craftFtp.cpp#L2678-L2711](file:///D:/craftFtp/craftFtp.cpp#L2678-L2711)
- [interact.inc#L387-L402](file:///D:/craftFtp/interact.inc#L387-L402)

**问题：**

父任务只通过子任务终态聚合状态，但没有“扫描完成”和“目录结束”事件：

1. 空目录不会产生任何子任务，`pendingChildren == 0` 也不会收到终态，因此父目录一直保持排队/活动状态。
2. 子任务失败后重试会再次收到终态，但重试入队时没有重新增加 `pendingChildren`，导致重复扣减。
3. 扫描线程仍在递归添加文件时，早期子任务可能先把计数降到 0，使父目录提前显示完成。

**后果：**

目录状态可能永久不完成、提前完成，或在仍有重试任务运行时聚合为 DONE；队列进度和“全部传输结束”的判断不可信。

**建议：**

为目录任务建立显式状态机：`SCANNING -> QUEUED -> TRANSFERRING -> DONE/ERROR`。扫描结束登记已知子项总数；每次任务代次（首次/重试）只产生一次计数。空目录在扫描结束时直接完成。重试时增加待完成计数或使用唯一 attempt/generation ID，终态消息携带该代次。

---

### BUG-14 [高 / 确定] SFTP 和 WebDAV 使用 ANSI `fopen`，中文及其他非 ANSI 本地路径可能无法打开或写错位置

**位置：**

- [sftp.inc#L595-L596](file:///D:/craftFtp/sftp.inc#L595-L596)
- [sftp.inc#L637-L638](file:///D:/craftFtp/sftp.inc#L637-L638)
- [webdav.inc#L267-L268](file:///D:/craftFtp/webdav.inc#L267-L268)
- [webdav.inc#L311-L312](file:///D:/craftFtp/webdav.inc#L311-L312)
- FTP 已正确使用宽字符：[ftpengine.inc#L684-L686](file:///D:/craftFtp/ftpengine.inc#L684-L686)

**问题：**

项目内部路径采用 UTF-8，但这些函数直接调用 `fopen(const char*)`。Windows CRT 的 ANSI 路径按当前系统代码页解释，不等于 UTF-8。

**后果：**

中文、日文、Emoji 或其他不在当前 ANSI 代码页中的目录/文件名，可能表现为“cannot open”、下载失败；在某些字节组合下还可能被解释成另一个本地路径。FTP 路径已经使用 `_wfopen(utf8ToWide(...))`，说明这里属于遗漏。

**建议：**

所有本地文件打开统一使用 `_wfopen`/`_wopen` 和 `utf8ToWide`；同时排查 `GetFileAttributesExA`、`ShellExecuteExA` 等路径相关 API，逐步统一为宽字符。

---

### BUG-15 [高 / 条件性数据损坏] FTP 下载续传只看本地大小，不校验远端文件是否未变化

**位置：**

- [ftpengine.inc#L658-L685](file:///D:/craftFtp/ftpengine.inc#L658-L685)
- [ftpengine.inc#L745-L752](file:///D:/craftFtp/ftpengine.inc#L745-L752)

**问题：**

只要本地文件大小大于 0，且 `knownSize == 0` 或本地大小小于已知大小，就发送 `REST <本地大小>` 并追加。`knownSize` 为 0 时甚至不查询远端 `SIZE`，也不比较 `MDTM`、修改时间或文件唯一标识。

**触发与后果：**

- 远端文件在中断后被替换或编辑，仍按旧偏移拼接，得到损坏文件。
- 本地已有完整文件而远端大小未知时，也可能从文件末尾继续请求。
- 下载结束只检查控制连接的 `226/250`，不核对最终文件大小。

**建议：**

续传前获取远端 `SIZE` 和 `MDTM`（或支持时的 `MDTM`/hash），保存中断任务的远端长度、修改时间及本地偏移。信息不匹配时要求用户选择重下或改名；传输结束核对字节数，而不是只看 FTP 状态码。

---

### BUG-16 [高 / 确定] 已登录连接上切换 ASCII/Binary 不会重新发送 FTP `TYPE`

**位置：**

- 仅登录时设置一次：[ftpengine.inc#L535](file:///D:/craftFtp/ftpengine.inc#L535)
- 设置页直接修改全局模式：[craftFtp.cpp#L1864-L1868](file:///D:/craftFtp/craftFtp.cpp#L1864-L1868)
- 下载/上传按新值转换：[ftpengine.inc#L690-L711](file:///D:/craftFtp/ftpengine.inc#L690-L711)、[ftpengine.inc#L816-L833](file:///D:/craftFtp/ftpengine.inc#L816-L833)

**问题：**

`TYPE A/I` 只在 `connect_()` 登录后发送。设置对话框改变 `g_xferMode` 后，已有主连接和池连接不会重新同步服务器的传输类型，但客户端会立即按新模式做换行转换。

**后果：**

中途切换模式后可能出现重复 CRLF 转换、漏转换或二进制文件被破坏。不同池连接也可能保留各自登录时的旧 TYPE。

**建议：**

每次传输前在实际使用的控制连接上同步 `TYPE`，并检查响应；模式变化时将所有池连接标记为需要重新同步，或在连接对象中记录当前 TYPE，按需发送。

---

## 三、中：协议兼容性、WebDAV 功能和持久化缺陷

### BUG-17 [中高 / 确定] WebDAV 上传仍调用 FTP `SIZE`，并发传输还会先建立无用的 FTP 连接

**位置：**

- [craftFtp.cpp#L2197-L2203](file:///D:/craftFtp/craftFtp.cpp#L2197-L2203)
- [craftFtp.cpp#L2309-L2315](file:///D:/craftFtp/craftFtp.cpp#L2309-L2315)
- [craftFtp.cpp#L2218-L2221](file:///D:/craftFtp/craftFtp.cpp#L2218-L2221)

**问题：**

`runUpload()` 的 `else if(ftp)` 没有排除 WebDAV，因此 WebDAV 上传也会执行 `ftp->remoteSize(dest)`。`xferThreadMain()` 只把 SFTP 排除在 `xferGetConn()` 之外，WebDAV 在并发数大于 1 时同样会先尝试 FTP 登录。

**后果：**

WebDAV 传输可能多出无效 FTP 命令、连接延迟或登录失败日志；若同一主机恰好也提供 FTP，可能根据 FTP 的 `SIZE` 结果进行错误的冲突/续传判断。

**建议：**

按协议显式分支：SFTP 使用 stat，WebDAV 使用 HEAD/PROPFIND，只有 FTP 使用 `SIZE`。`xferGetConn()` 只允许 FTP/FTPS 调用。

---

### BUG-18 [中高 / 确定] WebDAV 不支持递归目录下载，却把目录任务交给 FTP 列表实现

**位置：**

- [craftFtp.cpp#L2688-L2700](file:///D:/craftFtp/craftFtp.cpp#L2688-L2700)
- WebDAV 已有列表能力：[webdav.inc#L147-L162](file:///D:/craftFtp/webdav.inc#L147-L162)

**问题：**

`WC_DOWNLOAD_DIR` 中只有 `g_useSftp ? sftpList() : g_ftp.list()`，没有 `g_useWebdav` 分支。

**后果：**

用户从 WebDAV 远程列表下载文件夹时，会尝试在未连接的 FTP 对象上列目录，最终只记录“Directory download failed to list”，无法下载任何子项。

**建议：**

增加 `g_useWebdav ? webdavList(...)` 分支，并复用同一递归扫描、稳定 Tab ID、目录计数和本地文件名过滤逻辑。

---

### BUG-19 [中 / 确定] 标准 EPSV 响应 `(|||port|)` 的端口解析错误

**位置：**

- [ftpengine.inc#L549-L578](file:///D:/craftFtp/ftpengine.inc#L549-L578)

**问题：**

代码取括号内第一个 `|` 与最后一个 `|` 之间的全部内容。对标准响应：

```text
229 Entering Extended Passive Mode (|||6446|)
```

得到的是 `||6446`，随后的纯数字检查失败。

**后果：**

标准 EPSV 无法使用。IPv4 通常还能回退 PASV；IPv6 在 EPSV 失败后直接拒绝数据连接，因此 IPv6 FTP 基本不可用。

**建议：**

按 RFC 2428 解析分隔符：取括号后的第一个字符作为分隔符，按“协议、IP、端口”字段位置提取端口；不要用首末分隔符之间的整段字符串。补充 `(|||6446|)`、`(|1|6446|)` 和非 `|` 分隔符测试。

---

### BUG-20 [中 / 条件性服务器行为] TLS 正常 `close_notify` 被当作接收错误，完整传输可能误报失败

**位置：**

- [ftps.inc#L529-L544](file:///D:/craftFtp/ftps.inc#L529-L544)
- [ftpengine.inc#L699-L751](file:///D:/craftFtp/ftpengine.inc#L699-L751)

**问题：**

`SEC_I_CONTEXT_EXPIRED` 虽然被允许提取 `SECBUFFER_DATA`，随后仍无条件 `return -1`，没有把 TLS `close_notify` 作为干净 EOF 处理。

**触发与后果：**

服务器在数据发送完毕后先发送 TLS 关闭通知时，数据通道可能设置 `recvFailed`。即使所有明文已收完、最终 FTP 应答为 226，也会被标记为下载失败。

**建议：**

先消费残余明文，再将 `SEC_I_CONTEXT_EXPIRED` 与超时、重置、解密失败区分：数据通道可作为正常 EOF；控制通道则标记连接不可复用并重连。增加“数据 + close_notify 同批到达”的测试。

---

### BUG-21 [中 / 确定] 修改或关闭主密码没有迁移、重写 SOCKS 密码配置

**位置：**

- [craftFtp.cpp#L1352-L1388](file:///D:/craftFtp/craftFtp.cpp#L1352-L1388)
- [craftFtp.cpp#L3912-L3939](file:///D:/craftFtp/craftFtp.cpp#L3912-L3939)
- SOCKS 配置加密保存逻辑：[craftFtp.cpp#L1731-L1746](file:///D:/craftFtp/craftFtp.cpp#L1731-L1746)
- `saveSessions()` 不包含 SOCKS：[craftFtp.cpp#L1482-L1533](file:///D:/craftFtp/craftFtp.cpp#L1482-L1533)

**问题：**

`mpMigrateForNewPassword()` 只处理会话、跳板和认证配置密码。修改/关闭主密码时只调用 `saveSessions()`，没有调用 `saveAppSettings()`，因此 `[socks] pass` 的旧密文既没有用旧密码解密，也没有用新密钥/DPAPI 重写。

**后果：**

重启并使用新主密码后，旧 SOCKS 密文可能无法解密，代理认证静默变回空密码；关闭主密码时也无法按预期迁移为 DPAPI。

**建议：**

迁移函数一并解密 `g_cfgSocksPassStored`，在提交新 verifier 前验证所有必填密文均可解密；新密钥生效后调用 `saveAppSettings()` 重写 SOCKS 配置。任一项失败都不得提交新主密码。

---

### BUG-22 [中 / 确定] 命令行多文件 `--exit` 只等待最后入队的任务，可能提前退出

**位置：**

- [craftFtp.cpp#L2411-L2431](file:///D:/craftFtp/craftFtp.cpp#L2411-L2431)
- [craftFtp.cpp#L8345-L8351](file:///D:/craftFtp/craftFtp.cpp#L8345-L8351)

**问题：**

批量上传保存的是最后一个任务 ID，`g_autorunUploadTotal/g_autorunUploadDone` 没有用于完成计数。并发传输时，最后入队的文件不一定最后完成。

**后果：**

若最后入队的小文件先完成，`--exit` 会立即关闭程序，而其他文件仍在传输，造成批处理结果不完整。

**建议：**

保存全部任务 ID 或按批次维护剩余计数；每个任务仅在首次进入终态时递减，全部完成后再退出。失败是否也允许退出应由明确的退出码/选项决定。

---

### BUG-23 [中 / 确定] SOCKS5 BIND 路径跳过认证协商

**位置：**

- CONNECT 的问候和认证：[socks.inc#L164-L181](file:///D:/craftFtp/socks.inc#L164-L181)
- BIND 建立连接后直接发请求：[socks.inc#L227-L254](file:///D:/craftFtp/socks.inc#L227-L254)

**问题：**

`socksBind()` 只调用 `socksDialProxy()` 建立到代理的 TCP 连接，没有执行 SOCKS5 方法协商和用户名/密码认证；CONNECT 路径中的认证逻辑没有复用。

**后果：**

在要求用户名/密码认证的 SOCKS5 代理上，FTP 主动模式的 BIND 请求会被拒绝，数据连接无法建立。

**建议：**

抽取统一的 `socks5Authenticate()`，CONNECT 与 BIND 共用；同时校验认证回复长度和失败码。

---

### BUG-24 [中 / 条件性协议时序] HTTP CONNECT 可能丢弃代理响应头之后的首批隧道数据

**位置：**

- [socks.inc#L54-L67](file:///D:/craftFtp/socks.inc#L54-L67)

**问题：**

一次 `recv()` 可能同时读到 `\r\n\r\n` 后的 FTP 220、SSH banner 或其他协议首包。函数解析完响应头后直接返回 socket，局部 `resp` 中头部之后的字节被销毁，没有交给后续读取层。

**后果：**

服务器主动发送 banner 的协议可能随机出现首行缺失、握手失败或命令失步。是否出现取决于代理和 TCP 分段，因此具有偶发性。

**建议：**

为代理 socket 增加接收缓冲，记录 header end 之后的余数字节，并让后续 `recvLine/readRaw/libssh2` 优先消费该缓冲；或者逐字节读取到响应头结束，避免预读，但性能较差。

---

### BUG-25 [中 / 确定] WebDAV PUT 的宽字符请求头长度仍使用 UTF-8 字节数

**位置：**

- [webdav.inc#L319-L322](file:///D:/craftFtp/webdav.inc#L319-L322)
- 同类问题已在普通 request 中修正：[webdav.inc#L102-L111](file:///D:/craftFtp/webdav.inc#L102-L111)

**问题：**

`WinHttpSendRequest` 的宽字符重载中，`cchHeaders` 应按宽字符数计算；这里传入的是 `auth.size()`，即 UTF-8 字节数，而实际字符串是 `wa`。

**后果：**

用户名或密码含中文等非 ASCII 字符时，长度偏大，可能导致 PUT 请求失败；极端情况下可能越过有效字符串范围读取。普通请求路径已使用 `wa.size()`，两处行为不一致。

**建议：**

改为 `(DWORD)wa.size()`，并让 GET/PUT 与普通 request 共用同一请求头构造函数。

---

### BUG-26 [中 / 确定] WebDAV PROPFIND 达到上限或读取中断后仍解析不完整响应并返回成功

**位置：**

- [webdav.inc#L119-L144](file:///D:/craftFtp/webdav.inc#L119-L144)
- [webdav.inc#L147-L161](file:///D:/craftFtp/webdav.inc#L147-L161)

**问题：**

响应达到 64 MiB 上限时直接 `break`；`WinHttpReadData` 失败也只是退出循环，没有向调用方传播“响应不完整”。只要 HTTP 状态为 207/200，`list()` 就继续解析并返回 `parseMultiStatus()` 的结果。

**后果：**

大目录或中断响应可能静默丢失文件/子目录，UI 却显示列表成功；后续同步、下载或删除可能基于不完整清单执行。

**建议：**

让 `request()` 返回完整的读取状态或设置 `truncated/readError`。未读到完整响应、达到上限或 XML 缺少闭合 `multistatus` 时，列表应失败并提示缩小范围/分页，而不是接受部分结果。

---

### BUG-27 [中 / 确定] 外部资源管理器复制后，旧的“剪切”状态仍会让普通粘贴变成移动并覆盖

**位置：**

- [interact.inc#L59-L72](file:///D:/craftFtp/interact.inc#L59-L72)
- [interact.inc#L97-L124](file:///D:/craftFtp/interact.inc#L97-L124)

**问题：**

`g_clipCut` 只在本程序复制/剪切及粘贴成功后改变，没有随系统剪贴板内容变化而失效。

**触发与后果：**

1. 在本程序按 Ctrl+X，设置 `g_clipCut=true`。
2. 在 Windows 资源管理器中按 Ctrl+C 复制另一批文件。
3. 回到本程序按 Ctrl+V。

新的 `CF_HDROP` 路径会与旧的 `g_clipCut=true` 组合，调用 `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING)`，把用户以为是“复制”的文件移动过来，并可能覆盖同名目标。

**建议：**

记录本次写入剪贴板时的序列号，并在粘贴前通过 `GetClipboardSequenceNumber()` 校验；序列号变化时清除剪切状态。更可靠的是读取剪贴板中的 `CFSTR_PREFERREDDROPEFFECT`/拖放移动标志，而不是长期使用进程内布尔值。

---

## 四、构建与测试现状

### 已执行

对当前最终磁盘版本执行了 MSVC `cl.exe /Zs` 语法检查，包含项目现有的 libssh2/zlib 头文件路径。结果：

- 未发现当前语法错误，检查命令成功结束。
- 仍有以下警告：
  - `gethostbyname`、`inet_addr` 等 Winsock 弃用 API；
  - `socks.inc` 中未使用局部变量；
  - `sftp.inc` 使用弃用的 `libssh2_session_callback_set`；
  - `craftFtp.cpp` 中 `LRESULT/LONG_PTR` 到较窄整型的转换；
  - 未启用 `/EHsc` 时的 C4530 警告。
- 审查过程中，`ftps.inc` 曾短暂出现未声明的 `renegRefused`；最终复核时该引用已从磁盘消失，因此**不计入当前缺陷清单**。

### 未执行 / 不能据此判断

- 未运行完整 `build.bat`、链接器、安装包构建或单元测试。
- 未连接真实 FTP/FTPS/SFTP/WebDAV 服务器做端到端复现。
- 未做并发关闭 Tab、主机密钥竞争、断网、磁盘写满、TLS `close_notify` 和代理分段抓包的动态验证。
- 因此，报告中的“确定”表示源码存在明确可达的错误逻辑，不表示每一项都已在运行时观察到；“条件性”项需要上述特定时序或环境。

### 建议的最小回归测试集

1. 两个 FTP Tab 使用不同账户，并发传输后核对服务器上的实际落点。
2. 排队后关闭/拖动 Tab、失败重试、目录扫描中切换 Tab。
3. 同名文件分别测试覆盖、续传、跳过、自动改名，覆盖 FTP/SFTP/WebDAV。
4. 远端目录名包含 `;$(touch ...)`、反引号、空格和单引号，验证命令不被执行且功能正常。
5. 中文路径、磁盘写满、服务器提前 EOF、传输中断重试及远端文件变化。
6. 两个 SFTP 连接同时首次确认主机密钥。
7. 空目录、嵌套目录、失败后重试的目录计数。
8. 标准 EPSV、IPv6、SOCKS5 认证 BIND、HTTP CONNECT 首批数据同包。
9. 修改/关闭主密码后重启，验证会话、跳板和 SOCKS 密码均可解密。
10. 多文件命令行 `--exit`，确认全部任务结束后才退出。

---

## 五、建议修复顺序

1. **先修可能传错服务器和命令注入：** BUG-01、02、03、04。
2. **再修数据正确性：** BUG-05、06、07、08、09、10、14、15、16、18。
3. **随后处理并发与退出安全：** BUG-11、12、13。
4. **最后清理协议兼容和持久化问题：** 其余条目，并为关键修复加入上述自动化或可重复的集成测试。
