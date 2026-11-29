# -*- coding: utf-8 -*-
"""Verify image/multimedia formats across the three providers.

Input sources:
  A. user pasted image -> stored as content array [{type:"image_url", image_url:{url:dataUrl}}]
     (AIChatDialog.cpp:1115)
  B. MCP tool image -> stored as _mcp_images=[{data, mimeType}] (ToolExecutionDispatcher.cpp:1056)

Per-API expectations:
  OpenAI chat:        {type:"image_url", image_url:{url}}        (passed through)
  OpenAI Responses:   {type:"input_image", image_url:"data:..."} (string url)
  Anthropic:          {type:"image", source:{type:"base64", media_type, data}} (or url source)
"""

PNG = "data:image/png;base64,iVBORw0KGgo="


def openai_normalize_user_content(content):
    """Mirror OpenAIProvider::normalizeMessages: user content passed through unchanged."""
    return content


def responses_normalize_user_content(content):
    """Mirror OpenAIResponsesProvider::normalizeMessages user branch (L274-296)."""
    converted = []
    for p in content:
        t = p.get("type")
        if t == "image_url":
            url = (p.get("image_url") or {}).get("url") or ""
            if url:
                converted.append({"type": "input_image", "image_url": url})
        elif t == "text":
            converted.append({"type": "input_text", "text": p.get("text") or ""})
        else:
            converted.append(p)
    return converted


def anthropic_normalize_user_content(content):
    """Mirror AnthropicProvider::normalizeMessages image_url branch (L352-386)."""
    allowed = {"image/jpeg", "image/png", "image/gif", "image/webp"}
    out = []
    for p in content:
        t = p.get("type")
        if t == "text":
            out.append(p)
        elif t == "image_url":
            url = (p.get("image_url") or {}).get("url") or ""
            if url.startswith("data:"):
                semi, comma = url.index(";"), url.index(",")
                media_type, data = url[5:semi], url[comma + 1:]
                if media_type in allowed:
                    out.append({"type": "image",
                                "source": {"type": "base64", "media_type": media_type, "data": data}})
            else:
                out.append({"type": "image", "source": {"type": "url", "url": url}})
        else:
            out.append(p)
    return out


def mcp_to_openai(imgs):
    return [{"type": "image_url", "image_url": {"url": f"data:{im['mimeType']};base64,{im['data']}"}} for im in imgs]


def mcp_to_responses(imgs):
    return [{"type": "input_image", "image_url": f"data:{im['mimeType']};base64,{im['data']}"} for im in imgs]


def mcp_to_anthropic(imgs):
    allowed = {"image/jpeg", "image/png", "image/gif", "image/webp"}
    out = []
    for im in imgs:
        if im["mimeType"] not in allowed:
            continue
        out.append({"type": "image",
                    "source": {"type": "base64", "media_type": im["mimeType"], "data": im["data"]}})
    return out


def main():
    user_content = [{"type": "text", "text": "look"}, {"type": "image_url", "image_url": {"url": PNG}}]
    mcp_images = [{"data": "aGVsbG8=", "mimeType": "image/png"}]

    # A. user pasted image
    assert openai_normalize_user_content(user_content) == user_content
    print("OK OpenAI:     user image passed through as image_url:{url}")

    r = responses_normalize_user_content(user_content)
    assert r[1] == {"type": "input_image", "image_url": PNG}
    print("OK Responses:  user image ->", r[1])

    a = anthropic_normalize_user_content(user_content)
    assert a[1]["type"] == "image" and a[1]["source"]["type"] == "base64" \
        and a[1]["source"]["media_type"] == "image/png" and a[1]["source"]["data"] == "iVBORw0KGgo="
    print("OK Anthropic:  user image ->", a[1])

    # B. MCP tool images
    o = mcp_to_openai(mcp_images)
    assert o[0]["image_url"]["url"].startswith("data:image/png;base64,")
    print("OK OpenAI:     MCP image ->", o[0])

    rs = mcp_to_responses(mcp_images)
    assert rs[0]["image_url"].startswith("data:image/png;base64,")
    print("OK Responses:  MCP image ->", rs[0])

    an = mcp_to_anthropic(mcp_images)
    assert an[0]["source"] == {"type": "base64", "media_type": "image/png", "data": "aGVsbG8="}
    assert mcp_to_anthropic([{"data": "x", "mimeType": "image/svg+xml"}]) == []  # whitelist
    print("OK Anthropic:  MCP image ->", an[0], "| svg dropped by whitelist")

    print("ALL PASS")


if __name__ == "__main__":
    main()
