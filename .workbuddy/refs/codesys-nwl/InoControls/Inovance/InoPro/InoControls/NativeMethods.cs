using System;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

internal class NativeMethods
{
	[StructLayout(LayoutKind.Sequential)]
	public class SCROLLINFO
	{
		public int cbSize = Marshal.SizeOf(typeof(SCROLLINFO));

		public int fMask;

		public int nMin;

		public int nMax;

		public int nPage;

		public int nPos;

		public int nTrackPos;
	}

	[Serializable]
	[StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
	public struct TEXTMETRIC
	{
		public int tmHeight;

		public int tmAscent;

		public int tmDescent;

		public int tmInternalLeading;

		public int tmExternalLeading;

		public int tmAveCharWidth;

		public int tmMaxCharWidth;

		public int tmWeight;

		public int tmOverhang;

		public int tmDigitizedAspectX;

		public int tmDigitizedAspectY;

		public char tmFirstChar;

		public char tmLastChar;

		public char tmDefaultChar;

		public char tmBreakChar;

		public byte tmItalic;

		public byte tmUnderlined;

		public byte tmStruckOut;

		public byte tmPitchAndFamily;

		public byte tmCharSet;
	}

	private const int SB_HORZ = 0;

	private const int SB_VERT = 1;

	private const int SIF_POS = 4;

	private NativeMethods()
	{
	}

	[DllImport("gdi32.dll", CharSet = CharSet.Unicode)]
	[return: MarshalAs(UnmanagedType.Bool)]
	public static extern bool DeleteObject(IntPtr hdc);

	[DllImport("user32.dll", CharSet = CharSet.Auto, ExactSpelling = true)]
	public static extern bool GetScrollInfo(IntPtr hWnd, int fnBar, SCROLLINFO scrollInfo);

	public static int GetScrollPosition(ListView lv, bool horizontalBar)
	{
		int fnBar = ((!horizontalBar) ? 1 : 0);
		SCROLLINFO sCROLLINFO = new SCROLLINFO
		{
			fMask = 4
		};
		if (GetScrollInfo(lv.Handle, fnBar, sCROLLINFO))
		{
			return sCROLLINFO.nPos;
		}
		return -1;
	}

	[DllImport("gdi32.dll", CharSet = CharSet.Unicode)]
	[return: MarshalAs(UnmanagedType.Bool)]
	public static extern bool GetTextMetrics(IntPtr hdc, out TEXTMETRIC lptm);

	[DllImport("user32.dll")]
	public static extern IntPtr GetWindowDC(IntPtr hWnd);

	[DllImport("user32.dll")]
	public static extern int ReleaseDC(IntPtr hWnd, IntPtr hDC);

	[DllImport("gdi32.dll", CharSet = CharSet.Unicode)]
	public static extern IntPtr SelectObject(IntPtr hdc, IntPtr hgdiobj);
}
