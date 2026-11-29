import { Client } from '@modelcontextprotocol/sdk/client/index.js';
import { StdioClientTransport } from '@modelcontextprotocol/sdk/client/stdio.js';
import { StreamableHTTPClientTransport } from '@modelcontextprotocol/sdk/client/streamableHttp.js';
import { SSEClientTransport } from '@modelcontextprotocol/sdk/client/sse.js';
import { UnauthorizedError } from '@modelcontextprotocol/sdk/client/auth.js';
import type { OAuthClientProvider } from '@modelcontextprotocol/sdk/client/auth.js';
import {
  CallToolResultSchema,
  ToolListChangedNotificationSchema,
} from '@modelcontextprotocol/sdk/types.js';
import type {
  ListToolsResult,
  ListPromptsResult,
  ListResourcesResult,
} from '@modelcontextprotocol/sdk/types.js';
import { spawn, ChildProcess } from 'child_process';
import type { ChildProcessWithoutNullStreams } from 'child_process';
import { existsSync, mkdirSync, writeFileSync, readFileSync, unlinkSync, renameSync } from 'fs';
import { join, dirname } from 'path';
import { homedir } from 'os';
import type {
  MCPConfig, MCPConfigLocal, MCPConfigRemote,
  ServerStatus, AuthStatus, StoredAuth,
} from './types.js';

// ─── Auth credential storage ──────────────────────────────────────────

function getAuthPath(): string {
  const dir = join(homedir(), '.config', 'NewApp8', 'mcps');
  if (!existsSync(dir)) mkdirSync(dir, { recursive: true });
  return join(dir, 'mcp-auth.json');
}

function readAuthStore(): Record<string, StoredAuth> {
  try {
    const raw = readFileSync(getAuthPath(), 'utf-8');
    return JSON.parse(raw);
  } catch { return {}; }
}

function writeAuthStore(store: Record<string, StoredAuth>): void {
  const tmp = getAuthPath() + '.tmp';
  writeFileSync(tmp, JSON.stringify(store, null, 2), { mode: 0o600 });
  renameSync(tmp, getAuthPath());
}

// ─── MCP Client Manager ───────────────────────────────────────────────

interface ManagedClient {
  name: string;
  config: MCPConfig;
  client: Client;
  transport: StdioClientTransport | StreamableHTTPClientTransport | SSEClientTransport;
  process?: ChildProcess;
  status: ServerStatus;
}

export type StatusChangeCallback = (name: string, status: ServerStatus) => void;
export type ToolsChangedCallback = (name: string) => void;
export type AuthUrlCallback = (name: string, url: string, state: string) => void;

export class MCPService {
  private clients = new Map<string, ManagedClient>();
  private onStatusChange: StatusChangeCallback;
  private onToolsChanged: ToolsChangedCallback;
  private onAuthUrl: AuthUrlCallback;
  private pendingOAuth = new Map<string, { transport: StreamableHTTPClientTransport | SSEClientTransport; state: string }>();

  constructor(
    onStatusChange: StatusChangeCallback,
    onToolsChanged: ToolsChangedCallback,
    onAuthUrl: AuthUrlCallback,
  ) {
    this.onStatusChange = onStatusChange;
    this.onToolsChanged = onToolsChanged;
    this.onAuthUrl = onAuthUrl;
  }

  // ─── Status ───────────────────────────────────────────────────────

  getAllStatus(): Record<string, ServerStatus> {
    const result: Record<string, ServerStatus> = {};
    for (const [name, mc] of this.clients) {
      result[name] = mc.status;
    }
    return result;
  }

  getStatus(name: string): ServerStatus | undefined {
    return this.clients.get(name)?.status;
  }

  async toolsInfo(): Promise<Record<string, { client: string; name: string; description?: string; inputSchema?: unknown }[]>> {
    const result: Record<string, any[]> = {};
    for (const [name, mc] of this.clients) {
      if (mc.status.status !== 'connected') continue;
      try {
        const tools = await mc.client.listTools();
        result[name] = tools.tools.map(t => ({
          client: name,
          name: t.name,
          description: t.description,
          inputSchema: t.inputSchema,
        }));
      } catch { /* ignore */ }
    }
    return result;
  }

