using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class TextBoxCue : TextBox
{
	private string _cueText = string.Empty;

	private bool _showEvenIfFocused = true;

	private const int EM_SETCUEBANNER = 5377;

	[Browsable(true)]
	public string CueText
	{
		get
		{
			return _cueText;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException("CueText");
			}
			if (value != _cueText)
			{
				_cueText = value;
				SendMessage(base.Handle, 5377, _showEvenIfFocused ? 1 : 0, _cueText);
			}
		}
	}

	public bool ShowEvenIfFocused
	{
		get
		{
			return _showEvenIfFocused;
		}
		set
		{
			_showEvenIfFocused = true;
		}
	}

	[DllImport("user32.dll", CharSet = CharSet.Auto)]
	private static extern int SendMessage(IntPtr hWnd, int msg, int wParam, [MarshalAs(UnmanagedType.LPWStr)] string lParam);
}
