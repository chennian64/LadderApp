# MCPNodeSidecar（Node.js MCP Sidecar 进程）

MCPNodeSidecar 是 MVisionFlow AI 助手（MVAIChat）配套的 **Node.js MCP 客户端 sidecar 进程**。C++ 主程序通过 `QProcess` 启动它，由它在进程内管理多个 MCP（Model Context Protocol）服务器连接（本地 stdio 或远程 HTTP/SSE），并向上层（C++/UI）暴露统一的 JSON-RPC 接口。

> `node_modules/`、`dist/` 为依赖与构建产物，不计入本文档。

## 一、技术栈

| 项 | 内容 |
|---|---|
| 运行时 | Node.js 22（打包目标 `node22-win-x64`） |
| 语言 | TypeScript 5.7（ES2022 目标，ESM 模块 `"type": "module"`） |
| MCP SDK | `@modelcontextprotocol/sdk` ^1.13.0（Client / stdio / streamableHttp / sse / auth） |
| 其他依赖 | `open` ^10.1.0（OAuth 授权时打开系统浏览器） |
| 打包工具链 | tsc（编译）→ esbuild（bundle 为单文件 `dist/bundle.cjs`）→ pkg（打包为独立 exe `dist/mcp-sidecar.exe`） |

## 二、目录结构

```
MCPNodeSidecar/
├── package.json          # 包定义与构建脚本（build / bundle / pkg / start）
├── package-lock.json     # 依赖锁定
├── tsconfig.json         # TypeScript 编译配置（outDir: dist, rootDir: src, strict）
├── src/
│   ├── index.ts          # 进程入口：stdin/stdout JSON-RPC 2.0 服务器与请求分发
│   ├── mcp-service.ts    # MCPService：MCP 客户端管理（连接/工具/提示/资源/OAuth）
│   └── types.ts          # 进程间协议类型定义（RpcRequest/Response、MCPConfig、状态等）
├── test_connect.json     # 测试用 MCP 服务器配置样例（connect 请求参数）
├── test_input.json       # 测试输入样例（JSON-RPC 请求序列）
└── test_list.json        # 测试用工具列表请求样例
```

## 三、构建方式

```bash
npm install        # 安装依赖（首次）
npm run build      # tsc 编译 src/*.ts → dist/*.js
npm run bundle     # tsc + esbuild 打包为 dist/bundle.cjs（单文件、CJS、platform=node）
npm run pkg        # bundle 后用 pkg 打包为 dist/mcp-sidecar.exe（node22-win-x64）
npm run start      # 直接运行 node dist/index.js（开发调试）
npm run start:bundle   # 运行 node dist/bundle.cjs
```

产物按“开发 / 单文件 / 独立可执行”三级递进：

1. `dist/index.js`（+ 依赖 node_modules）——开发期运行；
2. `dist/bundle.cjs`——esbuild 单文件打包，仍需 node 解释器；
3. `dist/mcp-sidecar.exe`——pkg 打包的独立可执行文件，**随主程序发布**。

## 四、与 C++ 侧的通信方式

### 4.1 进程启动（C++ 侧 `MVAIChat/MCPNodeBridge.cpp`）

- `MCPNodeBridge::startSidecar()` 用 `QProcess` 启动 sidecar，工作目录设为 sidecar 所在目录；
- **可执行文件搜索顺序**（相对主程序目录 `appDir`）：
  1. `appDir/mcp-sidecar/mcp-sidecar.exe`
  2. `appDir/mcp-sidecar.exe`
  3. `appDir/mcp-sidecar/bundle.cjs`（以 node 运行，node 搜索顺序：`node` → `node.exe` → `appDir/node/node.exe`）
  4. `appDir/bundle.cjs`
- 找不到任何文件则发出 `sidecarError("MCP sidecar not found")`；启动超时（5 秒）同样报错。

### 4.2 传输协议

- **JSON-RPC 2.0 over stdin/stdout，换行分隔（newline-delimited JSON）**：C++ 每发一行一个 JSON 请求，sidecar 每响应一行 JSON。
- stdout 专用于协议消息；stderr 用于日志（sidecar 的 `console.error` 输出被 C++ 侧解析为 `sidecarLog` 信号，日志行以 `[sidecar]` 前缀呈现）。
- 请求带自增 `id`，响应 `{ id, result, error }` 按 id 配对；sidecar 侧维护 `pending` 表做异步处理。

### 4.3 C++ → sidecar 请求方法

| 方法 | 参数 | 功能 |
|---|---|---|
| `connect` | `{ name, config }` | 连接一个 MCP 服务器（config 为本地命令或远程 URL） |
| `disconnect` | `{ name }` | 断开指定服务器 |
| `status` / `getStatus` | `{}` / `{ name }` | 查询全部/单个服务器状态 |
| `listTools` | — | 列出所有已连接服务器的工具（合并） |
| `callTool` | `{ clientName, toolName, args }` | 调用指定服务器的工具 |
| `listPrompts` / `getPrompt` | `{ clientName, promptName, args }` | 提示词能力 |
| `listResources` / `readResource` | `{ clientName, uri }` | 资源能力 |
| `startAuth` / `finishAuth` / `getAuthStatus` / `removeAuth` / `supportsOAuth` / `hasStoredTokens` | 见 `src/types.ts` | OAuth 授权流程（远程服务器） |
| `shutdown` | — | 优雅关闭全部连接并退出进程（exit 0） |

### 4.4 sidecar → C++ 通知（无 id）

| 通知 | 参数 | 含义 |
|---|---|---|
| `ready` | `{ pid }` | sidecar 启动就绪，C++ 侧据此发出 `sidecarReady(pid)` |
| `statusChanged` | `{ name, status }` | 某服务器状态变化（connected/failed/needs_auth/…） |
| `toolsChanged` | `{ name }` | 某服务器工具列表变更 |
| `authUrl` | `{ name, url, state }` | 需要打开浏览器完成 OAuth 授权 |
| `error` | `{ message }` | sidecar 内部未捕获异常 |

### 4.5 进程退出

- 正常退出：C++ 发 `shutdown` 请求，sidecar 关闭全部连接后 `process.exit(0)`；
- C++ 侧 `stopSidecar()` 先发 shutdown 并等待 3 秒，超时则 kill（再等 2 秒）；
- stdin 关闭（宿主退出）时 sidecar 自行清理连接并退出；
- sidecar 异常退出时 C++ 侧 `onProcessFinished` 发出 `sidecarStopped` 信号。

### 4.6 鉴权信息存储（sidecar 内部）

OAuth 令牌存储于用户目录：`~/.config/NewApp8/mcps/mcp-auth.json`（写入采用临时文件 + rename 原子替换，文件权限 0600）。

### 4.7 MCP 服务器类型（`src/types.ts` 中 `MCPConfig`）

- **local**：`{ type: 'local', command: string[], environment?, timeout? }` —— sidecar 用 `spawn` 以 stdio 传输启动本地 MCP 服务器进程；
- **remote**：`{ type: 'remote', url, headers?, oauth?, timeout? }` —— 通过 Streamable HTTP 或 SSE 传输连接远程 MCP 服务器，支持 OAuth。

## 五、维护约定

- 协议类型（`src/types.ts`）是 C++ 侧 `MCPNodeBridge`/`MCPManager` 与前端 UI 的契约，改动字段须同步 `MVAIChat` 的 JSON 解析与前端 `assistant-ui-build` 的 MCP 配置界面。
- 发布流程：`npm run pkg` 生成 `dist/mcp-sidecar.exe`，部署到主程序同级 `mcp-sidecar/` 目录（见 4.1 搜索顺序）。
