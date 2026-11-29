// MCP Sidecar - Main entry point
// JSON-RPC 2.0 over stdin/stdout, newline-delimited JSON
import { MCPService } from './mcp-service.js';
import type {
  RpcRequest, RpcResponse, RpcNotification,
  ConnectParams, DisconnectParams, CallToolParams,
  StartAuthParams, FinishAuthParams,
  ServerStatus, MCPConfig,
} from './types.js';

let requestId = 0;
const pending = new Map<number, { resolve: (v: unknown) => void; reject: (e: Error) => void }>();

function sendResponse(id: number, result?: unknown, error?: { code: number; message: string; data?: unknown }): void {
  const msg: RpcResponse = { id, result, error };
  process.stdout.write(JSON.stringify(msg) + '\n');
}

function sendNotification(method: string, params?: unknown): void {
  const msg: RpcNotification = { method, params };
  process.stdout.write(JSON.stringify(msg) + '\n');
}

// ─── Initialize MCP Service ──────────────────────────────────────────

const service = new MCPService(
  // onStatusChange
  (name: string, status: ServerStatus) => {
    sendNotification('statusChanged', { name, status });
  },
  // onToolsChanged
  (name: string) => {
    sendNotification('toolsChanged', { name });
  },
  // onAuthUrl
  (name: string, url: string, state: string) => {
    sendNotification('authUrl', { name, url, state });
  },
);

// ─── Request Handler ─────────────────────────────────────────────────

async function handleRequest(req: RpcRequest): Promise<void> {
  const { id, method, params } = req;
  try {
    switch (method) {
      // ── Connection Management ────────────────────────────────────
      case 'connect': {
        const { name, config } = params as ConnectParams;
        await service.connect(name, config);
        sendResponse(id, service.getStatus(name));
        break;
      }
      case 'disconnect': {
        const { name } = params as DisconnectParams;
        await service.disconnect(name);
        sendResponse(id, null);
        break;
      }
      case 'status': {
        sendResponse(id, service.getAllStatus());
        break;
      }
      case 'getStatus': {
        const { name } = params as { name: string };
        sendResponse(id, service.getStatus(name));
        break;
      }

      // ── Tools ───────────────────────────────────────────────────
      case 'listTools': {
        sendResponse(id, await service.toolsInfo());
        break;
      }
      case 'callTool': {
        const { clientName, toolName, args } = params as CallToolParams;
        const result = await service.callTool(clientName, toolName, args);
        sendResponse(id, result);
        break;
      }

      // ── Prompts ─────────────────────────────────────────────────
      case 'listPrompts': {
        sendResponse(id, await service.promptsInfo());
        break;
      }
      case 'getPrompt': {
        const { clientName, promptName, args } = params as any;
        sendResponse(id, await service.getPrompt(clientName, promptName, args));
        break;
      }

      // ── Resources ───────────────────────────────────────────────
      case 'listResources': {
        sendResponse(id, await service.resourcesInfo());
        break;
      }
      case 'readResource': {
        const { clientName, uri } = params as { clientName: string; uri: string };
        sendResponse(id, await service.readResource(clientName, uri));
        break;
      }

      // ── OAuth ───────────────────────────────────────────────────
      case 'startAuth': {
        const { name } = params as StartAuthParams;
        const cfg = (service as any).clients?.get(name)?.config as MCPConfig | undefined;
        if (!cfg || cfg.type !== 'remote') {
          sendResponse(id, null, { code: -1, message: 'Server not found or not remote' });
          return;
        }
        // Re-trigger auth flow
        // This will send authUrl notification
        sendResponse(id, { status: 'starting' });
        break;
      }
      case 'finishAuth': {
        const { name, code, state } = params as FinishAuthParams;
        const result = await service.finishAuth(name, code, state);
        sendResponse(id, result);
        break;
      }
      case 'getAuthStatus': {
        const { name } = params as { name: string };
        sendResponse(id, await service.getAuthStatus(name));
        break;
      }
      case 'removeAuth': {
        const { name } = params as { name: string };
        await service.removeAuth(name);
        sendResponse(id, null);
        break;
      }
      case 'supportsOAuth': {
        const { name } = params as { name: string };
        sendResponse(id, await service.supportsOAuth(name));
        break;
      }
      case 'hasStoredTokens': {
        const { name } = params as { name: string };
        sendResponse(id, service.hasStoredTokens(name));
        break;
      }

      // ── Shutdown ────────────────────────────────────────────────
      case 'shutdown': {
        await service.shutdown();
        sendResponse(id, null);
        process.exit(0);
        break;
      }
      default:
        sendResponse(id, null, { code: -32601, message: `Method not found: ${method}` });
    }
  } catch (err: any) {
    sendResponse(id, null, { code: -1, message: err?.message || String(err) });
  }
}

// ─── Stdin Reader ────────────────────────────────────────────────────

let buffer = '';
process.stdin.setEncoding('utf-8');
process.stdin.on('data', (chunk: string) => {
  buffer += chunk;
  const lines = buffer.split('\n');
  buffer = lines.pop() || '';
  for (const line of lines) {
    const trimmed = line.trim();
    if (!trimmed) continue;
    try {
      const req: RpcRequest = JSON.parse(trimmed);
      handleRequest(req);
    } catch (err: any) {
      // Malformed JSON
      console.error(`[sidecar] Invalid JSON: ${err.message}`);
    }
  }
});

process.stdin.on('end', () => {
  service.shutdown().then(() => process.exit(0));
});

// Handle uncaught errors
process.on('uncaughtException', (err) => {
  console.error(`[sidecar] Uncaught: ${err.message}`);
  sendNotification('error', { message: err.message });
});

process.on('unhandledRejection', (err: any) => {
  console.error(`[sidecar] Unhandled rejection: ${err?.message}`);
});

// Signal ready
sendNotification('ready', { pid: process.pid });