  async promptsInfo(): Promise<Record<string, { client: string; name: string; description?: string }[]>> {
    const result: Record<string, any[]> = {};
    for (const [name, mc] of this.clients) {
      if (mc.status.status !== 'connected') continue;
      try {
        const prompts = await mc.client.listPrompts();
        result[name] = prompts.prompts.map(p => ({
          client: name,
          name: p.name,
          description: p.description,
        }));
      } catch { /* ignore */ }
    }
    return result;
  }

  async resourcesInfo(): Promise<Record<string, { client: string; uri: string; name?: string; description?: string }[]>> {
    const result: Record<string, any[]> = {};
    for (const [name, mc] of this.clients) {
      if (mc.status.status !== 'connected') continue;
      try {
        const resources = await mc.client.listResources();
        result[name] = resources.resources.map(r => ({
          client: name,
          uri: r.uri,
          name: r.name,
          description: r.description,
        }));
      } catch { /* ignore */ }
    }
    return result;
  }

  // ─── Connect / Disconnect ─────────────────────────────────────────

  private setStatus(name: string, status: ServerStatus): void {
    const mc = this.clients.get(name);
    if (mc) mc.status = status;
    this.onStatusChange(name, status);
  }

  async connect(name: string, config: MCPConfig): Promise<void> {
    // Disconnect existing
    await this.disconnect(name);

    let transport: StdioClientTransport | StreamableHTTPClientTransport | SSEClientTransport;
    let childProc: ChildProcess | undefined;

    if (config.type === 'local') {
      const [cmd, ...args] = config.command;
      const env = { ...process.env, ...(config.environment || {}) } as Record<string, string>;
      childProc = spawn(cmd, args, {
        env,
        stdio: ['pipe', 'pipe', 'pipe'],
        shell: false,
      });
      transport = new StdioClientTransport({
        command: cmd,
        args,
        env,
      });
    } else {
      // Remote: try streamable HTTP first, fallback to SSE
      const headers = { ...(config.headers || {}) };
      const authStore = readAuthStore();
      const stored = authStore[name];
      let authProvider: OAuthClientProvider | undefined;

      if (config.oauth !== false && stored?.tokens) {
        authProvider = this.createOAuthProvider(name, config as MCPConfigRemote, stored);
      }

      try {
        transport = new StreamableHTTPClientTransport(new URL(config.url), {
          authProvider,
          ...(headers ? { headers: headers as Record<string, string> } : {}),
        } as any);
      } catch {
        transport = new SSEClientTransport(new URL(config.url), {
          authProvider,
          ...(headers ? { headers: headers as Record<string, string> } : {}),
        } as any);
      }
    }

    const client = new Client(
      { name: 'MVisionAI-MCP', version: '1.0.0' },
      {
        capabilities: {} as any,
        listChanged: {
          tools: { onChanged: () => this.onToolsChanged(name) },
          prompts: { onChanged: () => this.onToolsChanged(name) },
          resources: { onChanged: () => this.onToolsChanged(name) },
        },
      },
    );

    const mc: ManagedClient = { name, config, client, transport, process: childProc, status: { status: 'connecting' } };
    this.clients.set(name, mc);
    this.setStatus(name, { status: 'connecting' });

    try {
      // Handle OAuth if transport throws UnauthorizedError
      if (config.type === 'remote' && config.oauth !== false) {
        try {
          await client.connect(transport);
        } catch (err: any) {
          if (err instanceof UnauthorizedError || (err?.message && err.message.includes('Unauthorized'))) {
            this.pendingOAuth.set(name, { transport: transport as any, state: crypto.randomUUID() });
            this.setStatus(name, { status: 'needs_auth' });
            // Start auth flow automatically
            const authUrl = await this.startAuthFlow(name, config as MCPConfigRemote);
            this.onAuthUrl(name, authUrl, this.pendingOAuth.get(name)!.state);
            return;
          }
          throw err;
        }
      } else {
        await client.connect(transport);
      }

      this.setStatus(name, { status: 'connected' });

      // Subscribe to other notifications
      (client as any).onnotification = (notification: any) => {
        if (notification?.method === 'notifications/tools/list_changed') {
          this.onToolsChanged(name);
        }
      };
    } catch (err: any) {
      const errorMsg = err?.message || String(err);
      this.setStatus(name, { status: 'failed', error: errorMsg });
      // Cleanup
      this.clients.delete(name);
      childProc?.kill();
    }
  }

