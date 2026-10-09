using System;
using System.Drawing;
using _3S.CoDeSys.PInvoke;

namespace Inovance.InoPro.InoControls;

internal abstract class TextRenderer
{
	public static void Draw(Graphics graphics, int x, int y, Alignment alignment, IntPtr fontHandle, Color color, string stText)
	{
		IntPtr hdc = graphics.GetHdc();
		IntPtr hObject = Gdi32.SelectObject(hdc, fontHandle);
		int nBkMode = Gdi32.SetBkMode(hdc, 1);
		int crColor = color.R | (color.G << 8) | (color.B << 16);
		int crColor2 = Gdi32.SetTextColor(hdc, crColor);
		RECT rECT = default(RECT);
		rECT.top = y;
		rECT.bottom = int.MaxValue;
		RECT lpRect = rECT;
		DrawTextFlags drawTextFlags = DrawTextFlags.DT_SINGLELINE | DrawTextFlags.DT_NOCLIP | DrawTextFlags.DT_EXTERNALLEADING | DrawTextFlags.DT_NOPREFIX;
		switch (alignment)
		{
		case Alignment.Center:
			lpRect.left = int.MinValue;
			lpRect.right = int.MaxValue;
			drawTextFlags |= DrawTextFlags.DT_CENTER;
			break;
		case Alignment.Right:
			lpRect.left = int.MinValue;
			lpRect.right = x;
			drawTextFlags |= DrawTextFlags.DT_RIGHT;
			break;
		default:
			lpRect.left = x;
			lpRect.right = int.MaxValue;
			drawTextFlags |= DrawTextFlags.DT_LEFT;
			break;
		}
		if (stText.Length >= 1024 && alignment == Alignment.Left)
		{
			while (stText.Length > 0)
			{
				int num = Math.Min(stText.Length, 1024);
				string lpstr = stText.Substring(0, num);
				stText = stText.Substring(num);
				User32.DrawText(hdc, lpstr, -1, ref lpRect, (int)drawTextFlags);
				User32.DrawText(hdc, lpstr, -1, ref lpRect, (int)(drawTextFlags | DrawTextFlags.DT_CALCRECT));
				lpRect.left = lpRect.right;
				lpRect.right = int.MaxValue;
				lpRect.bottom = int.MaxValue;
			}
		}
		else
		{
			User32.DrawText(hdc, stText, -1, ref lpRect, (int)drawTextFlags);
		}
		Gdi32.SetTextColor(hdc, crColor2);
		Gdi32.SetBkMode(hdc, nBkMode);
		Gdi32.SelectObject(hdc, hObject);
		graphics.ReleaseHdc(hdc);
	}

	public static int GetHeight(Graphics graphics, IntPtr fontHandle)
	{
		IntPtr hdc = graphics.GetHdc();
		IntPtr hObject = Gdi32.SelectObject(hdc, fontHandle);
		RECT lpRect = default(RECT);
		DrawTextFlags nFormat = DrawTextFlags.DT_SINGLELINE | DrawTextFlags.DT_NOCLIP | DrawTextFlags.DT_EXTERNALLEADING | DrawTextFlags.DT_CALCRECT | DrawTextFlags.DT_NOPREFIX;
		User32.DrawText(hdc, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_", -1, ref lpRect, (int)nFormat);
		Gdi32.SelectObject(hdc, hObject);
		graphics.ReleaseHdc(hdc);
		return lpRect.bottom - lpRect.top + 1;
	}

	public static int GetWidth(Graphics graphics, IntPtr fontHandle, string stText)
	{
		int[] positions;
		return GetWidth(graphics, fontHandle, stText, out positions);
	}

	public static int GetWidth(Graphics graphics, IntPtr fontHandle, string stText, out int[] positions)
	{
		IntPtr hdc = graphics.GetHdc();
		IntPtr hObject = Gdi32.SelectObject(hdc, fontHandle);
		positions = new int[stText.Length];
		RECT lpRect = default(RECT);
		DrawTextFlags nFormat = DrawTextFlags.DT_SINGLELINE | DrawTextFlags.DT_NOCLIP | DrawTextFlags.DT_EXTERNALLEADING | DrawTextFlags.DT_CALCRECT | DrawTextFlags.DT_NOPREFIX;
		for (int i = 0; i < stText.Length; i++)
		{
			User32.DrawText(hdc, stText, i, ref lpRect, (int)nFormat);
			positions[i] = lpRect.right - lpRect.left;
		}
		User32.DrawText(hdc, stText, -1, ref lpRect, (int)nFormat);
		Gdi32.SelectObject(hdc, hObject);
		graphics.ReleaseHdc(hdc);
		return lpRect.right - lpRect.left;
	}
}
