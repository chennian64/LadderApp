using System;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Text;
using System.IO;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class IntelliSenseToolTip : Form
{
	private Control _control;

	private string _stDescription = string.Empty;

	private static Brush s_textBrush;

	private static readonly StringFormat s_stringFormat;

	private static int s_nCharsPerLine;

	private static readonly string TEST_STRING;

	private IContainer components;

	public int CharsPerLine => s_nCharsPerLine;

	private Control Control
	{
		get
		{
			if (_control == null)
			{
				throw new InvalidOperationException("This IntelliSense tooltip has not been initialized yet.");
			}
			return _control;
		}
	}

	public IntelliSenseToolTip()
	{
		InitializeComponent();
	}

	static IntelliSenseToolTip()
	{
		s_textBrush = new SolidBrush(SystemColors.InfoText);
		s_nCharsPerLine = 100;
		TEST_STRING = "abcd efghi jklmno pqrst uvwxyz ABCD EFGHI JKLMNO PQRST UVWXYZ 0123456789_";
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Near;
		s_stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		s_stringFormat.HotkeyPrefix = HotkeyPrefix.None;
		s_stringFormat.LineAlignment = StringAlignment.Near;
		s_stringFormat.Trimming = StringTrimming.None;
	}

	public void Initialize(Control control)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		_control = control;
		int num = Screen.FromControl(control).Bounds.Width / 4;
		using Graphics graphics = Control.CreateGraphics();
		int num2 = (int)Math.Ceiling(((float)graphics.MeasureString(TEST_STRING, Font, -1, s_stringFormat).ToSize().Width + 2f) / (float)TEST_STRING.Length);
		s_nCharsPerLine = num / num2;
	}

	public void SetToolTip(string stDescription)
	{
		if (base.IsDisposed || !base.Created || !base.IsHandleCreated)
		{
			return;
		}
		if (stDescription == null)
		{
			throw new ArgumentNullException("stDescription");
		}
		_stDescription = stDescription;
		using (Graphics graphics = CreateGraphics())
		{
			int num = 0;
			StringReader stringReader = new StringReader(_stDescription);
			string text;
			while ((text = stringReader.ReadLine()) != null)
			{
				int num2 = graphics.MeasureString(text, Font, -1, s_stringFormat).ToSize().Width;
				if (num2 > num)
				{
					num = num2;
				}
			}
			Size sz = graphics.MeasureString(_stDescription, Font, num, s_stringFormat).ToSize();
			base.Size = Size.Add(sz, new Size(6, 2));
		}
		Point location = new Point(base.Owner.Right, base.Owner.Top);
		if (location.X + base.Width > Screen.PrimaryScreen.Bounds.Width)
		{
			location.X = base.Owner.Left - base.Width;
		}
		base.Location = location;
		Invalidate();
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		e.Graphics.FillRectangle(SystemBrushes.Info, 0, 0, base.Width - 1, base.Height - 1);
		e.Graphics.DrawRectangle(SystemPens.InfoText, 0, 0, base.Width - 1, base.Height - 1);
		e.Graphics.DrawString(_stDescription, Font, s_textBrush, 0f, 0f, s_stringFormat);
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		base.OnMouseDown(e);
		Control.Focus();
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		this.AutoScaleBaseSize = new System.Drawing.Size(5, 14);
		this.BackColor = System.Drawing.SystemColors.Info;
		base.ClientSize = new System.Drawing.Size(294, 16);
		this.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.None;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "IntelliSenseToolTip";
		base.ShowInTaskbar = false;
		this.Text = "IntelliSenseToolTip";
	}
}