  async disconnect(name: string): Promise<void> {
    const mc = this.clients.get(name);
    if (!mc) return;
    try {
      await mc.client.close();
    } catch { /* ignore */ }
    if (mc.process) {
      try {
        mc.process.kill();
      } catch { /* ignore */ }
    }
    this.clients.delete(name);
    this.setStatus(name, { status: 'disconnected' });
  }

  async callTool(clientName: string, toolName: string, args: Record<string, unknown>): Promise<unknown> {
    const mc = this.clients.get(clientName);
    if (!mc || mc.status.status !== 'connected') {
      throw new Error(`MCP server "${clientName}" is not connected`);
    }
    const result = await mc.client.callTool(
      { name: toolName, arguments: args },
      CallToolResultSchema,
      { timeout: mc.config.timeout || 30000 },
    );
    return result;
  }

  async getPrompt(clientName: string, promptName: string, args?: Record<string, string>): Promise<unknown> {
    const mc = this.clients.get(clientName);
    if (!mc || mc.status.status !== 'connected') {
      throw new Error(`MCP server "${clientName}" is not connected`);
    }
    return await mc.client.getPrompt({ name: promptName, arguments: args });
  }

  async readResource(clientName: string, uri: string): Promise<unknown> {
    const mc = this.clients.get(clientName);
    if (!mc || mc.status.status !== 'connected') {
      throw new Error(`MCP server "${clientName}" is not connected`);
    }
    return await mc.client.readResource({ uri });
  }

  // ─── OAuth ─────────────────────────────────────────────────────────

  private createOAuthProvider(name: string, config: MCPConfigRemote, stored: StoredAuth): OAuthClientProvider {
    const oauthCfg = config.oauth && typeof config.oauth === 'object' ? config.oauth : undefined;
    const redirectUri = oauthCfg?.redirectUri || 'http://127.0.0.1:19876/mcp/oauth/callback';
    const provider = {
      clientMetadata: () => Promise.resolve({
        redirect_uris: [redirectUri],
        client_name: 'MVisionAI',
        client_uri: 'https://mvision.ai',
      }),
      clientInformation: () => {
        if (stored.clientInfo) {
          return Promise.resolve({
            client_id: stored.clientInfo.clientId,
            client_secret: stored.clientInfo.clientSecret,
          } as any);
        }
        return Promise.resolve(undefined);
      },
      saveClientInformation: async (info: any) => {
        const store = readAuthStore();
        store[name] = store[name] || {};
        store[name].clientInfo = {
          clientId: info.client_id,
          clientSecret: info.client_secret,
          clientIdIssuedAt: info.client_id_issued_at,
          clientSecretExpiresAt: info.client_secret_expires_at,
        };
        store[name].serverUrl = config.url;
        writeAuthStore(store);
      },
      tokens: () => {
        const store = readAuthStore();
        const entry = store[name];
        if (entry?.tokens) {
          return Promise.resolve({
            access_token: entry.tokens.accessToken,
            refresh_token: entry.tokens.refreshToken,
            expires_in: entry.tokens.expiresAt ? Math.max(0, Math.floor((entry.tokens.expiresAt * 1000 - Date.now()) / 1000)) : undefined,
            scope: entry.tokens.scope,
            token_type: 'Bearer',
          } as any);
        }
        return Promise.resolve(undefined);
      },
      saveTokens: async (tokens: any) => {
        const store = readAuthStore();
        store[name] = store[name] || {};
        store[name].tokens = {
          accessToken: tokens.access_token,
          refreshToken: tokens.refresh_token,
          expiresAt: tokens.expires_in ? Math.floor(Date.now() / 1000) + tokens.expires_in : undefined,
          scope: tokens.scope,
        };
        store[name].serverUrl = config.url;
        writeAuthStore(store);
      },
      redirectToAuthorization: async (url: URL) => {
        this.onAuthUrl(name, url.toString(), this.pendingOAuth.get(name)?.state || '');
      },
      saveCodeVerifier: async (verifier: string) => {
        const store = readAuthStore();
        store[name] = store[name] || {};
        store[name].codeVerifier = verifier;
        writeAuthStore(store);
      },
      codeVerifier: async () => {
        const store = readAuthStore();
        return store[name]?.codeVerifier || '';
      },
      saveState: async (state: string) => {
        const store = readAuthStore();
        store[name] = store[name] || {};
        store[name].oauthState = state;
        writeAuthStore(store);
      },
      state: async () => {
        const store = readAuthStore();
        return store[name]?.oauthState || '';
      },
      invalidateCredentials: async (reason: string) => {
        const store = readAuthStore();
        if (reason === 'all') {
          delete store[name];
        } else if (reason === 'client') {
          if (store[name]) delete store[name].clientInfo;
        } else if (reason === 'tokens') {
          if (store[name]) delete store[name].tokens;
        }
        writeAuthStore(store);
      },
    };
    return provider as unknown as OAuthClientProvider;
  }

