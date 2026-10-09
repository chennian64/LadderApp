using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

internal class DoubleBufferedListView : ListView
{
	public struct NMHDR
	{
		public IntPtr hwndFrom;

		public IntPtr idFrom;

		public int code;
	}

	private bool isInWmPaintMsg;

	public DoubleBufferedListView()
	{
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.OptimizedDoubleBuffer, value: true);
		DoubleBuffered = true;
	}

	protected override void WndProc(ref Message m)
	{
		switch (m.Msg)
		{
		case 15:
			isInWmPaintMsg = true;
			base.WndProc(ref m);
			isInWmPaintMsg = false;
			break;
		case 8270:
			if (((NMHDR)m.GetLParam(typeof(NMHDR))).code == -12)
			{
				if (isInWmPaintMsg)
				{
					base.WndProc(ref m);
				}
			}
			else
			{
				base.WndProc(ref m);
			}
			break;
		default:
			base.WndProc(ref m);
			break;
		}
	}
}
