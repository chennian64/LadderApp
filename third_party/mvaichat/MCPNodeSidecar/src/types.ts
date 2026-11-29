// MCP Sidecar - Type definitions for IPC protocol
// JSON-RPC 2.0 over stdin/stdout, newline-delimited

export interface MCPConfigLocal {
  type: 'local';
  command: string[];
  environment?: Record<string, string>;
  enabled?: boolean;
  timeout?: number;
}

export interface MCPConfigRemote {
  type: 'remote';
  url: string;
  enabled?: boolean;
  headers?: Record<string, string>;
  oauth?: MCPOAuthConfig | false;
  timeout?: number;
}

export interface MCPOAuthConfig {
  clientId?: string;
  clientSecret?: string;
  scope?: string;
  redirectUri?: string;
}

export type MCPConfig = MCPConfigLocal | MCPConfigRemote;

export type ServerStatus =
  | { status: 'connected' }
  | { status: 'disabled' }
  | { status: 'failed'; error: string }
  | { status: 'needs_auth' }
  | { status: 'connecting' }
  | { status: 'disconnected' };

export type AuthStatus = 'none' | 'needs_client_registration' | 'needs_auth' | 'authenticated' | 'expired';

export interface StoredAuth {
  tokens?: {
    accessToken: string;
    refreshToken?: string;
    expiresAt?: number;
    scope?: string;
  };
  clientInfo?: {
    clientId: string;
    clientSecret?: string;
    clientIdIssuedAt?: number;
    clientSecretExpiresAt?: number;
  };
  codeVerifier?: string;
  oauthState?: string;
  serverUrl?: string;
}

// JSON-RPC messages
export interface RpcRequest {
  id: number;
  method: string;
  params?: unknown;
}

export interface RpcResponse {
  id: number;
  result?: unknown;
  error?: { code: number; message: string; data?: unknown };
}

export interface RpcNotification {
  method: string;
  params?: unknown;
}

// IPC Methods
export interface ConnectParams { name: string; config: MCPConfig }
export interface DisconnectParams { name: string }
export interface CallToolParams { clientName: string; toolName: string; args: Record<string, unknown> }
export interface StartAuthParams { name: string }
export interface FinishAuthParams { name: string; code: string; state: string }

// Events sent from sidecar to host
export interface StatusChangedEvent { name: string; status: ServerStatus }
export interface ToolsChangedEvent { name: string }
export interface AuthUrlEvent { name: string; url: string; state: string }
