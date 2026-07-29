# Git Manager

Git Manager 是一个基于 Qt 5.12.12/Qt Widgets 的跨平台 Git 图形管理工具，界面参考 VS Code 源代码管理区域，支持深色和浅色主题。

深色与浅色界面预览位于 `docs/screenshots/dark.png` 和 `docs/screenshots/light.png`。

## 当前功能

- 直接将所选工程文件夹初始化为 Git 仓库，仓库名取文件夹名，支持指定初始分支并可选生成 README.md。
- 使用 Git 2.7.4 可用的 `git status --porcelain -z`（porcelain v1）读取状态，支持中文、空格和特殊字符路径。
- 按冲突、暂存、更改、未跟踪文件分组显示。
- 单文件暂存、取消暂存、Diff、丢弃更改和打开所在目录。
- 全部暂存、全部取消暂存、提交、Fetch、Pull 和 Push。
- 主动新增或更新远端仓库，支持 HTTPS/SSH 地址和本地裸仓库目录；新增时不会自动推送。
- 创建、切换、删除分支，签出历史提交。
- 每次加载 100 条提交历史，显示作者、日期、装饰和合并节点。
- 创建工程目录外的裸仓库，添加 `lan-origin`，推送全部分支和标签，并将裸仓库 `HEAD` 设置为工程当前分支。
- SSH 克隆地址生成，以及只允许 clone/fetch/pull 的临时 `git daemon` 服务。
- SSH 克隆认证失败时弹出认证窗口，可使用账号密码/SSH Agent，或选择 OpenSSH 私钥后自动重试；加密私钥口令由掩码窗口获取。
- 保存部署记录，复制克隆地址，启动或停止只读服务。
- 底部可停靠 Git 终端：可输入 Git 命令，并实时显示界面操作、裸仓库部署和 git daemon 的命令、输出及退出码。
- 运行时切换深色/浅色主题并使用 `QSettings` 保存选择。

## 目录结构

```text
GitManager.pro                  qmake 工程
main.cpp                       程序入口
src/gitservice.*               异步 QProcess 命令执行层
src/gitrepositorymanager.*     仓库、状态、分支、提交和远程操作
src/filestatusmodel.*          文件状态树模型
src/commitmodel.*              提交历史模型
src/commitgraphdelegate.*      提交节点与连线绘制
src/createrepositorydialog.*   新建仓库参数与路径校验对话框
src/remoterepositorydialog.*   网络远端与本地裸仓库配置对话框
src/gitcommandlogger.*         全局 Git 命令与输出日志总线
src/gitterminalwidget.*        可停靠终端显示、输入和命令历史
src/barerepositorymanager.*    裸仓库创建和首次推送状态机
src/gitservermanager.*         临时只读 git daemon 生命周期
src/deploymentwizard.*         一键部署向导
src/deploymentsdialog.*        已部署仓库管理
src/platformutils.*            跨平台路径和程序检测
src/thememanager.*             深浅主题管理
resources/                     QSS 与应用图标
scripts/                       Windows/麒麟构建脚本
tests/                         Git 状态与裸仓库部署集成测试
```

## 主要 Git 命令

程序使用 `QProcess::setProgram()` 和 `setArguments()` 分开传递命令与参数，不经过 Shell 拼接。

```text
git status --porcelain -z -b --untracked-files=all
git add -A
git reset HEAD -- <path>
git diff --no-ext-diff --unified=3 [--cached] -- <path>
git commit -m <message>
git fetch --all --prune
git pull --ff-only
git push
git config --get remote.<name>.url
git remote add <name> <url>
git remote set-url <name> <url>
git push --set-upstream <name> <branch>
git for-each-ref --format=... refs/heads
git log --topo-order --pretty=format:... -n 100 --skip=<n>
git check-ref-format --branch <name>
git init
git symbolic-ref HEAD refs/heads/<name>
git init --bare <path>
git remote add lan-origin <bare-path>
git push lan-origin --all
git push lan-origin --tags
git --git-dir=<bare-path> symbolic-ref HEAD refs/heads/<current-branch>
git daemon --export-all --base-path=<root> ...
```

## Git 版本兼容

- 最低兼容目标为 Git 2.7.4，同时支持较新的 Git 版本。
- 状态读取固定采用向后稳定的 porcelain v1，不使用 Git 2.11 才加入的 porcelain v2。
- 远端地址统一使用 Git 2.7.4 已支持的 `git config --get remote.<name>.url` 查询，减少不同版本的接口差异。
- 分支、提交、合并、拉取、推送、裸仓库及 `git daemon` 流程只使用 Git 2.7.4 已具备的命令参数。

## 内置 Git 终端

- 终端默认停靠在主窗口底部，可通过“视图 > 终端”或 `Ctrl+反引号` 显示和隐藏。
- 可输入完整命令（如 `git status`），也可省略开头的 `git`（如 `status`）。
- 上、下方向键浏览最近 100 条命令；输入 `clear` 或 `cls` 可清空显示。
- 命令按参数列表直接传给 Git，不经过系统 Shell；支持单引号、双引号和带空格路径，但不执行管道、重定向或 `&&`。
- 每条命令的输出受 16 MB 上限保护，终端最多保留 10000 个文本块，避免长时间运行后无限占用内存。

## Windows 10 构建

1. 安装 Qt 5.12.12 与对应的 MinGW 或 MSVC 编译器。
2. 在 Qt 命令行中进入工程目录。
3. MinGW 构建：

```bat
qmake GitManager.pro CONFIG+=release
mingw32-make -j4
```

发布时执行：

```bat
windeployqt release\GitManager.exe
```

## 银河麒麟 V10/V4.0.3 构建

在目标系统安装 Qt 5.12.12 开发包、GCC、make 和 Git 2.7.4 或更高版本，然后执行：

```sh
qmake GitManager.pro CONFIG+=release
make -j4
```

V10 与 V4.0.3 应分别使用对应系统或兼容 SDK 构建。不要只在 V10 生成二进制后假设其可在 V4.0.3 运行，因为系统 glibc 和编译器运行库可能不兼容。

## 部署说明

- 工程目录始终保持普通工作仓库，裸仓库不会创建在工程目录内部。
- 临时服务默认只读，没有 `receive-pack`，B 电脑不能匿名 Push。
- 正式协作推送应使用系统管理员配置的 SSH Server、SSH Key 和防火墙策略。
- 本软件不保存密码，不静默提权，也不自动删除裸仓库数据。
- Windows 发布时需确认 Git 在 PATH 中；Linux 发布时需检查 Qt xcb 平台插件及其动态库依赖。

## 已知边界

- 提交图当前绘制主线与合并提示，不执行复杂的多泳道布局。
- 系统 SSH 服务的安装、启动和防火墙开放属于系统管理操作，软件只检查环境并生成地址。
- Diff 显示限制为 8 MB，未跟踪文本预览限制为 512 KB；限制只影响显示，不修改文件。
- 内置终端不是完整的系统 Shell，也不提供伪终端；Git/SSH 凭据由图形 AskPass 获取，交互式编辑器、分页器及其他终端程序仍应使用系统终端。

## 集成测试

`tests/GitManagerIntegrationTest.pro` 会创建临时仓库，验证在非空工程根目录生成 `.git`、保留已有文件、不生成同名二级目录，以及初始分支、README、porcelain v1 命令、中文/空格路径、暂存重命名、提交历史、终端命令解析与日志、裸仓库创建、分支推送和远程地址。测试只操作系统临时目录。
