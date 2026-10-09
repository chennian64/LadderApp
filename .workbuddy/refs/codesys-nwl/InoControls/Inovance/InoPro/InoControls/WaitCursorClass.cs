using System;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class WaitCursorClass : IDisposable
{
	public static bool Enabled
	{
		get
		{
			return Application.UseWaitCursor;
		}
		set
		{
			if (value != Application.UseWaitCursor)
			{
				Application.UseWaitCursor = value;
				Form activeForm = Form.ActiveForm;
				if (activeForm != null)
				{
					_ = activeForm.Handle;
					SendMessage(activeForm.Handle, 32, activeForm.Handle, (IntPtr)1);
				}
			}
		}
	}

	public WaitCursorClass()
	{
		Enabled = true;
	}

	public void Dispose()
	{
		Enabled = false;
	}

	[DllImport("user32.dll")]
	private static extern IntPtr SendMessage(IntPtr hWnd, int msg, IntPtr wp, IntPtr lp);
}
