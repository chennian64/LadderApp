using System;
using System.ComponentModel;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using _3S.CoDeSys.PInvoke;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class AnimationControl : UserControl
{
	private bool _bAutoStart = true;

	private WeakMulticastDelegate _ehStarted;

	private WeakMulticastDelegate _ehStopped;

	private string _stFileName;

	private NativeWindow _window;

	[DefaultValue(true)]
	public bool AutoStart
	{
		get
		{
			return _bAutoStart;
		}
		set
		{
			_bAutoStart = value;
		}
	}

	[DefaultValue("")]
	public string FileName
	{
		get
		{
			return _stFileName;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			_stFileName = value;
			IntPtr intPtr = IntPtr.Zero;
			try
			{
				intPtr = Marshal.StringToHGlobalAnsi(_stFileName);
				User32.SendMessage(_window.Handle, 1124, 0u, (uint)(int)intPtr);
			}
			finally
			{
				if (intPtr != IntPtr.Zero)
				{
					Marshal.FreeCoTaskMem(intPtr);
				}
			}
			if (_bAutoStart)
			{
				Play();
			}
		}
	}

	public event EventHandler Started
	{
		add
		{
			_ehStarted = WeakMulticastDelegate.CombineUnique(_ehStarted, value);
		}
		remove
		{
			_ehStarted = WeakMulticastDelegate.Remove(_ehStarted, value);
		}
	}

	public event EventHandler Stopped
	{
		add
		{
			_ehStopped = WeakMulticastDelegate.CombineUnique(_ehStopped, value);
		}
		remove
		{
			_ehStopped = WeakMulticastDelegate.Remove(_ehStopped, value);
		}
	}

	public AnimationControl()
	{
		InitializeComponent();
		CreateParams cp = new CreateParams
		{
			ClassName = "SysAnimate32",
			Width = base.Width,
			Height = base.Height,
			Parent = base.Handle,
			Style = 1342177282
		};
		_window = new NativeWindow();
		_window.CreateHandle(cp);
	}

	protected override void Dispose(bool disposing)
	{
		_window.DestroyHandle();
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		base.Name = "AnimationControl";
		base.Size = new System.Drawing.Size(128, 104);
	}

	public void Play()
	{
		Play(-1, 0, -1);
	}

	public void Play(int nRepeat)
	{
		Play(nRepeat, 0, -1);
	}

	public void Play(int nFrom, int nTo)
	{
		Play(-1, nFrom, nTo);
	}

	public void Play(int nRepeat, int nFrom, int nTo)
	{
		User32.SendMessage(_window.Handle, 1125, (uint)nRepeat, (uint)((nTo << 16) | nFrom));
	}

	public void Stop()
	{
		User32.SendMessage(_window.Handle, 1126, 0u, 0u);
	}

	protected override void WndProc(ref Message m)
	{
		base.WndProc(ref m);
		if (m.Msg != 273)
		{
			return;
		}
		switch ((m.WParam.ToInt64() & 0xFFFF0000u) >> 16)
		{
		case 1L:
			if (_ehStarted != null)
			{
				object[] args2 = new object[2]
				{
					this,
					EventArgs.Empty
				};
				_ehStarted.Invoke(args2);
			}
			break;
		case 2L:
			if (_ehStopped != null)
			{
				object[] args = new object[2]
				{
					this,
					EventArgs.Empty
				};
				_ehStopped.Invoke(args);
			}
			break;
		}
	}
}