  private async startAuthFlow(name: string, config: MCPConfigRemote): Promise<string> {
    const store = readAuthStore();
    const stored = store[name] || {};
    const provider = this.createOAuthProvider(name, config, stored);

    const headers = { ...(config.headers || {}) };
    let transport: StreamableHTTPClientTransport | SSEClientTransport;
    try {
      transport = new StreamableHTTPClientTransport(new URL(config.url), {
        authProvider: provider,
        ...(headers ? { headers } : {}),
      } as any) as any;
    } catch {
      transport = new SSEClientTransport(new URL(config.url), {
        authProvider: provider,
        ...(headers ? { headers } : {}),
      } as any) as any;
    }
    this.pendingOAuth.set(name, { transport, state: crypto.randomUUID() });

    // This will trigger redirectToAuthorization which sends authUrl event
    const client = new Client(
      { name: 'MVisionAI-MCP', version: '1.0.0' },
      { capabilities: {} } as any,
    );

    try {
      // Attempt connection - this triggers OAuth flow
      const connectPromise = client.connect(transport);
      // Wait briefly for OAuth to trigger
      await Promise.race([
        connectPromise,
        new Promise(resolve => setTimeout(resolve, 2000)),
      ]);
    } catch {
      // Expected when OAuth is needed
    }

    // The auth URL should have been sent via onAuthUrl callback
    // Return the stored state for verification
    return this.pendingOAuth.get(name)?.state || '';
  }

  async finishAuth(name: string, code: string, state: string): Promise<{ status: ServerStatus; error?: string }> {
    const pending = this.pendingOAuth.get(name);
    if (!pending) {
      return { status: { status: 'failed', error: 'No pending OAuth flow' } };
    }
    if (pending.state !== state) {
      return { status: { status: 'failed', error: 'State mismatch - possible CSRF' } };
    }

    try {
      await (pending.transport as any).finishAuth(code);
      this.pendingOAuth.delete(name);
      // 保存 config 后再 reconnect（disconnect 会删除 clients 中的条目）
      const config = this.clients.get(name)?.config;
      await this.disconnect(name);
      if (config) {
        await this.connect(name, config);
      }
      return { status: this.getStatus(name) || { status: 'connected' } };
    } catch (err: any) {
      const errorMsg = err?.message || String(err);
      return { status: { status: 'failed', error: errorMsg } };
    }
  }

  async getAuthStatus(name: string): Promise<AuthStatus> {
    const store = readAuthStore();
    const entry = store[name];
    if (!entry || !entry.tokens) return 'none';
    if (entry.tokens.expiresAt && Date.now() > entry.tokens.expiresAt * 1000) return 'expired';
    if (entry.clientInfo?.clientSecretExpiresAt && Date.now() > entry.clientInfo.clientSecretExpiresAt * 1000) {
      return 'needs_client_registration';
    }
    return 'authenticated';
  }

  async removeAuth(name: string): Promise<void> {
    const store = readAuthStore();
    delete store[name];
    writeAuthStore(store);
  }

  async supportsOAuth(name: string): Promise<boolean> {
    const mc = this.clients.get(name);
    if (!mc || mc.config.type !== 'remote') return false;
    return (mc.config as MCPConfigRemote).oauth !== false;
  }

  hasStoredTokens(name: string): boolean {
    const store = readAuthStore();
    return !!store[name]?.tokens;
  }

  // ─── Cleanup ───────────────────────────────────────────────────────

  async shutdown(): Promise<void> {
    for (const name of this.clients.keys()) {
      await this.disconnect(name);
    }
  }
}
